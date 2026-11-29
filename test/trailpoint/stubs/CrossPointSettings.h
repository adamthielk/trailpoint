#pragma once
#include <cstdint>
// Host stand-in with only the fields TrailStore touches.
class CrossPointSettings {
 public:
  static CrossPointSettings& getInstance() {
    static CrossPointSettings s;
    return s;
  }
  uint8_t sleepTimeoutMinutes = 10;
  uint8_t frontlightBrightness = 60;
  uint8_t frontlightWarmth = 50;
  int saves = 0;
  bool saveToFile() {
    saves++;
    return true;
  }
};
#define SETTINGS CrossPointSettings::getInstance()
