// Host tests for TrailPoint's logic: compiles the real src/trail sources with
// stand-ins for storage, settings and the front light (see stubs/).
//
//   g++ -std=gnu++17 -Itest/trailpoint/stubs -I<ArduinoJson>/src -Isrc
//       test/trailpoint/trailpoint_test.cpp src/trail/SunCalc.cpp src/trail/TrailStore.cpp -o trailpoint_test
#include "apps_local/pets/PetsCore.h"
#include <ArduinoJson.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "CrossPointSettings.h"
#include "HalFrontlight.h"
#include "trail/Hangboard.h"
#include "trail/SunCalc.h"
#include "trail/TrailStore.h"

static int failures = 0;
static int checks = 0;
#define CHECK(cond)                                                \
  do {                                                             \
    checks++;                                                      \
    if (!(cond)) {                                                 \
      failures++;                                                  \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);  \
    }                                                              \
  } while (0)

static std::string hhmm(time_t t) {
  struct tm lt {};
  localtime_r(&t, &lt);
  char b[8];
  strftime(b, sizeof b, "%H:%M", &lt);
  return b;
}
static int minutesOf(time_t t) {
  struct tm lt {};
  localtime_r(&t, &lt);
  return lt.tm_hour * 60 + lt.tm_min;
}
// Within one minute of the published time.
static bool near(time_t t, int h, int m) { return std::abs(minutesOf(t) - (h * 60 + m)) <= 1; }

static time_t localNoon(int y, int mo, int d) {
  struct tm lt {};
  lt.tm_year = y - 1900;
  lt.tm_mon = mo - 1;
  lt.tm_mday = d;
  lt.tm_hour = 12;
  lt.tm_isdst = -1;
  return mktime(&lt);
}

static void testSun() {
  // Aurora, CO. Published times (timeanddate.com, Denver).
  const double lat = 39.7294, lon = -104.8319;
  auto s = suncalc::forDay(localNoon(2026, 11, 28), lat, lon);
  CHECK(s.valid);
  CHECK(near(s.sunrise, 6, 59));
  CHECK(near(s.sunset, 16, 37));
  CHECK(s.dawn < s.sunrise && s.sunrise < s.goldenAmEnd && s.goldenAmEnd < s.noon);
  CHECK(s.noon < s.goldenPmStart && s.goldenPmStart < s.sunset && s.sunset < s.dusk);

  s = suncalc::forDay(localNoon(2026, 6, 20), lat, lon);  // summer solstice, MDT
  CHECK(s.valid);
  CHECK(near(s.sunrise, 5, 32));
  CHECK(near(s.sunset, 20, 31));

  // Asking at 00:30 or 23:30 gives the same calendar day.
  const time_t day = localNoon(2026, 11, 28);
  auto early = suncalc::forDay(day - 11 * 3600 - 1800, lat, lon);
  auto late = suncalc::forDay(day + 11 * 3600 + 1800, lat, lon);
  CHECK(early.sunrise == late.sunrise);

  // Polar night (Svalbard in December): no sunrise, must say so, not garbage.
  CHECK(!suncalc::forDay(localNoon(2026, 12, 21), 78.2, 15.6).valid);

  // Moon: full moon 2026-11-24 ~14:53 UTC, new moon 2026-12-09 ~00:51 UTC.
  const double full = suncalc::moonPhase(1795531980);
  CHECK(full > 0.47 && full < 0.53);
  CHECK(std::strcmp(suncalc::moonPhaseName(full), "Full moon") == 0);
  CHECK(suncalc::moonIllumination(full) > 0.98);
  const double fresh = suncalc::moonPhase(1796777460);
  CHECK(fresh < 0.03 || fresh > 0.97);
  std::printf("  sun Nov 28: %s-%s, Jun 20: %s-%s\n", hhmm(suncalc::forDay(day, lat, lon).sunrise).c_str(),
              hhmm(suncalc::forDay(day, lat, lon).sunset).c_str(), hhmm(s.sunrise).c_str(), hhmm(s.sunset).c_str());
}

// Same shape the bridge sends (bridge/trailsync.mjs), with edge cases.
static const char* PAYLOAD = R"({
 "v":1,"at":1795916806,"home":{"n":"Aurora","lat":39.7294,"lon":-104.8319},
 "places":[
  {"n":"Castlewood Canyon","c":"Wet conglomerate - wait and then some more","lat":39.349,"lon":-104.764,"d":[
    {"day":"Sat","s":"Mainly clear","hi":52,"lo":24,"p":0,"w":9},
    {"day":"Sun","s":"Overcast","hi":44,"lo":22,"p":10,"w":14},
    {"day":"Mon","s":"Light snow","hi":31,"lo":15,"p":70,"w":18},
    {"day":"Tue","s":"Extra day","hi":1,"lo":1,"p":1,"w":1}]},
  {"n":"Eldorado Canyon State Park Area 12345 — Redgarden Wall and the Bastille area","lat":39.93,"lon":-105.28,"d":[
    {"day":"Saturday","s":"A sky description that is far too long for the slot","hi":300,"lo":-300,"p":250,"w":999}]},
  {"n":"Staunton Rocks","lat":39.517,"lon":-105.398,"d":[]},
  {"n":"P4","d":[]},{"n":"P5","d":[]},{"n":"P6","d":[]},{"n":"P7 dropped","d":[]}],
 "avy":[{"z":"Front Range","l":2},{"z":"Vail & Summit County","l":3},{"z":"Sawatch","l":0},{"z":"Bad","l":9}],
 "books":[{"name":"Tasks-Meds.epub","url":"/api/x4/book/Tasks-Meds.epub"}],
 "reading":[{"n":"Eldo Guide","pct":42.4},{"n":"Done","pct":99.6},{"n":"Over","pct":250},{"n":"4th dropped","pct":1}]
})";

static void testSync() {
  TrailStore& t = TRAIL_STORE;
  JsonDocument doc;
  CHECK(!deserializeJson(doc, PAYLOAD));
  CHECK(t.applySync(doc.as<JsonVariantConst>()));

  CHECK(t.lastSync == 1795916806u);
  CHECK(std::strcmp(t.homeName, "Aurora") == 0);
  CHECK(t.placeCount == TrailStore::MAX_PLACES);  // 7th place dropped
  CHECK(std::strcmp(t.places[0].name, "Castlewood Canyon") == 0);
  CHECK(std::strncmp(t.places[0].call, "Wet conglomerate", 16) == 0 && std::strlen(t.places[0].call) <= 24);
  CHECK(t.places[2].call[0] == '\0');  // no "c": no call
  CHECK(t.places[0].dayCount == TrailStore::MAX_DAYS);  // 4th day dropped
  CHECK(t.places[0].days[2].precip == 70);
  CHECK(std::strcmp(t.places[0].days[1].day, "Sun") == 0);

  const auto& e = t.places[1];
  CHECK(std::strlen(e.name) <= 40);
  {  // ends on a whole UTF-8 character: the "—" (3 bytes) straddles byte 40 here
    const auto* n = reinterpret_cast<const unsigned char*>(e.name);
    size_t len = std::strlen(e.name), i = len;
    while (i > 0 && (n[i - 1] & 0xC0) == 0x80) i--;
    const unsigned char lead = i > 0 ? n[i - 1] : 0;
    const size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    CHECK(len - (i - 1) == need);
  }
  CHECK(std::strlen(e.days[0].day) <= 3);
  CHECK(std::strlen(e.days[0].sky) <= 24);
  CHECK(e.days[0].hi == 127 && e.days[0].lo == -99);  // clamped, not wrapped
  CHECK(e.days[0].precip == 100 && e.days[0].wind == 255);
  CHECK(t.places[2].dayCount == 0);

  CHECK(t.avyCount == 4);
  CHECK(t.avy[1].level == 3 && t.avy[3].level == 5);  // 9 clamped to 5
  CHECK(t.readingCount == TrailStore::MAX_READING);  // 4th book dropped
  CHECK(std::strcmp(t.reading[0].title, "Eldo Guide") == 0 && t.reading[0].pct == 42);
  CHECK(t.reading[1].pct == 100 && t.reading[2].pct == 100);  // rounded; clamped

  // Saved trail.json reads back identically.
  const std::string saved = PersistableStoreBase::lastSaved;
  CHECK(t.loadFromFile());
  CHECK(t.placeCount == TrailStore::MAX_PLACES && t.places[0].days[2].hi == 31 && t.avy[0].level == 2);
  CHECK(t.readingCount == TrailStore::MAX_READING && t.reading[0].pct == 42);
  CHECK(t.saveToFile() && PersistableStoreBase::lastSaved == saved);

  // Unknown payload version is refused and leaves the cache alone.
  JsonDocument bad;
  deserializeJson(bad, R"({"v":2,"places":[]})");
  CHECK(!t.applySync(bad.as<JsonVariantConst>()));
  CHECK(t.placeCount == TrailStore::MAX_PLACES);
}

static void testBackcountry() {
  TrailStore& t = TRAIL_STORE;
  t.backcountry = false;
  SETTINGS.sleepTimeoutMinutes = 15;
  SETTINGS.frontlightBrightness = 80;
  SETTINGS.frontlightWarmth = 20;

  t.setBackcountry(true);
  CHECK(t.backcountry);
  CHECK(SETTINGS.sleepTimeoutMinutes == 3);
  CHECK(SETTINGS.frontlightBrightness == 30);
  CHECK(SETTINGS.frontlightWarmth == 100);
  CHECK(Frontlight.brightness == 30 && Frontlight.warmth == 100);

  // Turning it on again must not overwrite the saved settings.
  t.setBackcountry(true);
  t.setBackcountry(false);
  CHECK(!t.backcountry);
  CHECK(SETTINGS.sleepTimeoutMinutes == 15);
  CHECK(SETTINGS.frontlightBrightness == 80);
  CHECK(SETTINGS.frontlightWarmth == 20);
  CHECK(Frontlight.brightness == 80 && Frontlight.warmth == 20);

  // Already dim: stays dim, isn't raised to 30.
  SETTINGS.frontlightBrightness = 10;
  t.setBackcountry(true);
  CHECK(SETTINGS.frontlightBrightness == 10);
  // Survives a reboot (reload from trail.json) and still restores.
  CHECK(t.loadFromFile());
  CHECK(t.backcountry && t.savedBrightness == 10 && t.savedSleepMinutes == 15);
  t.setBackcountry(false);
  CHECK(SETTINGS.frontlightBrightness == 10 && SETTINGS.sleepTimeoutMinutes == 15);
}

// ---------- Pets ----------
static void testPets() {
  using namespace pets;
  World w;
  const uint32_t t = 1800000000u;
  CHECK(adopt(w, Dinos, 0, "Rex", t) == 0 && adopt(w, Dogs, 2, "Max", t) == 0);
  CHECK(isEgg(w.pets[Dinos][0]) && !isEgg(w.pets[Dogs][0]));
  CHECK(feed(w.pets[Dinos][0]) == Result::IsEgg);
  CHECK(pat(w.pets[Dinos][0], t) == Result::Cracked);
  pat(w.pets[Dinos][0], t);
  CHECK(pat(w.pets[Dinos][0], t) == Result::Hatched && !isEgg(w.pets[Dinos][0]));
  Pet& m = w.pets[Dogs][0];
  tick(m, t + 10 * 3600);
  CHECK(m.food < 3000 && m.poops == 2 && moodOf(m) == Hungry);
  feed(m);
  CHECK(clean(m) == Result::Done && m.poops == 0);
  toggleSleep(m);
  tick(m, t + 20 * 3600);
  CHECK(!m.asleep);  // woke when rested
  CHECK(stageOf(m, t + 2 * 86400) == Kid && stageOf(m, t + 4 * 86400) == Adult);
  Pet* both[2] = {&w.pets[Dinos][0], &m};
  CHECK(groupAction(both, 2, Group::Ball) == 2);
  char buf[2048];
  CHECK(save(w, buf, sizeof(buf)) > 0);
  World back;
  CHECK(load(back, buf) && std::strcmp(back.pets[Dogs][0].name, "Max") == 0 && back.pets[Dogs][0].food == m.food);
  release(back, Dogs, 0);
  CHECK(count(back, Dogs) == 0);
  CHECK(freeName(w, Dogs, 0) == 1);  // "Max" is taken
  tick(m, t + 400u * 86400u);
  CHECK(m.food == 0);  // a long absence catches up at most three days, and nobody dies
}

static void testHangboard() {
  using namespace hangboard;
  const Workout& r = kWorkouts[1];  // Repeaters 7/3 x6, 6 sets, 180 s between
  CHECK(stepAt(r, 0).phase == Phase::Ready && stepAt(r, 0).remaining == kLeadIn);
  Step s = stepAt(r, kLeadIn);
  CHECK(s.phase == Phase::Hang && s.set == 1 && s.rep == 1 && s.remaining == 7);
  s = stepAt(r, kLeadIn + 7);
  CHECK(s.phase == Phase::Rest && s.rep == 1 && s.remaining == 3);
  s = stepAt(r, kLeadIn + 10);
  CHECK(s.phase == Phase::Hang && s.rep == 2);
  const uint32_t set = 6 * 7 + 5 * 3;  // 57 s, no rest after the last hang
  s = stepAt(r, kLeadIn + set);
  CHECK(s.phase == Phase::SetRest && s.setsDone == 1 && s.remaining == 180);
  s = stepAt(r, kLeadIn + set + 180);
  CHECK(s.phase == Phase::Hang && s.set == 2 && s.rep == 1);
  CHECK(totalSeconds(r) == kLeadIn + 6 * set + 5 * 180);
  CHECK(stepAt(r, totalSeconds(r) - 1).phase == Phase::Hang);
  s = stepAt(r, totalSeconds(r));
  CHECK(s.phase == Phase::Done && s.setsDone == 6);

  const Workout& m = kWorkouts[2];  // max hangs: one 10 s rep, no rep rest
  s = stepAt(m, kLeadIn + 9);
  CHECK(s.phase == Phase::Hang && s.remaining == 1);
  CHECK(stepAt(m, kLeadIn + 10).phase == Phase::SetRest);
  CHECK(stepAt(m, totalSeconds(m) + 999).phase == Phase::Done);
}

int main() {
  setenv("TZ", "MST7MDT,M3.2.0,M11.1.0", 1);  // Denver, as the reader sets it
  tzset();
  std::printf("TrailPoint host tests\n");
  testSun();
  testSync();
  testBackcountry();
  testPets();
  testHangboard();
  std::printf("%d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
