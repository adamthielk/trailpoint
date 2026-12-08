#pragma once

#include "activities/UiListActivity.h"

// Trail > Live books / Field books: the bridge's books by name, opened straight
// into the reader. A book that hasn't synced yet is listed but can't be opened.
class TrailBooksActivity final : public UiListActivity {
 public:
  struct Book {
    const char* title;
    const char* path;
  };

  TrailBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* title, const Book* books,
                     int count)
      : UiListActivity("TrailBooks", renderer, mappedInput), title_(title), books_(books), count_(count) {}
  void onEnter() override;
  static std::unique_ptr<Activity> createLive(GfxRenderer& renderer, MappedInputManager& mappedInput);
  static std::unique_ptr<Activity> createField(GfxRenderer& renderer, MappedInputManager& mappedInput);

 private:
  static constexpr int MAX_BOOKS = 16;

  int listCount() const override { return count_; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override { return title_; }
  void onBackButton() override;

  const char* title_;
  const Book* books_;
  int count_;
  bool present_[MAX_BOOKS]{};
  freeink::ui::ListItem rowItems_[MAX_BOOKS]{};
};
