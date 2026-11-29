#include "TrailTheme.h"

#include <GfxRenderer.h>

namespace {
// Ridge profile: x as a fraction of the drawn width (per mille), height in px
// above the header's bottom edge. Two peaks with a notch, like the Flatirons.
struct RidgePoint {
  int16_t xPermille;
  int8_t height;
};
constexpr RidgePoint RIDGE[] = {
    {0, 0},    {120, 4},  {210, 9},  {270, 6},  {340, 14}, {390, 18}, {430, 12}, {480, 15},
    {560, 7},  {620, 10}, {700, 22}, {745, 26}, {790, 17}, {850, 11}, {920, 5},  {1000, 0},
};
}  // namespace

void TrailTheme::drawHeader(const GfxRenderer& renderer, const Rect rect, const char* title, const char* subtitle,
                            const bool backButton) const {
  LyraTheme::drawHeader(renderer, rect, title, subtitle, backButton);

  // Right half only, so a left-aligned title stays clear.
  const int x0 = rect.x + rect.width / 2;
  const int width = rect.width - rect.width / 2 - 12;
  const int base = rect.y + rect.height - 3;
  if (width <= 0) return;

  // Keep the ridge in the bottom third of the band, clear of the battery and
  // clock: Home's band is shorter than other screens'.
  constexpr int kTallestPeak = 26;
  const int maxPeak = rect.height / 3 < kTallestPeak ? rect.height / 3 : kTallestPeak;

  int prevX = x0;
  int prevY = base;
  for (const RidgePoint& p : RIDGE) {
    const int x = x0 + width * p.xPermille / 1000;
    const int y = base - p.height * maxPeak / kTallestPeak;
    renderer.drawLine(prevX, prevY, x, y, 2, true);
    prevX = x;
    prevY = y;
  }
}
