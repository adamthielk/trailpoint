#pragma once

#include "activities/UiListActivity.h"

// Backcountry mode switch, from the Trail shelf folder: short sleep, dim warm
// light, Wi-Fi sync off. Turning it off restores the saved settings.
class TrailBackcountryActivity final : public UiListActivity {
 public:
  explicit TrailBackcountryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("TrailBackcountry", renderer, mappedInput) {}
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;

 private:
  enum Row { ROW_TOGGLE = 0, ROW_SLEEP, ROW_LIGHT, ROW_SYNC, ROW_COUNT };

  int listCount() const override { return ROW_COUNT; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override;
  const char* headerTitle() const override;

  void refreshRows();

  freeink::ui::ListItem rowItems_[ROW_COUNT]{};
  char sleepValue_[16] = "";
  char lightValue_[24] = "";
};
