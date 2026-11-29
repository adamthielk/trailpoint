#pragma once

#include <HalClock.h>

#include <cstddef>
#include <cstdio>
#include <ctime>

#include "CrossPointSettings.h"

namespace trailfmt {

// Current UTC epoch from the RTC. False if there's no RTC or it was never set.
inline bool now(time_t& out) {
  struct tm lt {};
  if (!halClock.localTime(lt)) return false;
  if (lt.tm_year + 1900 < 2025) return false;  // RTC never set
  lt.tm_isdst = -1;
  out = mktime(&lt);
  return out > 0;
}

// "14:05" or "2:05 PM", following Settings > Clock format.
inline void clock(const time_t t, char* buf, const size_t size) {
  struct tm lt {};
  localtime_r(&t, &lt);
  strftime(buf, size, SETTINGS.clockFormat == 1 ? "%l:%M %p" : "%H:%M", &lt);
  if (buf[0] == ' ') {  // %l pads with a space
    for (size_t i = 0; buf[i]; i++) buf[i] = buf[i + 1];
  }
}

// "Sat 14:05"
inline void dayClock(const time_t t, char* buf, const size_t size) {
  struct tm lt {};
  localtime_r(&t, &lt);
  char day[8];
  strftime(day, sizeof(day), "%a", &lt);
  char hm[12];
  clock(t, hm, sizeof(hm));
  snprintf(buf, size, "%s %s", day, hm);
}

}  // namespace trailfmt
