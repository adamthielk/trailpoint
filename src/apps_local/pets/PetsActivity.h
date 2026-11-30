#pragma once

// Pets: a Tamagotchi with two profiles -- dinos and dogs -- of up to six pets
// each. Every pet has its own room; each profile has a play room where all its
// pets play together, and the Park brings both profiles together.
//
// The rules are in PetsCore.h; this file is screens and taps.

#include <memory>

#include "../../activities/Activity.h"
#include "PetsCore.h"

class PetsActivity final : public Activity {
 public:
  PetsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput) : Activity("Pets", renderer, mappedInput) {}
  ~PetsActivity() override = default;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Screen : uint8_t { Home, Profile, Room, Adopt, Play, Release };
  enum Action : uint8_t {
    ActNone,
    ActOpenProfile,  // value: profile
    ActOpenPark,
    ActOpenRoom,     // value: pet slot
    ActOpenPlay,
    ActOpenAdopt,
    ActFeed,
    ActPlay,
    ActClean,
    ActSleep,
    ActPat,
    ActAskRelease,
    ActRelease,
    ActKeep,
    ActSpecies,      // value: species
    ActNextName,
    ActDoAdopt,
    ActBall,
    ActTreats,
    ActNap,
  };
  struct Hit {
    int16_t x, y, w, h;
    uint8_t action;
    int8_t value;
  };
  static constexpr int kMaxHits = 20;
  static constexpr int kMaxGroup = pets::kProfiles * pets::kMaxPets;

  // Props shown for one frame after an action.
  enum class Prop : uint8_t { None, Food, Ball, Heart, Sparkle };

  void load();
  void save();
  void tickAll();
  void goTo(Screen s);
  void act(uint8_t action, int8_t value);
  void say(const char* fmt, const char* name = nullptr, int number = 0);
  int groupList(pets::Pet** out) const;
  void shufflePlaces();

  void addHit(int x, int y, int w, int h, uint8_t action, int8_t value = 0);
  void drawButton(int x, int y, int w, int h, const char* label, uint8_t action, int8_t value = 0, bool filled = false);
  void drawSprite(const char* const* rows, int rowsN, int x, int y, int scale, bool flip, bool asleep) const;
  void drawPet(const pets::Pet& p, pets::Profile prof, int cx, int floorY, int scale, bool flip) const;
  void drawBar(int x, int y, int w, const char* label, int value) const;
  void drawHome(int top, int bottom);
  void drawProfile(int top, int bottom);
  void drawRoom(int top, int bottom);
  void drawAdopt(int top, int bottom);
  void drawPlay(int top, int bottom);
  void drawRelease(int top, int bottom);

  pets::World world;
  Screen screen = Screen::Home;
  pets::Profile profile = pets::Dinos;
  int slot = 0;          // the pet whose room is open
  bool park = false;     // the play room is the Park (both profiles)
  uint8_t species = 0;   // chosen on the adopt screen
  int nameIndex = 0;     // into the name list
  Prop prop = Prop::None;
  bool flip = false;     // the room pet looks the other way now and then
  uint8_t places[kMaxGroup] = {};  // play room positions, shuffled per action
  uint32_t rng = 1;
  char message[96] = {};
  unsigned long lastIdle = 0;

  Hit hits[kMaxHits] = {};
  int hitCount = 0;
};
