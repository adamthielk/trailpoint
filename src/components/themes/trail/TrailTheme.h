#pragma once

#include "components/themes/lyra/LyraTheme.h"

// TrailPoint theme: Lyra layout with a mountain ridgeline along the bottom
// of every header band.
class TrailTheme final : public LyraTheme {
 public:
  void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle = nullptr,
                  bool backButton = true) const override;
};
