#include "TrailBooksActivity.h"

#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>

#include "apps_local/Shelf.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
// Where the bridge pushes them (x4-kit: bridge/server.mjs, build.mjs).
constexpr TrailBooksActivity::Book kLive[] = {
    {"Crag Forecast", "/X4/Crag-Forecast.epub"},     {"Sun & Conditions", "/X4/Sun-Conditions.epub"},
    {"Road Report", "/X4/Road-Report.epub"},         {"The Morning Paper", "/X4/Morning-Paper.epub"},
    {"Daily Puzzle", "/X4/Daily-Puzzle.epub"},       {"Tasks & Meds", "/X4/Tasks-Meds.epub"},
    {"Budget", "/X4/Budget.epub"},                   {"Gear Locker", "/X4/Gear-Locker.epub"},
    {"Plex Up Next", "/X4/Plex-Up-Next.epub"},
};
constexpr TrailBooksActivity::Book kField[] = {
    {"Castlewood Canyon", "/X4/Guidebooks/castlewood-canyon.epub"},
    {"Clear Creek Canyon", "/X4/Guidebooks/clear-creek-canyon.epub"},
    {"Eldorado Canyon", "/X4/Guidebooks/eldorado-canyon.epub"},
    {"Staunton State Park", "/X4/Guidebooks/staunton-state-park.epub"},
    {"Colorado Index", "/X4/Guidebooks/Colorado-Index.epub"},
    {"Wilderness First Aid", "/X4/Reference/wilderness-first-aid.epub"},
    {"Self-Rescue & Knots", "/X4/Reference/self-rescue-knots.epub"},
    {"Colorado Field Guide", "/X4/Reference/colorado-field-guide.epub"},
    {"Colorado 14ers", "/X4/Reference/colorado-14ers.epub"},
    {"Backcountry Tours", "/X4/Reference/backcountry-tours.epub"},
    {"Night Sky", "/X4/Reference/night-sky.epub"},
    {"Frontier Trail Book", "/X4/Truck/frontier-trail-book.epub"},
    {"Colorado 4x4 Trails", "/X4/Truck/Colorado-4x4-Trails.epub"},
};
constexpr int kLiveCount = static_cast<int>(sizeof(kLive) / sizeof(kLive[0]));
constexpr int kFieldCount = static_cast<int>(sizeof(kField) / sizeof(kField[0]));
}  // namespace

std::unique_ptr<Activity> TrailBooksActivity::createLive(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  static_assert(kLiveCount <= MAX_BOOKS, "raise MAX_BOOKS");
  return makeUniqueNoThrow<TrailBooksActivity>(renderer, mappedInput, tr(STR_TRAIL_LIVE_BOOKS), kLive, kLiveCount);
}

std::unique_ptr<Activity> TrailBooksActivity::createField(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  static_assert(kFieldCount <= MAX_BOOKS, "raise MAX_BOOKS");
  return makeUniqueNoThrow<TrailBooksActivity>(renderer, mappedInput, tr(STR_TRAIL_FIELD_BOOKS), kField, kFieldCount);
}

void TrailBooksActivity::onBackButton() { shelf::leave(renderer, mappedInput); }

void TrailBooksActivity::onEnter() {
  for (int i = 0; i < count_; i++) {
    present_[i] = Storage.exists(books_[i].path);
    rowItems_[i] = fui::ListItem{};
    rowItems_[i].label = books_[i].title;
    rowItems_[i].value = present_[i] ? nullptr : tr(STR_TRAIL_NOT_SYNCED);
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
  UiListActivity::onEnter();
}

void TrailBooksActivity::activateIndex(const int index) {
  if (index < 0 || index >= count_ || !present_[index]) return;
  onSelectBook(books_[index].path);
}

void TrailBooksActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  fui::ListProps props;
  props.items = rowItems_;
  props.count = static_cast<uint16_t>(count_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.valueInset = 8;
  syncListViewport(screen, props);
  screen.list(props);
}
