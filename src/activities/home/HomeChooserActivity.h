#pragma once

#include "activities/UiListActivity.h"

// TrailPoint: the small list a combined Home row opens (Library / Browse Files,
// Games / Apps, Plugins / File Transfer). Returns MenuResult{row}, or a
// cancelled result on Back; Home does the opening.
class HomeChooserActivity final : public UiListActivity {
 public:
  static constexpr int MAX_CHOICES = 2;

  HomeChooserActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* title,
                      const char* const (&labels)[MAX_CHOICES])
      : UiListActivity("HomeChooser", renderer, mappedInput), title_(title) {
    for (int i = 0; i < MAX_CHOICES; i++) {
      items_[i].label = labels[i];
      items_[i].actionValue = static_cast<int16_t>(i);
    }
  }

 private:
  int listCount() const override { return MAX_CHOICES; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override { return title_; }
  void onBackButton() override;

  const char* title_;
  freeink::ui::ListItem items_[MAX_CHOICES]{};
};
