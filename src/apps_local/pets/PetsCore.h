#pragma once

// Pets: the rules, with no screen and no SD card, so they run in host tests.
//
// Two profiles (dinos and dogs), up to six pets each. Every pet has four needs
// that run down in real time -- also while the reader is asleep, because they
// are worked out from the clock when the game opens -- and a stage that comes
// from its age. Nobody dies: a pet left alone gets hungry, bored and messy, and
// says so.
//
// Needs are kept in hundredths (0..10000) so a minute of decay is never rounded
// away to nothing.

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace pets {

constexpr int kProfiles = 2;
constexpr int kMaxPets = 6;
constexpr int kSpecies = 4;
constexpr int kFull = 10000;
constexpr int kNameLen = 12;
constexpr int kHatchTaps = 3;
constexpr uint32_t kClockValid = 1600000000u;  // before 2020: the clock was never set
constexpr uint32_t kMaxCatchUp = 3u * 24u * 3600u;

enum Profile : uint8_t { Dinos = 0, Dogs = 1 };
enum Stage : uint8_t { Egg, Baby, Kid, Adult };
enum Mood : uint8_t { Happy, Okay, Hungry, Bored, Tired, Messy, Asleep, Hatching };

struct Pet {
  bool used = false;
  uint8_t species = 0;
  char name[kNameLen] = {};
  uint32_t born = 0;      // when it hatched or arrived; 0 while still an egg
  uint32_t last = 0;      // needs are up to date as of this time
  int16_t food = 8000, fun = 8000, energy = 8000, clean = kFull;
  uint8_t poops = 0;
  bool asleep = false;
  uint8_t taps = 0;       // taps on the egg so far
  uint16_t poopClock = 0; // awake seconds since the last poop, in minutes
};

struct World {
  Pet pets[kProfiles][kMaxPets];
};

inline int clampNeed(int v) { return v < 0 ? 0 : v > kFull ? kFull : v; }

inline bool isEgg(const Pet& p) { return p.born == 0; }

inline Stage stageOf(const Pet& p, uint32_t now) {
  if (isEgg(p)) return Egg;
  if (now < kClockValid || now < p.born) return Baby;
  const uint32_t age = now - p.born;
  if (age < 24u * 3600u) return Baby;
  if (age < 3u * 24u * 3600u) return Kid;
  return Adult;
}

inline int ageDays(const Pet& p, uint32_t now) {
  if (isEgg(p) || now < kClockValid || now < p.born) return 0;
  return static_cast<int>((now - p.born) / (24u * 3600u));
}

// Hourly rates in hundredths.
constexpr int kFoodPerHour = 700;
constexpr int kFunPerHour = 500;
constexpr int kTiredPerHour = 600;
constexpr int kRestPerHour = 1500;
constexpr int kDirtPerHour = 250;
constexpr int kDirtPerPoopHour = 600;
constexpr int kPoopEveryMinutes = 240;

// Bring a pet's needs up to `now`. Eggs don't need anything.
inline void tick(Pet& p, uint32_t now) {
  if (!p.used) return;
  if (now < kClockValid) return;
  if (p.last < kClockValid || now <= p.last || isEgg(p)) { p.last = now; return; }
  uint32_t dt = now - p.last;
  if (dt < 60) return;  // keep the remainder for next time
  if (dt > kMaxCatchUp) dt = kMaxCatchUp;
  const int minutes = static_cast<int>(dt / 60);
  p.last = now - (dt % 60);

  // A minute at a time, so a nap that fills the energy bar halfway through a
  // long absence wakes the pet up for the rest of it.
  for (int m = 0; m < minutes; m++) {
    p.food = clampNeed(p.food - kFoodPerHour / 60);
    p.fun = clampNeed(p.fun - (p.asleep ? kFunPerHour / 180 : kFunPerHour / 60));
    p.clean = clampNeed(p.clean - (kDirtPerHour + kDirtPerPoopHour * p.poops) / 60);
    if (p.asleep) {
      p.energy = clampNeed(p.energy + kRestPerHour / 60);
      if (p.energy >= kFull) p.asleep = false;
    } else {
      p.energy = clampNeed(p.energy - kTiredPerHour / 60);
      if (++p.poopClock >= kPoopEveryMinutes) {
        p.poopClock = 0;
        if (p.poops < 3) p.poops++;
      }
    }
  }
}

inline Mood moodOf(const Pet& p) {
  if (isEgg(p)) return Hatching;
  if (p.asleep) return Asleep;
  if (p.food < 2500) return Hungry;
  if (p.poops > 0 || p.clean < 3000) return Messy;
  if (p.energy < 2000) return Tired;
  if (p.fun < 2500) return Bored;
  if (p.food > 6500 && p.fun > 6500 && p.energy > 4000 && p.clean > 6000) return Happy;
  return Okay;
}

enum class Result : uint8_t { Done, NotHungry, TooTired, Asleep, AlreadyClean, IsEgg, Hatched, Cracked };

inline Result feed(Pet& p) {
  if (isEgg(p)) return Result::IsEgg;
  if (p.asleep) return Result::Asleep;
  if (p.food > 9200) return Result::NotHungry;
  p.food = clampNeed(p.food + 3500);
  p.poopClock = static_cast<uint16_t>(p.poopClock + 45);  // food goes somewhere
  return Result::Done;
}

inline Result play(Pet& p) {
  if (isEgg(p)) return Result::IsEgg;
  if (p.asleep) return Result::Asleep;
  if (p.energy < 1500) return Result::TooTired;
  p.fun = clampNeed(p.fun + 3000);
  p.energy = clampNeed(p.energy - 1200);
  p.food = clampNeed(p.food - 400);
  return Result::Done;
}

inline Result clean(Pet& p) {
  if (isEgg(p)) return Result::IsEgg;
  if (p.poops == 0 && p.clean > 9000) return Result::AlreadyClean;
  p.poops = 0;
  p.clean = kFull;
  return Result::Done;
}

inline Result toggleSleep(Pet& p) {
  if (isEgg(p)) return Result::IsEgg;
  p.asleep = !p.asleep;
  return Result::Done;
}

// A pat on the head: a little fun, or one crack in the egg.
inline Result pat(Pet& p, uint32_t now) {
  if (isEgg(p)) {
    if (++p.taps >= kHatchTaps) {
      p.born = now >= kClockValid ? now : kClockValid;
      p.last = p.born;
      p.food = 7000; p.fun = 9000; p.energy = 9000; p.clean = kFull;
      return Result::Hatched;
    }
    return Result::Cracked;
  }
  if (p.asleep) return Result::Asleep;
  p.fun = clampNeed(p.fun + 600);
  return Result::Done;
}

// ---------- adopting ----------

inline constexpr const char* kDinoNames[] = {"Rex",   "Spike", "Pebbles", "Chomp", "Ziggy", "Bramble",
                                             "Sunny", "Echo",  "Moss",    "Boulder", "Fern", "Tiny"};
inline constexpr const char* kDogNames[] = {"Max",    "Bella", "Biscuit", "Scout", "Luna", "Ranger",
                                            "Maple",  "Ollie", "Juniper", "Pip",   "Koda", "Willow"};
constexpr int kNameChoices = 12;

inline const char* nameChoice(Profile prof, int i) {
  i %= kNameChoices;
  if (i < 0) i += kNameChoices;
  return prof == Dinos ? kDinoNames[i] : kDogNames[i];
}

inline bool nameTaken(const World& w, Profile prof, const char* name) {
  for (const Pet& p : w.pets[prof])
    if (p.used && strcmp(p.name, name) == 0) return true;
  return false;
}

// The next name in the list (from `start`) that no pet in this profile has.
inline int freeName(const World& w, Profile prof, int start) {
  for (int k = 0; k < kNameChoices; k++)
    if (!nameTaken(w, prof, nameChoice(prof, start + k))) return (start + k) % kNameChoices;
  return start % kNameChoices;
}

inline int count(const World& w, Profile prof) {
  int n = 0;
  for (const Pet& p : w.pets[prof]) n += p.used;
  return n;
}

// Dinos arrive as an egg to tap open; dogs arrive as a puppy. Returns the slot, or -1 when full.
inline int adopt(World& w, Profile prof, uint8_t species, const char* name, uint32_t now) {
  for (int i = 0; i < kMaxPets; i++) {
    Pet& p = w.pets[prof][i];
    if (p.used) continue;
    p = Pet{};
    p.used = true;
    p.species = static_cast<uint8_t>(species % kSpecies);
    snprintf(p.name, sizeof(p.name), "%s", name);
    if (prof == Dogs) p.born = now >= kClockValid ? now : kClockValid;
    p.last = now;
    return i;
  }
  return -1;
}

inline void release(World& w, Profile prof, int i) {
  if (i < 0 || i >= kMaxPets) return;
  // Close the gap so the rooms stay in the order they were made.
  for (int k = i; k < kMaxPets - 1; k++) w.pets[prof][k] = w.pets[prof][k + 1];
  w.pets[prof][kMaxPets - 1] = Pet{};
}

// ---------- the play room: everyone at once ----------

enum class Group : uint8_t { Ball, Treats, Nap, Wake };

// Returns how many pets joined in (sleeping pets sit out the ball).
inline int groupAction(Pet* const* list, int n, Group g) {
  int joined = 0;
  for (int k = 0; k < n; k++) {
    Pet& p = *list[k];
    if (isEgg(p)) continue;
    switch (g) {
      case Group::Ball:
        if (p.asleep || p.energy < 1000) continue;
        p.fun = clampNeed(p.fun + 2500 + 300 * (n - 1));  // more friends, more fun
        p.energy = clampNeed(p.energy - 900);
        p.food = clampNeed(p.food - 300);
        break;
      case Group::Treats:
        if (p.asleep) continue;
        p.food = clampNeed(p.food + 1800);
        p.fun = clampNeed(p.fun + 300);
        break;
      case Group::Nap:
        if (p.asleep) continue;
        p.asleep = true;
        break;
      case Group::Wake:
        if (!p.asleep) continue;
        p.asleep = false;
        break;
    }
    joined++;
  }
  return joined;
}

// ---------- saving ----------
// One line per pet: profile slot used species born last food fun energy clean
// poops asleep taps poopClock name. Names never contain spaces.

inline int save(const World& w, char* out, int size) {
  int used = snprintf(out, size, "pets1\n");
  for (int pr = 0; pr < kProfiles; pr++)
    for (int i = 0; i < kMaxPets; i++) {
      const Pet& p = w.pets[pr][i];
      if (!p.used || used <= 0 || used >= size) continue;
      used += snprintf(out + used, size - used, "%d %d %u %lu %lu %d %d %d %d %u %d %u %u %s\n", pr, i, p.species,
                       static_cast<unsigned long>(p.born), static_cast<unsigned long>(p.last), p.food, p.fun,
                       p.energy, p.clean, p.poops, p.asleep ? 1 : 0, p.taps, p.poopClock, p.name);
    }
  return (used > 0 && used < size) ? used : -1;
}

inline bool load(World& w, const char* text) {
  if (strncmp(text, "pets1\n", 6) != 0) return false;
  World fresh;
  const char* line = text + 6;
  while (*line) {
    int pr, i, food, fun, energy, cleanV, asleep;
    unsigned species, poops, taps, poopClock;
    unsigned long born, last;
    char name[kNameLen] = {};
    const int got = sscanf(line, "%d %d %u %lu %lu %d %d %d %d %u %d %u %u %11s", &pr, &i, &species, &born, &last, &food,
                           &fun, &energy, &cleanV, &poops, &asleep, &taps, &poopClock, name);
    if (got == 14 && pr >= 0 && pr < kProfiles && i >= 0 && i < kMaxPets) {
      Pet& p = fresh.pets[pr][i];
      p.used = true;
      p.species = static_cast<uint8_t>(species % kSpecies);
      p.born = static_cast<uint32_t>(born);
      p.last = static_cast<uint32_t>(last);
      p.food = static_cast<int16_t>(clampNeed(food));
      p.fun = static_cast<int16_t>(clampNeed(fun));
      p.energy = static_cast<int16_t>(clampNeed(energy));
      p.clean = static_cast<int16_t>(clampNeed(cleanV));
      p.poops = static_cast<uint8_t>(poops > 3 ? 3 : poops);
      p.asleep = asleep != 0;
      p.taps = static_cast<uint8_t>(taps);
      p.poopClock = static_cast<uint16_t>(poopClock);
      snprintf(p.name, sizeof(p.name), "%s", name);
    }
    const char* nl = strchr(line, '\n');
    if (!nl) break;
    line = nl + 1;
  }
  // Pack each profile so the rooms have no holes.
  for (int pr = 0; pr < kProfiles; pr++) {
    int k = 0;
    for (int i = 0; i < kMaxPets; i++)
      if (fresh.pets[pr][i].used) w.pets[pr][k++] = fresh.pets[pr][i];
    for (; k < kMaxPets; k++) w.pets[pr][k] = Pet{};
  }
  return true;
}

}  // namespace pets
