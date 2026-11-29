#pragma once
#include <cstdint>
// Host stand-in: records what TrailStore asked the light to do.
class HalFrontlight {
 public:
  static HalFrontlight& getInstance() {
    static HalFrontlight f;
    return f;
  }
  bool present() const { return true; }
  void setBrightness(uint8_t v) { brightness = v; }
  void setWarmth(uint8_t v) { warmth = v; }
  uint8_t brightness = 0;
  uint8_t warmth = 0;
};
#define Frontlight HalFrontlight::getInstance()
