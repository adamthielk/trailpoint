#pragma once

#include <cstdint>

// Hangboard timer: the workouts and the clock math. Header-only, with no
// renderer or SD card, so test/trailpoint runs it on a laptop.
namespace hangboard {

struct Workout {
  const char* name;
  uint8_t hang;     // seconds on
  uint8_t rest;     // seconds off between reps
  uint8_t reps;     // hangs per set
  uint8_t sets;
  uint16_t setRest; // seconds between sets
};

// Common protocols. Max hangs are one long rep per set.
constexpr Workout kWorkouts[] = {
    {"Warm-up 10/5", 10, 5, 6, 2, 60},
    {"Repeaters 7/3", 7, 3, 6, 6, 180},
    {"Max hangs 10 s", 10, 0, 1, 5, 180},
    {"Density 20/10", 20, 10, 5, 3, 120},
    {"Min edge 5 s", 5, 0, 1, 6, 120},
};
constexpr int kWorkoutCount = static_cast<int>(sizeof(kWorkouts) / sizeof(kWorkouts[0]));
constexpr uint8_t kLeadIn = 5;  // "get ready" before the first hang

enum class Phase : uint8_t { Ready, Hang, Rest, SetRest, Done };

struct Step {
  Phase phase = Phase::Ready;
  uint8_t set = 1;         // 1-based
  uint8_t rep = 1;         // 1-based
  uint16_t remaining = 0;  // seconds left in this phase
  uint8_t setsDone = 0;    // whole sets finished
};

// Seconds from Start to Done, and where the workout stands t seconds after Start.

// One set: reps hangs with a rest between them (none after the last).
inline uint32_t setSeconds(const Workout& w) { return static_cast<uint32_t>(w.reps) * w.hang + (w.reps - 1u) * w.rest; }

inline uint32_t totalSeconds(const Workout& w) {
  return kLeadIn + static_cast<uint32_t>(w.sets) * setSeconds(w) + (w.sets - 1u) * w.setRest;
}

inline Step stepAt(const Workout& w, uint32_t t) {
  Step s;
  if (t < kLeadIn) {
    s.remaining = static_cast<uint16_t>(kLeadIn - t);
    return s;
  }
  t -= kLeadIn;
  const uint32_t block = setSeconds(w) + w.setRest;  // a set plus the rest after it
  for (uint8_t set = 1; set <= w.sets; set++, t -= block) {
    s.set = set;
    s.setsDone = static_cast<uint8_t>(set - 1);
    if (t < setSeconds(w)) {
      const uint32_t cycle = static_cast<uint32_t>(w.hang) + w.rest;
      s.rep = static_cast<uint8_t>(t / cycle + 1);
      const uint32_t in = t % cycle;
      if (in < w.hang) {
        s.phase = Phase::Hang;
        s.remaining = static_cast<uint16_t>(w.hang - in);
      } else {
        s.phase = Phase::Rest;
        s.remaining = static_cast<uint16_t>(cycle - in);
      }
      return s;
    }
    if (set == w.sets) break;
    if (t < block) {
      s.phase = Phase::SetRest;
      s.rep = w.reps;
      s.setsDone = set;
      s.remaining = static_cast<uint16_t>(block - t);
      return s;
    }
  }
  s.phase = Phase::Done;
  s.set = w.sets;
  s.rep = w.reps;
  s.setsDone = w.sets;
  s.remaining = 0;
  return s;
}


}  // namespace hangboard
