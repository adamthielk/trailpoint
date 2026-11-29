#pragma once

#include "activities/UiListActivity.h"
#include "trail/TrailStore.h"

// One crag from the last sync: every forecast day, plus sun and golden-hour
// times computed for the crag's own location.
class TrailCragActivity final : public UiListActivity {
 public:
  TrailCragActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int placeIndex)
      : UiListActivity("TrailCrag", renderer, mappedInput), placeIndex_(placeIndex) {}
  void onEnter() override;

 private:
  static constexpr int MAX_ROWS = TrailStore::MAX_DAYS + 8;

  struct RowText {
    char label[48];
    char value[24];
    char subtitle[64];
  };

  int listCount() const override { return rowCount_; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}
  const char* headerTitle() const override;

  RowText& addRow(const char* heading = nullptr);

  const int placeIndex_;
  freeink::ui::ListItem rowItems_[MAX_ROWS]{};
  RowText rowText_[MAX_ROWS]{};
  int rowCount_ = 0;
};
