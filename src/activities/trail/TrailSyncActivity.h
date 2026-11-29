#pragma once

#include <I18n.h>

#include <string>

#include "activities/Activity.h"

// One-tap sync with the Mac mini bridge: joins saved Wi-Fi, pulls the
// conditions JSON and the live books, sets the clock, then drops Wi-Fi.
// Bridge URL and key come from /TrailPoint/config.json on the SD card.
class TrailSyncActivity final : public Activity {
 public:
  explicit TrailSyncActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("TrailSync", renderer, mappedInput) {}

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  bool skipLoopDelay() override { return true; }
  void render(RenderLock&&) override;

 private:
  enum State { WAITING_WIFI, SYNCING, SUCCESS, NO_CONFIG, NO_WIFI, LOW_MEMORY, FAILED, BLOCKED, LEAVING };
  State state = WAITING_WIFI;
  StrId stepLabel = StrId::STR_TRAIL_SYNCING;
  int booksOk = 0;
  int booksTotal = 0;
  int httpStatus = 0;
  std::string url;
  std::string key;
  bool shouldTearDownWifiOnExit = false;

  bool readConfig();
  void runSync();
  void setStep(StrId label);
};
