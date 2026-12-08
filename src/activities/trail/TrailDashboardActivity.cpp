#include "TrailDashboardActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>
#include <cstring>

#include <Memory.h>

#include "MappedInputManager.h"
#include "apps_local/Shelf.h"
#include "TrailCragActivity.h"
#include "components/UITheme.h"
#include "trail/SunCalc.h"
#include "trail/TrailFormat.h"

namespace fui = freeink::ui;

namespace {
const char* dangerName(const uint8_t level) {
  switch (level) {
    case 1:
      return tr(STR_TRAIL_DANGER_LOW);
    case 2:
      return tr(STR_TRAIL_DANGER_MODERATE);
    case 3:
      return tr(STR_TRAIL_DANGER_CONSIDERABLE);
    case 4:
      return tr(STR_TRAIL_DANGER_HIGH);
    case 5:
      return tr(STR_TRAIL_DANGER_EXTREME);
    default:
      return tr(STR_TRAIL_DANGER_NONE);
  }
}

// "45°/28°"
void hiLo(const TrailStore::Day& d, char* buf, const size_t size) { snprintf(buf, size, "%d°/%d°", d.hi, d.lo); }

// "Sunny, 10% precip, wind 12 mph"
void dayDetail(const TrailStore::Day& d, char* buf, const size_t size) {
  if (d.precip >= 0) {
    snprintf(buf, size, "%s, %d%% precip, wind %u mph", d.sky, d.precip, d.wind);
  } else {
    snprintf(buf, size, "%s, wind %u mph", d.sky, d.wind);
  }
}
}  // namespace

std::unique_ptr<Activity> TrailDashboardActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TrailDashboardActivity>(renderer, mappedInput);
}

const char* TrailDashboardActivity::headerTitle() const { return tr(STR_TRAIL_DASHBOARD); }

void TrailDashboardActivity::onBackButton() { shelf::leave(renderer, mappedInput); }

void TrailDashboardActivity::onEnter() {
  TRAIL_STORE.ensureLoaded();
  buildRows();
  UiListActivity::onEnter();
}

TrailDashboardActivity::RowText& TrailDashboardActivity::addRow(const char* heading) {
  // Callers stay under MAX_ROWS; reuse the last slot rather than overflow.
  const int i = rowCount_ < MAX_ROWS ? rowCount_++ : MAX_ROWS - 1;
  rowText_[i] = RowText{};
  rowItems_[i] = fui::ListItem{};
  rowItems_[i].sectionHeading = heading;
  rowItems_[i].actionValue = static_cast<int16_t>(i);
  rowPlace_[i] = -1;
  return rowText_[i];
}

void TrailDashboardActivity::buildRows() {
  rowCount_ = 0;
  const TrailStore& t = TRAIL_STORE;

  if (t.backcountry) {
    RowText& r = addRow();
    snprintf(r.label, sizeof(r.label), "%s", tr(STR_TRAIL_BACKCOUNTRY_ON));
  }

  // ----- Now -----
  time_t now = 0;
  const bool haveTime = trailfmt::now(now);
  {
    RowText& r = addRow(tr(STR_TRAIL_NOW));
    if (haveTime) {
      struct tm lt {};
      localtime_r(&now, &lt);
      strftime(r.label, sizeof(r.label), "%A, %B %e", &lt);
      trailfmt::clock(now, r.value, sizeof(r.value));
    } else {
      snprintf(r.label, sizeof(r.label), "%s", tr(STR_TRAIL_CLOCK_NOT_SET));
    }
    snprintf(r.subtitle, sizeof(r.subtitle), "%s (%.3f, %.3f)", t.homeName, t.homeLat, t.homeLon);
  }

  // ----- Sun & moon -----
  if (haveTime) {
    const suncalc::SunTimes s = suncalc::forDay(now, t.homeLat, t.homeLon);
    if (s.valid) {
      struct SunRow {
        StrId label;
        time_t when;
      };
      const SunRow sunRows[] = {
          {StrId::STR_TRAIL_DAWN, s.dawn},           {StrId::STR_TRAIL_SUNRISE, s.sunrise},
          {StrId::STR_TRAIL_GOLDEN_AM, s.goldenAmEnd}, {StrId::STR_TRAIL_GOLDEN_PM, s.goldenPmStart},
          {StrId::STR_TRAIL_SUNSET, s.sunset},       {StrId::STR_TRAIL_DUSK, s.dusk},
      };
      bool first = true;
      for (const SunRow& sr : sunRows) {
        RowText& r = addRow(first ? tr(STR_TRAIL_SUN) : nullptr);
        first = false;
        snprintf(r.label, sizeof(r.label), "%s", I18N.get(sr.label));
        trailfmt::clock(sr.when, r.value, sizeof(r.value));
      }
      const long daylight = static_cast<long>(s.sunset - s.sunrise);
      RowText& r = addRow();
      snprintf(r.label, sizeof(r.label), "%s", tr(STR_TRAIL_DAYLIGHT));
      snprintf(r.value, sizeof(r.value), "%ldh %02ldm", daylight / 3600, (daylight % 3600) / 60);
    }

    const double phase = suncalc::moonPhase(now);
    RowText& m = addRow(tr(STR_TRAIL_MOON));
    snprintf(m.label, sizeof(m.label), "%s", suncalc::moonPhaseName(phase));
    snprintf(m.value, sizeof(m.value), "%d%%", static_cast<int>(suncalc::moonIllumination(phase) * 100.0 + 0.5));
  }

  // ----- Crag weather -----
  if (t.placeCount == 0) {
    RowText& r = addRow(tr(STR_TRAIL_CRAGS));
    snprintf(r.label, sizeof(r.label), "%s", tr(STR_TRAIL_NO_CRAGS));
  }
  for (int i = 0; i < t.placeCount; i++) {
    const TrailStore::Place& p = t.places[i];
    RowText& r = addRow(i == 0 ? tr(STR_TRAIL_CRAGS) : nullptr);
    rowPlace_[rowCount_ - 1] = static_cast<int8_t>(i);
    snprintf(r.label, sizeof(r.label), "%s", p.name);
    if (p.dayCount == 0) {
      snprintf(r.value, sizeof(r.value), "›");
      continue;
    }
    hiLo(p.days[0], r.value, sizeof(r.value));
    strncat(r.value, " ›", sizeof(r.value) - strlen(r.value) - 1);
    char today[64];
    dayDetail(p.days[0], today, sizeof(today));
    size_t used = p.call[0] ? snprintf(r.subtitle, sizeof(r.subtitle), "%s · %s", p.call, today)
                            : snprintf(r.subtitle, sizeof(r.subtitle), "%s", today);
    for (int d = 1; d < p.dayCount && used < sizeof(r.subtitle); d++) {
      used += snprintf(r.subtitle + used, sizeof(r.subtitle) - used, " · %s %d°/%d°", p.days[d].day, p.days[d].hi,
                       p.days[d].lo);
    }
  }

  // ----- Avalanche (winter only; the bridge sends nothing off-season) -----
  for (int i = 0; i < t.avyCount; i++) {
    RowText& r = addRow(i == 0 ? tr(STR_TRAIL_AVALANCHE) : nullptr);
    snprintf(r.label, sizeof(r.label), "%s", t.avy[i].zone);
    if (t.avy[i].level > 0) {
      snprintf(r.value, sizeof(r.value), "%u %s", t.avy[i].level, dangerName(t.avy[i].level));
    } else {
      snprintf(r.value, sizeof(r.value), "%s", dangerName(0));
    }
  }

  // ----- Reading (books in progress, from crosspoint-sync via the bridge) -----
  for (int i = 0; i < t.readingCount; i++) {
    RowText& r = addRow(i == 0 ? tr(STR_TRAIL_READING) : nullptr);
    snprintf(r.label, sizeof(r.label), "%s", t.reading[i].title);
    snprintf(r.value, sizeof(r.value), "%u%%", t.reading[i].pct);
  }

  // ----- Last sync -----
  {
    RowText& r = addRow();
    snprintf(r.label, sizeof(r.label), "%s", tr(STR_TRAIL_SYNC_LAST));
    if (t.lastSync == 0) {
      snprintf(r.value, sizeof(r.value), "%s", tr(STR_TRAIL_SYNC_NEVER));
    } else {
      trailfmt::dayClock(static_cast<time_t>(t.lastSync), r.value, sizeof(r.value));
    }
  }

  for (int i = 0; i < rowCount_; i++) {
    rowItems_[i].label = rowText_[i].label;
    rowItems_[i].value = rowText_[i].value[0] ? rowText_[i].value : nullptr;
    rowItems_[i].subtitle = rowText_[i].subtitle[0] ? rowText_[i].subtitle : nullptr;
  }
}

void TrailDashboardActivity::activateIndex(const int index) {
  if (index < 0 || index >= rowCount_ || rowPlace_[index] < 0) return;  // only crag rows open
  app.clearTapFlash();
  nav.selected = index;
  startActivityForResult(std::make_unique<TrailCragActivity>(renderer, mappedInput, rowPlace_[index]),
                         [this](const ActivityResult&) { requestUpdate(); });
}

void TrailDashboardActivity::buildScreen(UiScreen& screen) {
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
  props.subtitleText.maxLines = 2;
  syncListViewport(screen, props);
  screen.list(props);
}
