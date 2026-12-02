#include "TrailTheme.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "CrossPointSettings.h"
#include "components/HeaderBackTapTarget.h"
#include "fontIds.h"
#include "trail/TrailTopo.h"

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

constexpr int kBorder = 2;
constexpr int kIconSize = 32;
constexpr const char* kMonths[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                     "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

// GfxRenderer::drawIcon only paints ink; the selected row needs it in white.
// Same bit layout and orientation mapping as drawIcon.
void drawIconColor(const GfxRenderer& renderer, const uint8_t* bitmap, const int x, const int y, const bool black) {
  constexpr int rowBytes = (kIconSize + 7) / 8;
  for (int row = 0; row < kIconSize; row++) {
    for (int col = 0; col < kIconSize; col++) {
      if (((bitmap[row * rowBytes + (col >> 3)] >> (7 - (col & 7))) & 1) == 0) {
        renderer.drawPixel(x + (kIconSize - 1 - row), y + col, black);
      }
    }
  }
}

// Home's topo background. The book card is left clear here (a restored cover
// snapshot is already on screen); the menu rows paint themselves white.
void drawHomeTopo(const GfxRenderer& renderer) {
  const int w = std::min(renderer.getScreenWidth(), TRAIL_TOPO_W);
  const int h = std::min(renderer.getScreenHeight(), TRAIL_TOPO_H);
  const auto& m = LyraMetrics::values;
  const int cardX0 = m.contentSidePadding, cardX1 = renderer.getScreenWidth() - m.contentSidePadding;
  const int cardY0 = m.homeTopPadding, cardY1 = m.homeTopPadding + m.homeCoverTileHeight;
  constexpr int rowBytes = TRAIL_TOPO_W / 8;
  for (int y = 0; y < h; ++y) {
    const bool cardRow = y >= cardY0 && y < cardY1;
    for (int xb = 0; xb < (w + 7) / 8; ++xb) {
      const uint8_t bits = TRAIL_TOPO[y * rowBytes + xb];
      if (!bits) continue;
      for (int bit = 0; bit < 8; ++bit) {
        const int x = xb * 8 + bit;
        if (x >= w || !(bits & (0x80 >> bit)) || (cardRow && x >= cardX0 && x < cardX1)) continue;
        renderer.drawPixel(x, y, true);
      }
    }
  }
}

// Home's status bar: date left, time centred, battery right, white on black.
void drawHomeBar(const GfxRenderer& renderer, const Rect rect) {
  // Stops short of the band's foot so the book card below keeps a gap.
  constexpr int kGap = 6;
  const Rect bar{rect.x, rect.y, rect.width, rect.height - kGap};
  renderer.fillRect(0, 0, renderer.getScreenWidth(), bar.y + bar.height, true);
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int textY = bar.y + (bar.height - lineHeight) / 2;
  const int side = 18;

  struct tm now {};
  if (halClock.isAvailable() && halClock.localTime(now)) {
    char date[12];
    snprintf(date, sizeof(date), "%02d %s", now.tm_mday, kMonths[now.tm_mon % 12]);
    renderer.drawText(UI_12_FONT_ID, bar.x + side, textY, date, false, EpdFontFamily::BOLD);
    char clock[10];
    if (halClock.formatTime(clock, sizeof(clock), SETTINGS.clockFormat == 1)) {
      const int w = renderer.getTextWidth(UI_12_FONT_ID, clock, EpdFontFamily::BOLD);
      renderer.drawText(UI_12_FONT_ID, (renderer.getScreenWidth() - w) / 2, textY, clock, false, EpdFontFamily::BOLD);
    }
  }

  const uint16_t raw = powerManager.getBatteryPercentage();
  const int percent = raw > 100 ? 100 : raw;
  constexpr int battW = 22, battH = 12;
  const int battX = renderer.getScreenWidth() - side - battW - 3;
  const int battY = bar.y + (bar.height - battH) / 2;
  renderer.drawRect(battX, battY, battW, battH, false);
  renderer.fillRect(battX + battW, battY + 3, 3, battH - 6, false);
  const int fill = (battW - 4) * percent / 100;
  if (fill > 0) renderer.fillRect(battX + 2, battY + 2, fill, battH - 4, false);
  if (SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_BATTERY_PERCENTAGE::HIDE_ALWAYS) {
    char text[8];
    snprintf(text, sizeof(text), "%d%%", percent);
    const int w = renderer.getTextWidth(UI_10_FONT_ID, text);
    renderer.drawText(UI_10_FONT_ID, battX - 6 - w, bar.y + (bar.height - renderer.getLineHeight(UI_10_FONT_ID)) / 2,
                      text, false);
  }
}
}  // namespace

void TrailTheme::drawHeader(const GfxRenderer& renderer, const Rect rect, const char* title, const char* subtitle,
                            const bool backButton) const {
  // Home is the only header with no title, no back button and a short band.
  if (title == nullptr && !backButton && rect.height < LyraMetrics::values.headerHeight) {
    HeaderBackTapTarget::clear();
    drawHomeTopo(renderer);
    drawHomeBar(renderer, rect);
    return;
  }

  LyraTheme::drawHeader(renderer, rect, title, subtitle, backButton);

  // Right half only, so a left-aligned title stays clear.
  const int x0 = rect.x + rect.width / 2;
  const int width = rect.width - rect.width / 2 - 12;
  const int base = rect.y + rect.height - 3;
  if (width <= 0) return;

  // Keep the ridge in the bottom third of the band, clear of the battery and clock.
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

void TrailTheme::drawButtonMenu(GfxRenderer& renderer, const Rect rect, const int buttonCount, const int selectedIndex,
                                const std::function<std::string(int index)>& buttonLabel,
                                const std::function<UIIcon(int index)>& rowIcon, const int rowSpacing,
                                const int rowHeight) const {
  const int spacing = rowSpacing >= 0 ? rowSpacing : LyraMetrics::values.menuSpacing;
  const int height = rowHeight > 0 ? rowHeight : LyraMetrics::values.menuRowHeight;
  const int x = rect.x + LyraMetrics::values.contentSidePadding;
  const int width = rect.width - 2 * LyraMetrics::values.contentSidePadding;
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);

  for (int i = 0; i < buttonCount; ++i) {
    // Rows keep the caller's pitch (touch hit-tests on it) but each box fills
    // its gap too, so the list reads as one framed stack.
    const int y = rect.y + i * (height + spacing);
    const bool last = i == buttonCount - 1;
    const int boxHeight = last ? height : height + spacing;
    const bool selected = selectedIndex == i;
    renderer.fillRect(x, y, width, boxHeight, selected);  // white hides Home's topo behind the rows
    renderer.drawRect(x, y, width, boxHeight + (last ? 0 : kBorder), kBorder, true);

    int textX = x + 16;
    const int textY = y + (boxHeight - lineHeight) / 2;
    if (rowIcon != nullptr) {
      if (const uint8_t* icon = menuIcon(rowIcon(i))) {
        drawIconColor(renderer, icon, textX, y + (boxHeight - kIconSize) / 2, !selected);
        textX += kIconSize + 10;
      }
    }
    renderer.drawText(UI_12_FONT_ID, textX, textY, buttonLabel(i).c_str(), !selected);
  }
}

void TrailTheme::drawRecentBookCover(GfxRenderer& renderer, const Rect rect, const std::vector<RecentBook>& recentBooks,
                                     const int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                     bool& bufferRestored, std::function<bool()> storeCoverBuffer) const {
  LyraTheme::drawRecentBookCover(renderer, rect, recentBooks, selectorIndex, coverRendered, coverBufferStored,
                                 bufferRestored, std::move(storeCoverBuffer));
  const int pad = LyraMetrics::values.contentSidePadding;
  renderer.drawRect(rect.x + pad, rect.y, rect.width - 2 * pad, rect.height, kBorder, true);
}
