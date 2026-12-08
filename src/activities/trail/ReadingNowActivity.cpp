#include "ReadingNowActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "apps_local/Shelf.h"
#include "components/UITheme.h"
#include "trail/TrailFormat.h"

namespace fui = freeink::ui;

std::unique_ptr<Activity> ReadingNowActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<ReadingNowActivity>(renderer, mappedInput);
}

const char* ReadingNowActivity::headerTitle() const { return tr(STR_READING_IN_PROGRESS); }

void ReadingNowActivity::onBackButton() { shelf::leave(renderer, mappedInput); }

void ReadingNowActivity::onEnter() {
  TRAIL_STORE.ensureLoaded();
  const TrailStore& t = TRAIL_STORE;
  rowCount_ = 0;

  for (int i = 0; i < t.readingCount; i++) {
    RowText& r = rowText_[rowCount_];
    snprintf(r.label, sizeof(r.label), "%s", t.reading[i].title);
    snprintf(r.value, sizeof(r.value), "%u%%", t.reading[i].pct);
    rowCount_++;
  }
  if (rowCount_ == 0) {
    RowText& r = rowText_[rowCount_++];
    snprintf(r.label, sizeof(r.label), "%s", tr(STR_READING_NONE));
    r.value[0] = '\0';
  }
  {
    RowText& r = rowText_[rowCount_++];
    snprintf(r.label, sizeof(r.label), "%s", tr(STR_TRAIL_SYNC_LAST));
    if (t.lastSync == 0) {
      snprintf(r.value, sizeof(r.value), "%s", tr(STR_TRAIL_SYNC_NEVER));
    } else {
      trailfmt::dayClock(static_cast<time_t>(t.lastSync), r.value, sizeof(r.value));
    }
  }

  for (int i = 0; i < rowCount_; i++) {
    rowItems_[i] = fui::ListItem{};
    rowItems_[i].label = rowText_[i].label;
    rowItems_[i].value = rowText_[i].value[0] ? rowText_[i].value : nullptr;
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
  UiListActivity::onEnter();
}

void ReadingNowActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = rowItems_;
  props.count = static_cast<uint16_t>(rowCount_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.valueInset = 8;
  syncListViewport(screen, props);
  screen.list(props);
}
