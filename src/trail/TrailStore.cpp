#include "TrailStore.h"

#include <HalFrontlight.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"

namespace {
// Backcountry limits: short sleep, dim warm light.
constexpr uint8_t BACKCOUNTRY_SLEEP_MINUTES = 3;
constexpr uint8_t BACKCOUNTRY_MAX_BRIGHTNESS = 30;
constexpr uint8_t BACKCOUNTRY_WARMTH = 100;

// Copy and truncate without splitting a UTF-8 character (a split one draws as junk).
void copyStr(char* dst, const size_t size, const char* src) {
  if (!src) src = "";
  size_t n = strnlen(src, size - 1);
  if (src[n] != '\0') {
    while (n > 0 && (static_cast<unsigned char>(src[n]) & 0xC0) == 0x80) n--;  // back off continuation bytes
  }
  memcpy(dst, src, n);
  dst[n] = '\0';
}

int clampInt(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
}  // namespace

void TrailStore::ensureLoaded() {
  if (loaded) return;
  loaded = true;
  loadFromFile();
}

void TrailStore::toJson(JsonDocument& doc) const {
  JsonObject bc = doc["backcountry"].to<JsonObject>();
  bc["on"] = backcountry;
  bc["sleep"] = savedSleepMinutes;
  bc["brightness"] = savedBrightness;
  bc["warmth"] = savedWarmth;

  JsonObject home = doc["home"].to<JsonObject>();
  home["n"] = homeName;
  home["lat"] = homeLat;
  home["lon"] = homeLon;

  doc["at"] = lastSync;

  JsonArray arr = doc["places"].to<JsonArray>();
  for (int i = 0; i < placeCount; i++) {
    const Place& p = places[i];
    JsonObject o = arr.add<JsonObject>();
    o["n"] = p.name;
    o["c"] = p.call;
    o["lat"] = p.lat;
    o["lon"] = p.lon;
    JsonArray days = o["d"].to<JsonArray>();
    for (int d = 0; d < p.dayCount; d++) {
      JsonObject dj = days.add<JsonObject>();
      dj["day"] = p.days[d].day;
      dj["s"] = p.days[d].sky;
      dj["hi"] = p.days[d].hi;
      dj["lo"] = p.days[d].lo;
      dj["p"] = p.days[d].precip;
      dj["w"] = p.days[d].wind;
    }
  }

  JsonArray av = doc["avy"].to<JsonArray>();
  for (int i = 0; i < avyCount; i++) {
    JsonObject o = av.add<JsonObject>();
    o["z"] = avy[i].zone;
    o["l"] = avy[i].level;
  }

  JsonArray rd = doc["reading"].to<JsonArray>();
  for (int i = 0; i < readingCount; i++) {
    JsonObject o = rd.add<JsonObject>();
    o["n"] = reading[i].title;
    o["pct"] = reading[i].pct;
  }
}

void TrailStore::readPlaces(JsonArrayConst arr) {
  placeCount = 0;
  for (JsonObjectConst o : arr) {
    if (placeCount >= MAX_PLACES) break;
    Place& p = places[placeCount];
    p = Place{};
    copyStr(p.name, sizeof(p.name), o["n"] | "");
    copyStr(p.call, sizeof(p.call), o["c"] | "");
    p.lat = o["lat"] | 0.0f;
    p.lon = o["lon"] | 0.0f;
    for (JsonObjectConst dj : o["d"].as<JsonArrayConst>()) {
      if (p.dayCount >= MAX_DAYS) break;
      Day& d = p.days[p.dayCount++];
      copyStr(d.day, sizeof(d.day), dj["day"] | "");
      copyStr(d.sky, sizeof(d.sky), dj["s"] | "");
      d.hi = static_cast<int8_t>(clampInt(dj["hi"] | 0, -99, 127));
      d.lo = static_cast<int8_t>(clampInt(dj["lo"] | 0, -99, 127));
      d.precip = static_cast<int8_t>(clampInt(dj["p"] | -1, -1, 100));
      d.wind = static_cast<uint8_t>(clampInt(dj["w"] | 0, 0, 255));
    }
    placeCount++;
  }
}

void TrailStore::readAvy(JsonArrayConst arr) {
  avyCount = 0;
  for (JsonObjectConst o : arr) {
    if (avyCount >= MAX_AVY) break;
    copyStr(avy[avyCount].zone, sizeof(avy[avyCount].zone), o["z"] | "");
    avy[avyCount].level = static_cast<uint8_t>(clampInt(o["l"] | 0, 0, 5));
    avyCount++;
  }
}

void TrailStore::readReading(JsonArrayConst arr) {
  readingCount = 0;
  for (JsonObjectConst o : arr) {
    if (readingCount >= MAX_READING) break;
    copyStr(reading[readingCount].title, sizeof(reading[readingCount].title), o["n"] | "");
    // The bridge sends one decimal (42.4); round to a whole percent.
    reading[readingCount].pct = static_cast<uint8_t>(clampInt(static_cast<int>((o["pct"] | 0.0f) + 0.5f), 0, 100));
    readingCount++;
  }
}

bool TrailStore::fromJson(JsonVariantConst doc) {
  JsonObjectConst bc = doc["backcountry"].as<JsonObjectConst>();
  backcountry = bc["on"] | false;
  savedSleepMinutes = bc["sleep"] | static_cast<uint8_t>(10);
  savedBrightness = bc["brightness"] | static_cast<uint8_t>(60);
  savedWarmth = bc["warmth"] | static_cast<uint8_t>(50);

  JsonObjectConst home = doc["home"].as<JsonObjectConst>();
  if (!home.isNull()) {
    copyStr(homeName, sizeof(homeName), home["n"] | "Aurora");
    homeLat = home["lat"] | 39.7294f;
    homeLon = home["lon"] | -104.8319f;
  }
  lastSync = doc["at"] | 0u;
  readPlaces(doc["places"].as<JsonArrayConst>());
  readAvy(doc["avy"].as<JsonArrayConst>());
  readReading(doc["reading"].as<JsonArrayConst>());
  return true;
}

bool TrailStore::applySync(JsonVariantConst doc) {
  if ((doc["v"] | 0) != 1) {
    LOG_ERR("TRL", "Sync payload has unknown version");
    return false;
  }
  JsonObjectConst home = doc["home"].as<JsonObjectConst>();
  if (!home.isNull()) {
    copyStr(homeName, sizeof(homeName), home["n"] | "Aurora");
    homeLat = home["lat"] | 39.7294f;
    homeLon = home["lon"] | -104.8319f;
  }
  lastSync = doc["at"] | 0u;
  readPlaces(doc["places"].as<JsonArrayConst>());
  readAvy(doc["avy"].as<JsonArrayConst>());
  readReading(doc["reading"].as<JsonArrayConst>());
  LOG_INF("TRL", "Synced %u places, %u avalanche zones, %u books", placeCount, avyCount, readingCount);
  return saveToFile();
}

void TrailStore::setBackcountry(const bool on) {
  ensureLoaded();
  if (on == backcountry) return;
  if (on) {
    savedSleepMinutes = SETTINGS.sleepTimeoutMinutes;
    savedBrightness = SETTINGS.frontlightBrightness;
    savedWarmth = SETTINGS.frontlightWarmth;
    SETTINGS.sleepTimeoutMinutes = BACKCOUNTRY_SLEEP_MINUTES;
    SETTINGS.frontlightBrightness = std::min(SETTINGS.frontlightBrightness, BACKCOUNTRY_MAX_BRIGHTNESS);
    SETTINGS.frontlightWarmth = BACKCOUNTRY_WARMTH;
  } else {
    SETTINGS.sleepTimeoutMinutes = savedSleepMinutes;
    SETTINGS.frontlightBrightness = savedBrightness;
    SETTINGS.frontlightWarmth = savedWarmth;
  }
  backcountry = on;
  if (Frontlight.present()) {
    Frontlight.setBrightness(SETTINGS.frontlightBrightness);
    Frontlight.setWarmth(SETTINGS.frontlightWarmth);
  }
  SETTINGS.saveToFile();
  saveToFile();
}
