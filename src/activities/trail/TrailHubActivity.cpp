#include "TrailHubActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "TrailDashboardActivity.h"
#include "TrailSyncActivity.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "trail/TrailFormat.h"
#include "trail/TrailStore.h"

namespace fui = freeink::ui;

TrailHubActivity::TrailHubActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("TrailHub", renderer, mappedInput) {}

const char* TrailHubActivity::headerTitle() const { return tr(STR_TRAIL); }

void TrailHubActivity::onEnter() {
  TRAIL_STORE.ensureLoaded();
  refreshRows();
  UiListActivity::onEnter();
}

void TrailHubActivity::refreshRows() {
  if (TRAIL_STORE.backcountry) {
    snprintf(syncSubtitle_, sizeof(syncSubtitle_), "%s", tr(STR_TRAIL_SYNC_BLOCKED));
  } else if (TRAIL_STORE.lastSync == 0) {
    snprintf(syncSubtitle_, sizeof(syncSubtitle_), "%s", tr(STR_TRAIL_SYNC_NEVER));
  } else {
    char when[24];
    trailfmt::dayClock(static_cast<time_t>(TRAIL_STORE.lastSync), when, sizeof(when));
    snprintf(syncSubtitle_, sizeof(syncSubtitle_), "%s: %s", tr(STR_TRAIL_SYNC_LAST), when);
  }

  fui::ListItem& dash = rowItems_[ROW_DASHBOARD];
  dash.label = tr(STR_TRAIL_DASHBOARD);
  dash.subtitle = tr(STR_TRAIL_DASHBOARD_DESC);
  dash.icon = listIconFor(UIIcon::Recent, 32);
  dash.actionValue = ROW_DASHBOARD;

  fui::ListItem& sync = rowItems_[ROW_SYNC];
  sync.label = tr(STR_TRAIL_SYNC);
  sync.subtitle = syncSubtitle_;
  sync.icon = listIconFor(UIIcon::Wifi, 32);
  sync.actionValue = ROW_SYNC;
  sync.enabled = !TRAIL_STORE.backcountry;

  fui::ListItem& bc = rowItems_[ROW_BACKCOUNTRY];
  bc.label = tr(STR_TRAIL_BACKCOUNTRY);
  bc.subtitle = tr(STR_TRAIL_BACKCOUNTRY_DESC);
  bc.icon = listIconFor(UIIcon::Settings, 32);
  bc.actionValue = ROW_BACKCOUNTRY;
  bc.toggle = true;
  bc.toggleChecked = TRAIL_STORE.backcountry;
}

void TrailHubActivity::activateIndex(const int index) {
  app.clearTapFlash();
  nav.selected = index;
  switch (index) {
    case ROW_DASHBOARD:
      startActivityForResult(std::make_unique<TrailDashboardActivity>(renderer, mappedInput),
                             [this](const ActivityResult&) {
                               refreshRows();
                               requestUpdate();
                             });
      break;
    case ROW_SYNC:
      if (TRAIL_STORE.backcountry) return;
      startActivityForResult(std::make_unique<TrailSyncActivity>(renderer, mappedInput),
                             [this](const ActivityResult&) {
                               refreshRows();
                               requestUpdate();
                             });
      break;
    case ROW_BACKCOUNTRY:
      TRAIL_STORE.setBackcountry(!TRAIL_STORE.backcountry);
      refreshRows();
      requestUpdate();
      break;
    default:
      break;
  }
}

void TrailHubActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = rowItems_;
  props.count = ROW_COUNT;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 2;
  syncListViewport(screen, props);
  screen.list(props);
}
