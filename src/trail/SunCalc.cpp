#include "SunCalc.h"

#include <cmath>

namespace suncalc {
namespace {
constexpr double PI_D = 3.14159265358979323846;
constexpr double RAD = PI_D / 180.0;
constexpr double J1970 = 2440588.0;
constexpr double J2000 = 2451545.0;
constexpr double J0 = 0.0009;
constexpr double OBLIQUITY = RAD * 23.4397;

double toDays(const time_t t) { return static_cast<double>(t) / 86400.0 - 0.5 + J1970 - J2000; }
time_t fromJulian(const double j) { return static_cast<time_t>(llround((j + 0.5 - J1970) * 86400.0)); }

double meanAnomaly(const double d) { return RAD * (357.5291 + 0.98560028 * d); }
double eclipticLongitude(const double m) {
  const double c = RAD * (1.9148 * sin(m) + 0.02 * sin(2 * m) + 0.0003 * sin(3 * m));
  return m + c + RAD * 102.9372 + PI_D;
}
double declination(const double l) { return asin(sin(OBLIQUITY) * sin(l)); }
double approxTransit(const double ht, const double lw, const double n) { return J0 + (ht + lw) / (2 * PI_D) + n; }
double transitJ(const double ds, const double m, const double l) {
  return J2000 + ds + 0.0053 * sin(m) - 0.0069 * sin(2 * l);
}

// Julian date when the sun sets through altitude h (radians); NaN if it never does.
double setJ(const double h, const double lw, const double phi, const double dec, const double n, const double m,
            const double l) {
  const double x = (sin(h) - sin(phi) * sin(dec)) / (cos(phi) * cos(dec));
  if (x < -1.0 || x > 1.0) return NAN;
  return transitJ(approxTransit(acos(x), lw, n), m, l);
}
}  // namespace

SunTimes forDay(const time_t anyTimeThatDay, const double lat, const double lon) {
  // Anchor on local noon so the "day" matches the reader's calendar.
  struct tm lt {};
  localtime_r(&anyTimeThatDay, &lt);
  lt.tm_hour = 12;
  lt.tm_min = 0;
  lt.tm_sec = 0;
  lt.tm_isdst = -1;
  const time_t localNoon = mktime(&lt);

  const double lw = RAD * -lon;
  const double phi = RAD * lat;
  const double d = toDays(localNoon);
  const double n = round(d - J0 - lw / (2 * PI_D));
  const double ds = approxTransit(0, lw, n);
  const double m = meanAnomaly(ds);
  const double l = eclipticLongitude(m);
  const double dec = declination(l);
  const double jNoon = transitJ(ds, m, l);

  SunTimes out;
  const double jSet = setJ(RAD * -0.833, lw, phi, dec, n, m, l);
  const double jDusk = setJ(RAD * -6.0, lw, phi, dec, n, m, l);
  const double jGold = setJ(RAD * 6.0, lw, phi, dec, n, m, l);
  if (std::isnan(jSet) || std::isnan(jDusk) || std::isnan(jGold)) return out;

  out.valid = true;
  out.noon = fromJulian(jNoon);
  out.sunset = fromJulian(jSet);
  out.sunrise = fromJulian(jNoon - (jSet - jNoon));
  out.dusk = fromJulian(jDusk);
  out.dawn = fromJulian(jNoon - (jDusk - jNoon));
  out.goldenPmStart = fromJulian(jGold);
  out.goldenAmEnd = fromJulian(jNoon - (jGold - jNoon));
  return out;
}

double moonPhase(const time_t when) {
  constexpr double SYNODIC = 29.530588853;
  constexpr time_t KNOWN_NEW_MOON = 947182440;  // 2000-01-06 18:14 UTC
  double days = static_cast<double>(when - KNOWN_NEW_MOON) / 86400.0;
  double phase = fmod(days / SYNODIC, 1.0);
  if (phase < 0) phase += 1.0;
  return phase;
}

double moonIllumination(const double phase) { return (1.0 - cos(2 * PI_D * phase)) / 2.0; }

const char* moonPhaseName(const double p) {
  if (p < 0.03 || p >= 0.97) return "New moon";
  if (p < 0.22) return "Waxing crescent";
  if (p < 0.28) return "First quarter";
  if (p < 0.47) return "Waxing gibbous";
  if (p < 0.53) return "Full moon";
  if (p < 0.72) return "Waning gibbous";
  if (p < 0.78) return "Last quarter";
  return "Waning crescent";
}

}  // namespace suncalc
