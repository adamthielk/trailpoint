#pragma once

#include "activities/UiListActivity.h"
#include "trail/TrailStore.h"

// Read-only Trail Dashboard: time, sun and moon (computed on the device), and
// the crag weather, avalanche danger and books in progress cached by the last
// Mac mini sync.
class TrailDashboardActivity final : public UiListActivity {
 public:
  explicit TrailDashboardActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("TrailDashboard", renderer, mappedInput) {}
  void onEnter() override;
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

 private:
  // 1 banner + 2 now + 7 sun + 1 moon + places + avalanche + reading + 1 sync
  static constexpr int MAX_ROWS = 12 + TrailStore::MAX_PLACES + TrailStore::MAX_AVY + TrailStore::MAX_READING;

  struct RowText {
    char label[48];
    char value[24];
    char subtitle[96];
  };

  int listCount() const override { return rowCount_; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
  void onBackButton() override;

  // Adds a row; returns it so the caller can fill the text buffers.
  RowText& addRow(const char* heading = nullptr);
  void buildRows();

  freeink::ui::ListItem rowItems_[MAX_ROWS]{};
  RowText rowText_[MAX_ROWS]{};
  int8_t rowPlace_[MAX_ROWS]{};  // place index for crag rows, -1 otherwise
  int rowCount_ = 0;
};
