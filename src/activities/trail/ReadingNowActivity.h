#pragma once

#include "activities/UiListActivity.h"
#include "trail/TrailStore.h"

// BOOKS IN PROGRESS, in the Reading folder: the books and percents crosspoint-sync
// reported at the last Mac mini sync (TrailStore::reading), read-only.
class ReadingNowActivity final : public UiListActivity {
 public:
  explicit ReadingNowActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("ReadingNow", renderer, mappedInput) {}
  void onEnter() override;
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

 private:
  // the books, or one "nothing yet" row, plus the last-sync row
  static constexpr int MAX_ROWS = TrailStore::MAX_READING + 1;

  struct RowText {
    char label[48];
    char value[24];
  };

  int listCount() const override { return rowCount_; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}
  const char* headerTitle() const override;
  void onBackButton() override;

  freeink::ui::ListItem rowItems_[MAX_ROWS]{};
  RowText rowText_[MAX_ROWS]{};
  int rowCount_ = 0;
};
