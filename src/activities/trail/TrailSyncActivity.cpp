#include "TrailSyncActivity.h"

#include <ArduinoJson.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <Logging.h>
#include <PersistableStore.h>
#include <WiFi.h>

#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/HttpDownloader.h"
#include "apps_local/Shelf.h"
#include "trail/TrailStore.h"

#include <Memory.h>

namespace {
constexpr const char* CONFIG_PATH = "/TrailPoint/config.json";
constexpr const char* SYNC_TMP_PATH = "/.crosspoint/trail-sync.json";
constexpr const char* BOOKS_DIR = "/X4";
constexpr int MAX_BOOKS = 8;
}  // namespace

std::unique_ptr<Activity> TrailSyncActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TrailSyncActivity>(renderer, mappedInput);
}

bool TrailSyncActivity::readConfig() {
  JsonDocument doc;
  if (!PersistableStoreBase::readDocFromFile(CONFIG_PATH, doc)) return false;
  url = doc["url"] | "";
  key = doc["key"] | "";
  while (!url.empty() && url.back() == '/') url.pop_back();
  return !url.empty() && !key.empty();
}

void TrailSyncActivity::onEnter() {
  Activity::onEnter();
  TRAIL_STORE.ensureLoaded();
  booksOk = booksTotal = httpStatus = 0;

  if (TRAIL_STORE.backcountry) {
    state = BLOCKED;
    requestUpdate();
    return;
  }
  if (!readConfig()) {
    state = NO_CONFIG;
    requestUpdate();
    return;
  }

#ifdef __EMSCRIPTEN__
  // Browser emulator: the page is online and serves the bridge itself.
  state = SYNCING;
  requestUpdate();
  return;
#endif
  if (WiFi.status() == WL_CONNECTED) {
    state = SYNCING;
    requestUpdate();
    return;
  }

  state = WAITING_WIFI;
  shouldTearDownWifiOnExit = true;
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           if (result.isCancelled) {
                             state = LEAVING;  // leave from loop(), not from inside the callback
                             return;
                           }
                           state = SYNCING;
                           requestUpdate();
                         });
}

void TrailSyncActivity::onExit() {
  Activity::onExit();
  if (shouldTearDownWifiOnExit && WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void TrailSyncActivity::setStep(const StrId label) {
  stepLabel = label;
  requestUpdateAndWait();
}

void TrailSyncActivity::runSync() {
#ifndef __EMSCRIPTEN__
  if (WiFi.status() != WL_CONNECTED) {
    state = NO_WIFI;
    requestUpdate();
    return;
  }
  if (ESP.getFreeHeap() < HttpDownloader::MIN_TLS_FREE_HEAP) {
    state = LOW_MEMORY;
    requestUpdate();
    return;
  }
#endif

  const std::vector<HttpDownloader::Header> headers = {{"X-Bridge-Key", key}};

  // 1. Conditions + the list of live books
  setStep(StrId::STR_TRAIL_SYNC_CONDITIONS);
  Storage.ensureDirectoryExists("/.crosspoint");
  auto result = HttpDownloader::downloadToFile(url + "/api/x4/sync", SYNC_TMP_PATH, nullptr, nullptr, "", "", headers);
  if (result != HttpDownloader::OK) {
    httpStatus = HttpDownloader::lastStatus();
    LOG_ERR("TRL", "Sync JSON download failed (%d, HTTP %d)", static_cast<int>(result), httpStatus);
    state = FAILED;
    requestUpdate();
    return;
  }

  std::string bookNames[MAX_BOOKS];
  std::string bookUrls[MAX_BOOKS];
  {
    JsonDocument doc;
    if (!PersistableStoreBase::readDocFromFile(SYNC_TMP_PATH, doc) || !TRAIL_STORE.applySync(doc)) {
      state = FAILED;
      requestUpdate();
      return;
    }
    for (JsonObjectConst b : doc["books"].as<JsonArrayConst>()) {
      if (booksTotal >= MAX_BOOKS) break;
      const char* name = b["name"] | "";
      const char* path = b["url"] | "";
      // Plain file names only: the bridge decides the name, the reader the folder.
      if (!name[0] || !path[0] || strchr(name, '/') || strstr(name, "..")) continue;
      bookNames[booksTotal] = name;
      bookUrls[booksTotal] = path;
      booksTotal++;
    }
  }
  Storage.remove(SYNC_TMP_PATH);

  // 2. Live books (Tasks & Meds, Sun & Conditions, Budget, Gear Locker)
  setStep(StrId::STR_TRAIL_SYNC_BOOKS);
  Storage.ensureDirectoryExists(BOOKS_DIR);
  for (int i = 0; i < booksTotal; i++) {
    const std::string dest = std::string(BOOKS_DIR) + "/" + bookNames[i];
    if (HttpDownloader::downloadToFile(url + bookUrls[i], dest, nullptr, nullptr, "", "", headers) ==
        HttpDownloader::OK) {
      booksOk++;
    } else {
      LOG_ERR("TRL", "Book %s failed (HTTP %d)", bookNames[i].c_str(), HttpDownloader::lastStatus());
    }
  }

  // 3. Clock (keeps the dashboard's sun times right)
#ifndef __EMSCRIPTEN__
  setStep(StrId::STR_TRAIL_SYNC_CLOCK);
  if (halClock.syncFromNTP()) {
    SETTINGS.clockHasBeenSynced = 1;
    SETTINGS.saveToFile();
  }
#endif

  state = SUCCESS;
  requestUpdate();
}

void TrailSyncActivity::loop() {
  if (state == LEAVING) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (state == WAITING_WIFI) return;
  if (state == SYNCING) {
    requestUpdateAndWait();
    runSync();
    return;
  }

  int x = 0;
  int y = 0;
  if (mappedInput.wasPressed(MappedInputManager::Button::Back) ||
      mappedInput.wasPressed(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
    shelf::leave(renderer, mappedInput);
  }
}

void TrailSyncActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_TRAIL_SYNC));

  const int midY = pageHeight / 2;
  char line[96];
  switch (state) {
    case WAITING_WIFI:
    case SYNCING:
      renderer.drawCenteredText(UI_12_FONT_ID, midY - 20, tr(STR_TRAIL_SYNCING), true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 10, I18N.get(stepLabel));
      break;
    case SUCCESS:
      renderer.drawCenteredText(UI_12_FONT_ID, midY - 30, tr(STR_TRAIL_SYNC_OK), true, EpdFontFamily::BOLD);
      snprintf(line, sizeof(line), "%u crags, %u avalanche zones", TRAIL_STORE.placeCount, TRAIL_STORE.avyCount);
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 5, line);
      snprintf(line, sizeof(line), "%d/%d %s", booksOk, booksTotal, tr(STR_TRAIL_SYNC_BOOKS_DONE));
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 35, line);
      break;
    case BLOCKED:
      renderer.drawCenteredText(UI_12_FONT_ID, midY - 20, tr(STR_TRAIL_BACKCOUNTRY_ON), true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 10, tr(STR_TRAIL_SYNC_BLOCKED));
      break;
    case LEAVING:
      break;
    case NO_CONFIG:
      renderer.drawCenteredText(UI_12_FONT_ID, midY - 20, tr(STR_TRAIL_NO_CONFIG), true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 10, tr(STR_TRAIL_NO_CONFIG_HINT));
      break;
    case NO_WIFI:
      renderer.drawCenteredText(UI_12_FONT_ID, midY - 20, tr(STR_CLOCK_SYNC_NO_WIFI), true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 10, tr(STR_CLOCK_SYNC_NO_WIFI_HINT));
      break;
    case LOW_MEMORY:
      renderer.drawCenteredText(UI_12_FONT_ID, midY - 20, tr(STR_TRAIL_SYNC_FAIL), true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 10, tr(STR_TRAIL_LOW_MEMORY));
      break;
    case FAILED:
      renderer.drawCenteredText(UI_12_FONT_ID, midY - 20, tr(STR_TRAIL_SYNC_FAIL), true, EpdFontFamily::BOLD);
      if (httpStatus == 401) {
        snprintf(line, sizeof(line), "HTTP 401: key in config.json doesn't match the bridge");
      } else if (httpStatus > 0) {
        snprintf(line, sizeof(line), "HTTP %d from %s", httpStatus, url.c_str());
      } else {
        snprintf(line, sizeof(line), "Couldn't reach %s", url.c_str());
      }
      renderer.drawCenteredText(UI_10_FONT_ID, midY + 10, line);
      break;
  }

  if (state != SYNCING && state != WAITING_WIFI && state != LEAVING) {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}
