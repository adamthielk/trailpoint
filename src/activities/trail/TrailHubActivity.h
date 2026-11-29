#pragma once

#include "activities/UiListActivity.h"

// TrailPoint hub, opened from the Home "Trail" item: Dashboard, Sync with
// Mac mini, and the Backcountry mode switch.
class TrailHubActivity final : public UiListActivity {
 public:
  explicit TrailHubActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;

 private:
  enum Row { ROW_DASHBOARD = 0, ROW_SYNC, ROW_BACKCOUNTRY, ROW_COUNT };

  int listCount() const override { return ROW_COUNT; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;

  void refreshRows();

  freeink::ui::ListItem rowItems_[ROW_COUNT]{};
  char syncSubtitle_[48] = "";
};
