#include "HangboardActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>

#include "MappedInputManager.h"
#include "apps_local/Shelf.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "trail/TrailFormat.h"

namespace fui = freeink::ui;
using hangboard::Phase;

namespace {
constexpr const char* kLogDir = "/TrailPoint";
constexpr const char* kLogPath = "/TrailPoint/hangboard-log.csv";

const char* phaseLabel(Phase p) {
  switch (p) {
    case Phase::Ready:
      return tr(STR_HB_READY);
    case Phase::Hang:
      return tr(STR_HB_HANG);
    case Phase::Rest:
      return tr(STR_HB_REST);
    case Phase::SetRest:
      return tr(STR_HB_SET_REST);
    case Phase::Done:
      return tr(STR_HB_DONE);
  }
  return "";
}

// Seven-segment digit, so the countdown reads from across the gym.
// Segments: a top, b top-right, c bottom-right, d bottom, e bottom-left, f top-left, g middle.
void drawDigit(const GfxRenderer& r, int x, int y, int w, int h, int digit, bool black) {
  static constexpr uint8_t kSeg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const int t = w / 5;  // stroke
  const int half = h / 2;
  const uint8_t m = kSeg[digit % 10];
  if (m & 0x01) r.fillRect(x, y, w, t, black);
  if (m & 0x02) r.fillRect(x + w - t, y, t, half, black);
  if (m & 0x04) r.fillRect(x + w - t, y + half, t, h - half, black);
  if (m & 0x08) r.fillRect(x, y + h - t, w, t, black);
  if (m & 0x10) r.fillRect(x, y + half, t, h - half, black);
  if (m & 0x20) r.fillRect(x, y, t, half, black);
  if (m & 0x40) r.fillRect(x, y + half - t / 2, w, t, black);
}
}  // namespace

// ---------- picker ----------

std::unique_ptr<Activity> HangboardActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<HangboardActivity>(renderer, mappedInput);
}

const char* HangboardActivity::headerTitle() const { return tr(STR_TRAIL_HANGBOARD); }

void HangboardActivity::onBackButton() { shelf::leave(renderer, mappedInput); }

void HangboardActivity::onEnter() {
  for (int i = 0; i < hangboard::kWorkoutCount; i++) {
    const hangboard::Workout& w = hangboard::kWorkouts[i];
    snprintf(subtitle_[i], sizeof(subtitle_[i]), tr(STR_HB_SUMMARY), w.hang, w.rest, w.reps, w.sets,
             static_cast<int>((hangboard::totalSeconds(w) + 59) / 60));
    rowItems_[i] = fui::ListItem{};
    rowItems_[i].label = w.name;
    rowItems_[i].subtitle = subtitle_[i];
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
  UiListActivity::onEnter();
}

void HangboardActivity::activateIndex(const int index) {
  if (index < 0 || index >= hangboard::kWorkoutCount) return;
  app.clearTapFlash();
  nav.selected = index;
  auto run = makeUniqueNoThrow<HangboardRunActivity>(renderer, mappedInput, index);
  if (!run) {
    LOG_ERR("HANG", "OOM: HangboardRunActivity");
    return;
  }
  startActivityForResult(std::move(run), [this](const ActivityResult&) { requestUpdate(); });
}

void HangboardActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  fui::ListProps props;
  props.items = rowItems_;
  props.count = static_cast<uint16_t>(hangboard::kWorkoutCount);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}

// ---------- timer ----------

void HangboardRunActivity::onEnter() {
  Activity::onEnter();
  startMs_ = millis();
  running_ = true;
  requestUpdate();
}

uint32_t HangboardRunActivity::elapsedSeconds() const {
  return (bankedMs_ + (running_ ? millis() - startMs_ : 0)) / 1000;
}

void HangboardRunActivity::logSession(const hangboard::Step& at) {
  if (logged_) return;
  logged_ = true;
  const hangboard::Workout& w = hangboard::kWorkouts[workout_];
  if (at.phase == Phase::Ready) return;  // stopped before the first hang: nothing to log
  char when[24] = "unknown";
  time_t now = 0;
  if (trailfmt::now(now)) {
    struct tm lt {};
    localtime_r(&now, &lt);
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M", &lt);
  }
  Storage.ensureDirectoryExists(kLogDir);
  const bool fresh = !Storage.exists(kLogPath);
  HalFile f;
  if (!Storage.openFileForAppend("HANG", kLogPath, f)) {
    LOG_ERR("HANG", "Can't append to %s", kLogPath);
    return;
  }
  static constexpr char kHeader[] = "date,workout,sets done,sets\n";
  if (fresh) f.write(kHeader, sizeof(kHeader) - 1);
  char line[96];
  snprintf(line, sizeof(line), "%s,%s,%u,%u\n", when, w.name, at.setsDone, w.sets);
  f.write(line, strlen(line));
}

void HangboardRunActivity::loop() {
  const hangboard::Step s = hangboard::stepAt(hangboard::kWorkouts[workout_], elapsedSeconds());
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    logSession(s);
    finish();
    return;
  }
  if (s.phase == Phase::Done) {
    if (running_) {
      running_ = false;
      logSession(s);
      requestUpdate();
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (running_) {
      bankedMs_ += millis() - startMs_;
      running_ = false;
    } else {
      startMs_ = millis();
      running_ = true;
    }
    requestUpdate();
    return;
  }
  const uint32_t sec = elapsedSeconds();
  if (running_ && sec != shownSecond_) requestUpdate();
}

void HangboardRunActivity::render(RenderLock&&) {
  const hangboard::Workout& w = hangboard::kWorkouts[workout_];
  const uint32_t sec = elapsedSeconds();
  const hangboard::Step s = hangboard::stepAt(w, sec);
  const bool phaseChanged = s.phase != shownPhase_ || shownSecond_ == UINT32_MAX;
  shownSecond_ = sec;
  shownPhase_ = s.phase;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int sw = renderer.getScreenWidth();
  const int sh = renderer.getScreenHeight();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, sw, metrics.headerHeight}, w.name);

  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int bottom = sh - metrics.buttonHintsHeight - metrics.verticalSpacing;
  // Hanging draws white on black: the one state you must see at a glance.
  const bool inverted = s.phase == Phase::Hang;
  if (inverted) renderer.fillRect(0, top, sw, bottom - top, true);
  const bool ink = !inverted;

  const int lh = renderer.getLineHeight(NOTOSANS_18_FONT_ID);
  int y = top + lh;
  const char* title = running_ || s.phase == Phase::Done ? phaseLabel(s.phase) : tr(STR_HB_PAUSED);
  renderer.drawCenteredText(NOTOSANS_18_FONT_ID, y, title, ink, EpdFontFamily::BOLD);
  y += lh + metrics.verticalSpacing;

  // mm:ss when a phase runs a minute or more, else the seconds alone.
  const int value = s.remaining;
  const bool minutes = value >= 60;
  const int digits = minutes ? 4 : (value >= 10 ? 2 : 1);
  const int gap = sw / 24;
  const int colon = minutes ? gap * 2 : 0;
  int dw = (sw - 2 * gap - (digits - 1) * gap - colon) / (digits < 2 ? 2 : digits);
  int dh = dw * 2;
  const int room = bottom - y - 2 * lh - 2 * metrics.verticalSpacing;
  if (dh > room) {
    dh = room;
    dw = dh / 2;
  }
  const int total = digits * dw + (digits - 1) * gap + colon;
  int x = (sw - total) / 2;
  const int show[4] = {value / 600, (value / 60) % 10, (value % 60) / 10, value % 10};
  const int first = minutes ? 0 : (digits == 2 ? 2 : 3);
  for (int i = first; i < 4; i++) {
    const int d = minutes ? show[i] : (i == 2 ? (value / 10) % 10 : value % 10);
    drawDigit(renderer, x, y, dw, dh, d, ink);
    x += dw + gap;
    if (minutes && i == 1) {
      const int dot = dw / 5;
      renderer.fillRect(x + (colon - gap - dot) / 2, y + dh / 3 - dot / 2, dot, dot, ink);
      renderer.fillRect(x + (colon - gap - dot) / 2, y + 2 * dh / 3 - dot / 2, dot, dot, ink);
      x += colon;
    }
  }
  y += dh + metrics.verticalSpacing + lh;

  char status[48];
  snprintf(status, sizeof(status), tr(STR_HB_SET_REP), s.set, w.sets, s.rep, w.reps);
  renderer.drawCenteredText(NOTOSANS_18_FONT_ID, y, status, ink);

  const char* confirm = s.phase == Phase::Done ? "" : (running_ ? tr(STR_HB_PAUSE) : tr(STR_HB_RESUME));
  const auto labels = mappedInput.mapLabels(tr(STR_HB_STOP), confirm, "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  // A half refresh at each phase change clears the ghost of the inverted screen.
  renderer.displayBuffer(phaseChanged ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
}
