#pragma once

#include <PersistableStore.h>

#include <cstdint>
#include <string>

// TrailPoint state: Backcountry mode (and the settings it replaced), the
// conditions cached by the last Mac mini sync, and the home location used for
// the on-device sun math. Lives at /.crosspoint/trail.json.
class TrailStore : public PersistableStore<TrailStore> {
 public:
  static constexpr int MAX_PLACES = 6;
  static constexpr int MAX_DAYS = 3;
  static constexpr int MAX_AVY = 6;
  static constexpr int MAX_READING = 3;

  struct Day {
    char day[4] = "";       // "Sat"
    char sky[25] = "";      // "Partly cloudy"
    int8_t hi = 0;          // °F
    int8_t lo = 0;          // °F
    int8_t precip = -1;     // %, -1 = unknown
    uint8_t wind = 0;       // mph
  };
  struct Place {
    char name[41] = "";
    char call[25] = "";  // the bridge's dry/wet call ("Dry", "Wet sandstone - wait"); "" = none
    float lat = 0;
    float lon = 0;
    uint8_t dayCount = 0;
    Day days[MAX_DAYS];
  };
  struct Avy {
    char zone[41] = "";
    uint8_t level = 0;      // 0 = no rating, 1..5
  };
  // A book in progress, as crosspoint-sync last saw it (most recent first).
  struct Reading {
    char title[41] = "";
    uint8_t pct = 0;        // 0..100
  };

  // Backcountry mode
  bool backcountry = false;
  uint8_t savedSleepMinutes = 10;
  uint8_t savedBrightness = 60;
  uint8_t savedWarmth = 50;

  // Home location (Aurora, CO until a sync says otherwise)
  char homeName[41] = "Aurora";
  float homeLat = 39.7294f;
  float homeLon = -104.8319f;

  // Last sync
  uint32_t lastSync = 0;  // UTC epoch seconds, 0 = never
  uint8_t placeCount = 0;
  Place places[MAX_PLACES];
  uint8_t avyCount = 0;
  Avy avy[MAX_AVY];
  uint8_t readingCount = 0;
  Reading reading[MAX_READING];

  static const char* getFilePath() { return "/.crosspoint/trail.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  // Loads trail.json the first time it's called.
  void ensureLoaded();

  // Read a sync payload (the bridge's /api/x4/sync JSON) into the cache.
  bool applySync(JsonVariantConst doc);

  // Turn Backcountry mode on/off: saves or restores sleep timeout and light,
  // and persists both SETTINGS and trail.json.
  void setBackcountry(bool on);

 private:
  TrailStore() = default;
  friend class PersistableStore<TrailStore>;
  bool loaded = false;
  void readPlaces(JsonArrayConst arr);
  void readAvy(JsonArrayConst arr);
  void readReading(JsonArrayConst arr);
};

#define TRAIL_STORE TrailStore::getInstance()
