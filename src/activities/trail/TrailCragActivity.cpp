#include "TrailCragActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "trail/SunCalc.h"
#include "trail/TrailFormat.h"

namespace fui = freeink::ui;

const char* TrailCragActivity::headerTitle() const {
  const TrailStore& t = TRAIL_STORE;
  return placeIndex_ >= 0 && placeIndex_ < t.placeCount ? t.places[placeIndex_].name : tr(STR_TRAIL_CRAGS);
}

TrailCragActivity::RowText& TrailCragActivity::addRow(const char* heading) {
  const int i = rowCount_ < MAX_ROWS ? rowCount_++ : MAX_ROWS - 1;
  rowText_[i] = RowText{};
  rowItems_[i] = fui::ListItem{};
  rowItems_[i].sectionHeading = heading;
  rowItems_[i].actionValue = static_cast<int16_t>(i);
  return rowText_[i];
}

void TrailCragActivity::onEnter() {
  rowCount_ = 0;
  const TrailStore& t = TRAIL_STORE;
  if (placeIndex_ >= 0 && placeIndex_ < t.placeCount) {
    const TrailStore::Place& p = t.places[placeIndex_];

    if (p.call[0]) {
      RowText& r = addRow(tr(STR_TRAIL_CONDITIONS));
      snprintf(r.label, sizeof(r.label), "%s", p.call);
    }

    // Forecast
    if (p.dayCount == 0) {
      RowText& r = addRow(tr(STR_TRAIL_FORECAST));
      snprintf(r.label, sizeof(r.label), "%s", tr(STR_TRAIL_NO_FORECAST));
    }
    for (int d = 0; d < p.dayCount; d++) {
      const TrailStore::Day& day = p.days[d];
      RowText& r = addRow(d == 0 ? tr(STR_TRAIL_FORECAST) : nullptr);
      snprintf(r.label, sizeof(r.label), "%s  %s", day.day, day.sky);
      snprintf(r.value, sizeof(r.value), "%d°/%d°", day.hi, day.lo);
      if (day.precip >= 0) {
        snprintf(r.subtitle, sizeof(r.subtitle), "%d%% precip, wind %u mph", day.precip, day.wind);
      } else {
        snprintf(r.subtitle, sizeof(r.subtitle), "Wind %u mph", day.wind);
      }
    }

    // Sun at the crag itself
    time_t now = 0;
    if (trailfmt::now(now) && (p.lat != 0 || p.lon != 0)) {
      const suncalc::SunTimes s = suncalc::forDay(now, p.lat, p.lon);
      if (s.valid) {
        struct SunRow {
          StrId label;
          time_t when;
        };
        const SunRow rows[] = {
            {StrId::STR_TRAIL_DAWN, s.dawn},           {StrId::STR_TRAIL_SUNRISE, s.sunrise},
            {StrId::STR_TRAIL_GOLDEN_AM, s.goldenAmEnd}, {StrId::STR_TRAIL_GOLDEN_PM, s.goldenPmStart},
            {StrId::STR_TRAIL_SUNSET, s.sunset},       {StrId::STR_TRAIL_DUSK, s.dusk},
        };
        bool first = true;
        for (const SunRow& sr : rows) {
          RowText& r = addRow(first ? tr(STR_TRAIL_SUN_HERE) : nullptr);
          first = false;
          snprintf(r.label, sizeof(r.label), "%s", I18N.get(sr.label));
          trailfmt::clock(sr.when, r.value, sizeof(r.value));
        }
      }
    }

    RowText& loc = addRow();
    snprintf(loc.label, sizeof(loc.label), "%.4f, %.4f", p.lat, p.lon);
  }

  for (int i = 0; i < rowCount_; i++) {
    rowItems_[i].label = rowText_[i].label;
    rowItems_[i].value = rowText_[i].value[0] ? rowText_[i].value : nullptr;
    rowItems_[i].subtitle = rowText_[i].subtitle[0] ? rowText_[i].subtitle : nullptr;
  }
  UiListActivity::onEnter();
}

void TrailCragActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  fui::ListProps props;
  props.items = rowItems_;
  props.count = static_cast<uint16_t>(rowCount_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.valueInset = 8;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}
