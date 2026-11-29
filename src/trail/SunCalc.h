#pragma once

#include <ctime>

// Sun and moon times computed on the device (NOAA approximation, about a
// minute of error), so the dashboard works with no Wi-Fi.
namespace suncalc {

struct SunTimes {
  bool valid = false;     // false during polar day/night
  time_t dawn = 0;        // civil twilight start (-6°)
  time_t sunrise = 0;
  time_t goldenAmEnd = 0; // sun reaches +6°
  time_t noon = 0;
  time_t goldenPmStart = 0;
  time_t sunset = 0;
  time_t dusk = 0;        // civil twilight end
};

// Times for the local calendar day that contains `localNoon` (UTC epoch).
SunTimes forDay(time_t anyTimeThatDay, double lat, double lon);

// Moon phase: 0 = new, 0.25 = first quarter, 0.5 = full, 0.75 = last quarter.
double moonPhase(time_t when);
// Illuminated fraction 0..1.
double moonIllumination(double phase);
// English name for the phase ("Waxing gibbous").
const char* moonPhaseName(double phase);

}  // namespace suncalc
