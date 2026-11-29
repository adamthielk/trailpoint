#include "TrailBackcountryActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "apps_local/Shelf.h"
#include "components/UITheme.h"
#include "trail/TrailStore.h"

namespace fui = freeink::ui;

std::unique_ptr<Activity> TrailBackcountryActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TrailBackcountryActivity>(renderer, mappedInput);
}

const char* TrailBackcountryActivity::headerTitle() const { return tr(STR_TRAIL_BACKCOUNTRY); }

void TrailBackcountryActivity::onEnter() {
  TRAIL_STORE.ensureLoaded();
  refreshRows();
  UiListActivity::onEnter();
}

void TrailBackcountryActivity::refreshRows() {
  const bool on = TRAIL_STORE.backcountry;

  fui::ListItem& toggle = rowItems_[ROW_TOGGLE];
  toggle = fui::ListItem{};
  toggle.label = tr(STR_TRAIL_BACKCOUNTRY);
  toggle.subtitle = tr(STR_TRAIL_BC_HINT);
  toggle.toggle = true;
  toggle.toggleChecked = on;
  toggle.actionValue = ROW_TOGGLE;

  // Current values, so it's clear what the switch changed.
  snprintf(sleepValue_, sizeof(sleepValue_), "%u min", SETTINGS.sleepTimeoutMinutes);
  snprintf(lightValue_, sizeof(lightValue_), "%u%%, %s", SETTINGS.frontlightBrightness,
           SETTINGS.frontlightWarmth >= 75 ? "warm" : SETTINGS.frontlightWarmth <= 25 ? "cool" : "mixed");

  const char* labels[] = {nullptr, tr(STR_TRAIL_BC_SLEEP), tr(STR_TRAIL_BC_LIGHT), tr(STR_TRAIL_BC_SYNC)};
  const char* values[] = {nullptr, sleepValue_, lightValue_, on ? "Off" : "On"};
  for (int i = ROW_SLEEP; i < ROW_COUNT; i++) {
    rowItems_[i] = fui::ListItem{};
    rowItems_[i].label = labels[i];
    rowItems_[i].value = values[i];
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
}

void TrailBackcountryActivity::activateIndex(const int index) {
  if (index != ROW_TOGGLE) return;
  app.clearTapFlash();
  nav.selected = index;
  TRAIL_STORE.setBackcountry(!TRAIL_STORE.backcountry);
  refreshRows();
  requestUpdate();
}

void TrailBackcountryActivity::onBackButton() { shelf::leave(renderer, mappedInput); }

void TrailBackcountryActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  fui::ListProps props;
  props.items = rowItems_;
  props.count = ROW_COUNT;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.valueInset = 8;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 2;
  syncListViewport(screen, props);
  screen.list(props);
}
