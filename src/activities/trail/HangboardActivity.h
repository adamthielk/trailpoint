#pragma once

#include <cstdint>

#include "activities/UiListActivity.h"
#include "trail/Hangboard.h"

// Hangboard: pick a workout. HangboardRunActivity runs it.
class HangboardActivity final : public UiListActivity {
 public:
  explicit HangboardActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("Hangboard", renderer, mappedInput) {}
  void onEnter() override;
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

 private:
  int listCount() const override { return hangboard::kWorkoutCount; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
  void onBackButton() override;

  freeink::ui::ListItem rowItems_[hangboard::kWorkoutCount]{};
  char subtitle_[hangboard::kWorkoutCount][64]{};
};

// The running timer: phase, a big countdown, set and rep. Confirm pauses, Back
// stops. Each finished or stopped session is appended to
// /TrailPoint/hangboard-log.csv.
class HangboardRunActivity final : public Activity {
 public:
  HangboardRunActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int workout)
      : Activity("HangboardRun", renderer, mappedInput), workout_(workout) {}
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return running_; }

 private:
  uint32_t elapsedSeconds() const;
  void logSession(const hangboard::Step& at);

  const int workout_;
  uint32_t startMs_ = 0;
  uint32_t bankedMs_ = 0;  // time run before the last pause
  bool running_ = false;
  bool logged_ = false;
  uint32_t shownSecond_ = UINT32_MAX;
  hangboard::Phase shownPhase_ = hangboard::Phase::Ready;
};
