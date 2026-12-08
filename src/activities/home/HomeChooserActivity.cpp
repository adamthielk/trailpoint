#include "HomeChooserActivity.h"

#include <GfxRenderer.h>

#include "components/UITheme.h"

namespace fui = freeink::ui;

void HomeChooserActivity::activateIndex(const int index) {
  if (index < 0 || index >= MAX_CHOICES) return;
  app.clearTapFlash();
  setResult(MenuResult{index});
  finish();
}

void HomeChooserActivity::onBackButton() {
  ActivityResult cancelled;
  cancelled.isCancelled = true;
  setResult(std::move(cancelled));
  finish();
}

void HomeChooserActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = items_;
  props.count = MAX_CHOICES;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}
