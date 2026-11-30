#include "PetsActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <ctime>

#include "../../components/UITheme.h"
#include "../Shelf.h"
#include "PetsSprites.h"
#include "fontIds.h"

using namespace pets;

namespace {

#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
constexpr char kSavePath[] = "/.crosspoint/pets.sav";
#endif
constexpr int kSaveBytes = 2048;
constexpr unsigned long kIdleMs = 60UL * 1000UL;  // a room re-draws once a minute: needs move, the pet turns

uint32_t nowSecs() { return static_cast<uint32_t>(time(nullptr)); }

const char* const* spriteFor(Profile prof, uint8_t species) {
  static constexpr const char* const* kDino[kSpecies] = {kSprite_trex, kSprite_trike, kSprite_stego, kSprite_brachio};
  static constexpr const char* const* kDog[kSpecies] = {kSprite_lab, kSprite_corgi, kSprite_doxie, kSprite_husky};
  return prof == Dinos ? kDino[species % kSpecies] : kDog[species % kSpecies];
}

const char* speciesName(Profile prof, uint8_t species) {
  static constexpr StrId kDino[kSpecies] = {StrId::STR_PETS_SPECIES_TREX, StrId::STR_PETS_SPECIES_TRIKE, StrId::STR_PETS_SPECIES_STEGO,
                                            StrId::STR_PETS_SPECIES_BRACHIO};
  static constexpr StrId kDog[kSpecies] = {StrId::STR_PETS_SPECIES_LAB, StrId::STR_PETS_SPECIES_CORGI, StrId::STR_PETS_SPECIES_DOXIE,
                                           StrId::STR_PETS_SPECIES_HUSKY};
  return I18N.get(prof == Dinos ? kDino[species % kSpecies] : kDog[species % kSpecies]);
}

const char* moodName(Mood m) {
  static constexpr StrId kNames[] = {StrId::STR_PETS_MOOD_HAPPY, StrId::STR_PETS_MOOD_OKAY,  StrId::STR_PETS_MOOD_HUNGRY,
                                     StrId::STR_PETS_MOOD_BORED, StrId::STR_PETS_MOOD_TIRED, StrId::STR_PETS_MOOD_MESSY,
                                     StrId::STR_PETS_MOOD_ASLEEP, StrId::STR_PETS_MOOD_HATCHING};
  return I18N.get(kNames[m]);
}

const char* stageName(Stage s) {
  static constexpr StrId kNames[] = {StrId::STR_PETS_STAGE_EGG, StrId::STR_PETS_STAGE_BABY, StrId::STR_PETS_STAGE_KID, StrId::STR_PETS_STAGE_ADULT};
  return I18N.get(kNames[s]);
}

// How big a pet is drawn, from its stage: babies are small and grow into the room.
int scaleFor(Stage s, int adult) {
  switch (s) {
    case Egg:
      return adult * 7 / 8;
    case Baby:
      return adult * 5 / 8;
    case Kid:
      return adult * 6 / 8;
    case Adult:
      return adult;
  }
  return adult;
}

}  // namespace

std::unique_ptr<Activity> PetsActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<PetsActivity>(renderer, mappedInput);
}

void PetsActivity::onEnter() {
  Activity::onEnter();
  rng = static_cast<uint32_t>(millis()) * 2654435761u + nowSecs();
  load();
  tickAll();
  shufflePlaces();
  screen = Screen::Home;
  lastIdle = millis();
  requestUpdate();
}

void PetsActivity::onExit() {
  tickAll();
  save();
  Activity::onExit();
}

// ---------- saving ----------

void PetsActivity::load() {
  world = World{};
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.exists(kSavePath)) return;
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer) {
    LOG_ERR("PETS", "OOM: %d bytes", kSaveBytes);
    return;
  }
  const size_t n = Storage.readFileToBuffer(kSavePath, buffer.get(), kSaveBytes - 1);
  buffer[n < kSaveBytes ? n : kSaveBytes - 1] = '\0';
  if (n == 0 || !pets::load(world, buffer.get())) LOG_ERR("PETS", "Could not read %s", kSavePath);
#endif
}

void PetsActivity::save() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer) {
    LOG_ERR("PETS", "OOM: %d bytes", kSaveBytes);
    return;
  }
  if (pets::save(world, buffer.get(), kSaveBytes) < 0) {
    LOG_ERR("PETS", "Save did not fit %d bytes", kSaveBytes);
    return;
  }
  Storage.writeFile(kSavePath, String(buffer.get()));
#endif
}

void PetsActivity::tickAll() {
  const uint32_t now = nowSecs();
  for (auto& prof : world.pets)
    for (Pet& p : prof) tick(p, now);
}

// ---------- navigation and actions ----------

void PetsActivity::goTo(Screen s) {
  screen = s;
  prop = Prop::None;
  message[0] = '\0';
  requestUpdate();
}

void PetsActivity::say(const char* fmt, const char* name, int number) {
  if (name)
    snprintf(message, sizeof(message), fmt, name);
  else
    snprintf(message, sizeof(message), fmt, number);
}

int PetsActivity::groupList(Pet** out) const {
  int n = 0;
  for (int pr = 0; pr < kProfiles; pr++) {
    if (!park && pr != profile) continue;
    for (int i = 0; i < kMaxPets; i++)
      if (world.pets[pr][i].used) out[n++] = const_cast<Pet*>(&world.pets[pr][i]);
  }
  return n;
}

void PetsActivity::shufflePlaces() {
  for (int i = 0; i < kMaxGroup; i++) places[i] = static_cast<uint8_t>(i);
  for (int i = kMaxGroup - 1; i > 0; i--) {
    rng = rng * 1664525u + 1013904223u;
    const int j = static_cast<int>((rng >> 16) % static_cast<uint32_t>(i + 1));
    const uint8_t t = places[i];
    places[i] = places[j];
    places[j] = t;
  }
}

void PetsActivity::act(const uint8_t action, const int8_t value) {
  const uint32_t now = nowSecs();
  Pet& pet = world.pets[profile][slot];
  prop = Prop::None;
  message[0] = '\0';
  bool changed = true;

  switch (action) {
    case ActOpenProfile:
      profile = value == Dogs ? Dogs : Dinos;
      goTo(Screen::Profile);
      return;
    case ActOpenPark:
      park = true;
      shufflePlaces();
      goTo(Screen::Play);
      return;
    case ActOpenRoom:
      slot = value;
      flip = false;
      goTo(Screen::Room);
      if (isEgg(world.pets[profile][slot])) say(tr(STR_PETS_SAY_EGG));
      return;
    case ActOpenPlay:
      park = false;
      shufflePlaces();
      goTo(Screen::Play);
      return;
    case ActOpenAdopt:
      species = 0;
      nameIndex = freeName(world, profile, static_cast<int>(rng % kNameChoices));
      goTo(Screen::Adopt);
      return;

    case ActFeed:
      switch (feed(pet)) {
        case Result::Done: say(tr(STR_PETS_SAY_FED), pet.name); prop = Prop::Food; break;
        case Result::NotHungry: say(tr(STR_PETS_SAY_FULL), pet.name); changed = false; break;
        case Result::Asleep: say(tr(STR_PETS_SAY_ASLEEP), pet.name); changed = false; break;
        default: say(tr(STR_PETS_SAY_EGG)); changed = false; break;
      }
      break;
    case ActPlay:
      switch (play(pet)) {
        case Result::Done: say(tr(STR_PETS_SAY_PLAYED), pet.name); prop = Prop::Ball; flip = !flip; break;
        case Result::TooTired: say(tr(STR_PETS_SAY_TIRED), pet.name); changed = false; break;
        case Result::Asleep: say(tr(STR_PETS_SAY_ASLEEP), pet.name); changed = false; break;
        default: say(tr(STR_PETS_SAY_EGG)); changed = false; break;
      }
      break;
    case ActClean:
      switch (clean(pet)) {
        case Result::Done: say(tr(STR_PETS_SAY_CLEANED)); prop = Prop::Sparkle; break;
        case Result::AlreadyClean: say(tr(STR_PETS_SAY_ALREADY_CLEAN)); changed = false; break;
        default: say(tr(STR_PETS_SAY_EGG)); changed = false; break;
      }
      break;
    case ActSleep:
      if (toggleSleep(pet) == Result::Done)
        say((pet.asleep ? tr(STR_PETS_SAY_SLEEP) : tr(STR_PETS_SAY_WAKE)), pet.name);
      else {
        say(tr(STR_PETS_SAY_EGG));
        changed = false;
      }
      break;
    case ActPat:
      switch (pat(pet, now)) {
        case Result::Done: say(tr(STR_PETS_SAY_PAT), pet.name); prop = Prop::Heart; break;
        case Result::Cracked: say(tr(STR_PETS_SAY_CRACK)); break;
        case Result::Hatched: say(tr(STR_PETS_SAY_HATCHED), pet.name); prop = Prop::Heart; break;
        case Result::Asleep: say(tr(STR_PETS_SAY_ASLEEP), pet.name); changed = false; break;
        default: changed = false; break;
      }
      break;

    case ActAskRelease:
      goTo(Screen::Release);
      return;
    case ActKeep:
      goTo(Screen::Room);
      return;
    case ActRelease:
      release(world, profile, slot);
      save();
      goTo(Screen::Profile);
      return;

    case ActSpecies:
      species = static_cast<uint8_t>(value);
      changed = false;
      break;
    case ActNextName:
      nameIndex = freeName(world, profile, nameIndex + 1);
      changed = false;
      break;
    case ActDoAdopt: {
      const int made = adopt(world, profile, species, nameChoice(profile, nameIndex), now);
      if (made < 0) {
        goTo(Screen::Profile);
        return;
      }
      save();
      slot = made;
      flip = false;
      goTo(Screen::Room);
      if (isEgg(world.pets[profile][slot])) say(tr(STR_PETS_SAY_EGG));
      return;
    }

    case ActBall:
    case ActTreats:
    case ActNap: {
      Pet* list[kMaxGroup];
      const int n = groupList(list);
      bool anyAsleep = false;
      for (int k = 0; k < n; k++) anyAsleep |= list[k]->asleep;
      const Group g = action == ActBall ? Group::Ball : action == ActTreats ? Group::Treats
                      : anyAsleep       ? Group::Wake
                                        : Group::Nap;
      const int joined = groupAction(list, n, g);
      shufflePlaces();
      if (joined == 0) {
        say(tr(STR_PETS_SAY_NOBODY));
        changed = false;
      } else if (g == Group::Ball) {
        say(tr(STR_PETS_SAY_BALL), nullptr, joined);
        prop = Prop::Ball;
      } else if (g == Group::Treats) {
        say(tr(STR_PETS_SAY_TREATS), nullptr, joined);
        prop = Prop::Food;
      } else {
        say((g == Group::Nap ? tr(STR_PETS_SAY_NAP) : tr(STR_PETS_SAY_WOKE)));
      }
      break;
    }
    default:
      return;
  }
  if (changed) save();
  requestUpdate();
}

void PetsActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    switch (screen) {
      case Screen::Home:
        shelf::leave(renderer, mappedInput);
        return;
      case Screen::Profile:
        goTo(Screen::Home);
        return;
      case Screen::Play:
        goTo(park ? Screen::Home : Screen::Profile);
        return;
      case Screen::Release:
        goTo(Screen::Room);
        return;
      default:
        goTo(Screen::Profile);
        return;
    }
  }

  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    for (int i = hitCount - 1; i >= 0; i--) {
      const Hit& h = hits[i];
      if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) {
        act(h.action, h.value);
        lastIdle = millis();
        return;
      }
    }
  }

  // Rooms come alive slowly: once a minute the needs catch up and the pet turns around.
  if ((screen == Screen::Room || screen == Screen::Play || screen == Screen::Profile) && millis() - lastIdle > kIdleMs) {
    lastIdle = millis();
    tickAll();
    flip = !flip;
    if (screen == Screen::Play) shufflePlaces();
    prop = Prop::None;
    message[0] = '\0';
    requestUpdate();
  }
}

// ---------- drawing helpers ----------

void PetsActivity::addHit(int x, int y, int w, int h, uint8_t action, int8_t value) {
  if (hitCount >= kMaxHits) return;
  hits[hitCount++] = Hit{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w),
                         static_cast<int16_t>(h), action, value};
}

void PetsActivity::drawButton(int x, int y, int w, int h, const char* label, uint8_t action, int8_t value,
                              bool filled) {
  if (filled)
    renderer.fillRoundedRect(x, y, w, h, 10, Color::Black);
  else
    renderer.drawRoundedRect(x, y, w, h, 2, 10, true);
  const int tw = renderer.getTextWidth(UI_12_FONT_ID, label, EpdFontFamily::BOLD);
  const int th = renderer.getLineHeight(UI_12_FONT_ID);
  renderer.drawText(UI_12_FONT_ID, x + (w - tw) / 2, y + (h - th) / 2, label, !filled, EpdFontFamily::BOLD);
  addHit(x, y, w, h, action, value);
}

// '#' black, 'o' gray, 'w' white, 'e' eye, '.' nothing. A sleeping pet's eyes
// close to a line: the top row of each eye goes white.
void PetsActivity::drawSprite(const char* const* rows, int rowsN, int x, int y, int scale, bool flipX,
                              bool asleep) const {
  const int w = static_cast<int>(strlen(rows[0]));
  for (int r = 0; r < rowsN; r++) {
    for (int c = 0; c < w; c++) {
      const char ch = rows[r][flipX ? w - 1 - c : c];
      const int px = x + c * scale, py = y + r * scale;
      switch (ch) {
        case '#':
          renderer.fillRect(px, py, scale, scale, true);
          break;
        case 'w':
          renderer.fillRect(px, py, scale, scale, false);
          break;
        case 'o':
          renderer.fillRect(px, py, scale, scale, false);
          renderer.fillRectDither(px, py, scale, scale, Color::DarkGray);
          break;
        case 'e': {
          const bool topRow = r + 1 < rowsN && rows[r + 1][flipX ? w - 1 - c : c] == 'e';
          renderer.fillRect(px, py, scale, scale, !(asleep && topRow));
          break;
        }
        default:
          break;
      }
    }
  }
}

void PetsActivity::drawPet(const Pet& p, Profile prof, int cx, int floorY, int scale, bool flipX) const {
  const char* const* rows = isEgg(p) ? kSprite_egg : spriteFor(prof, p.species);
  const int w = kSpriteW * scale, h = kSpriteH * scale;
  drawSprite(rows, kSpriteH, cx - w / 2, floorY - h, scale, flipX && !isEgg(p), p.asleep);
  if (isEgg(p) && p.taps > 0) {
    // cracks, one more per tap
    const int ex = cx - w / 2, ey = floorY - h;
    for (int t = 0; t < p.taps && t < kHatchTaps; t++) {
      const int yy = ey + h * (6 + 3 * t) / 20;
      const int x0 = ex + w * (7 + 2 * t) / 24;
      renderer.drawLine(x0, yy, x0 + scale * 2, yy + scale * 2, 3, true);
      renderer.drawLine(x0 + scale * 2, yy + scale * 2, x0 + scale * 4, yy, 3, true);
      renderer.drawLine(x0 + scale * 4, yy, x0 + scale * 6, yy + scale * 2, 3, true);
    }
  }
  if (p.asleep) {
    const int zx = cx + w / 3, zy = floorY - h - 6;
    renderer.drawText(UI_12_FONT_ID, zx, zy, "z", true, EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, zx + 14, zy - 16, "Z", true, EpdFontFamily::BOLD);
  }
}

void PetsActivity::drawBar(int x, int y, int w, const char* label, int value) const {
  renderer.drawText(SMALL_FONT_ID, x, y, label, true);
  const int by = y + renderer.getLineHeight(SMALL_FONT_ID) + 2;
  renderer.drawRoundedRect(x, by, w, 14, 2, 6, true);
  const int fill = (w - 6) * value / kFull;
  if (fill > 0) renderer.fillRect(x + 3, by + 3, fill, 8, true);
}

// ---------- screens ----------

void PetsActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int sw = renderer.getScreenWidth();
  const int sh = renderer.getScreenHeight();
  hitCount = 0;

  char title[40];
  switch (screen) {
    case Screen::Home: snprintf(title, sizeof(title), "%s", tr(STR_PETS_TITLE)); break;
    case Screen::Profile: snprintf(title, sizeof(title), "%s", (profile == Dinos ? tr(STR_PETS_DINOS) : tr(STR_PETS_DOGS))); break;
    case Screen::Room:
    case Screen::Release: snprintf(title, sizeof(title), "%s", world.pets[profile][slot].name); break;
    case Screen::Adopt: snprintf(title, sizeof(title), "%s", (profile == Dinos ? tr(STR_PETS_NEW_DINO) : tr(STR_PETS_NEW_DOG))); break;
    case Screen::Play: snprintf(title, sizeof(title), "%s", park ? tr(STR_PETS_PARK) : tr(STR_PETS_PLAYROOM)); break;
  }

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, sw, metrics.headerHeight}, title);
  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int bottom = sh - metrics.verticalSpacing - 8;

  switch (screen) {
    case Screen::Home: drawHome(top, bottom); break;
    case Screen::Profile: drawProfile(top, bottom); break;
    case Screen::Room: drawRoom(top, bottom); break;
    case Screen::Adopt: drawAdopt(top, bottom); break;
    case Screen::Play: drawPlay(top, bottom); break;
    case Screen::Release: drawRelease(top, bottom); break;
  }
  renderer.displayBuffer();
}

void PetsActivity::drawHome(int top, int bottom) {
  const int sw = renderer.getScreenWidth();
  const int pad = 16, gap = 16;
  const int cardH = (bottom - top - 2 * gap) / 3;
  for (int k = 0; k < 3; k++) {
    const int y = top + k * (cardH + gap);
    renderer.drawRoundedRect(pad, y, sw - 2 * pad, cardH, 2, 14, true);
    char sub[48];
    if (k < 2) {
      const Profile prof = static_cast<Profile>(k);
      const int n = count(world, prof);
      snprintf(sub, sizeof(sub), tr(STR_PETS_COUNT), n);
      renderer.drawText(UI_12_FONT_ID, pad + 18, y + 14, (k == 0 ? tr(STR_PETS_DINOS) : tr(STR_PETS_DOGS)), true,
                        EpdFontFamily::BOLD);
      renderer.drawText(UI_10_FONT_ID, pad + 18, y + 44, sub, true);
      // a parade of this profile's pets (or a sample one when empty)
      int shown = 0;
      for (int i = 0; i < kMaxPets && shown < 3; i++) {
        const Pet& p = world.pets[prof][i];
        if (!p.used) continue;
        drawPet(p, prof, pad + 80 + shown * 120, y + cardH - 12, 5, false);
        shown++;
      }
      if (shown == 0) {
        Pet sample;
        sample.used = true;
        sample.born = 1;
        sample.species = 0;
        drawPet(sample, prof, sw - pad - 90, y + cardH - 12, 5, true);
      }
      addHit(pad, y, sw - 2 * pad, cardH, ActOpenProfile, static_cast<int8_t>(k));
    } else {
      renderer.drawText(UI_12_FONT_ID, pad + 18, y + 14, tr(STR_PETS_PARK), true, EpdFontFamily::BOLD);
      renderer.drawText(UI_10_FONT_ID, pad + 18, y + 44, tr(STR_PETS_PARK_HINT), true);
      // grass along the bottom of the card
      for (int gx = pad + 12; gx < sw - pad - 12; gx += 14) renderer.drawLine(gx, y + cardH - 14, gx + 5, y + cardH - 26, 2, true);
      Pet d, g;
      d.used = g.used = true;
      d.born = g.born = 1;
      drawPet(d, Dinos, sw / 2 - 70, y + cardH - 16, 5, false);
      g.species = 1;
      drawPet(g, Dogs, sw / 2 + 80, y + cardH - 16, 5, true);
      addHit(pad, y, sw - 2 * pad, cardH, ActOpenPark);
    }
  }
}

void PetsActivity::drawProfile(int top, int bottom) {
  const int sw = renderer.getScreenWidth();
  const int pad = 14, gap = 12;
  const int tileW = (sw - 2 * pad - gap) / 2;
  const int rows = 4;
  const int tileH = (bottom - top - (rows - 1) * gap) / rows;

  int t = 0;
  auto tileAt = [&](int i, int& x, int& y) {
    x = pad + (i % 2) * (tileW + gap);
    y = top + (i / 2) * (tileH + gap);
  };

  int x, y;
  for (int i = 0; i < kMaxPets; i++) {
    const Pet& p = world.pets[profile][i];
    if (!p.used) continue;
    tileAt(t++, x, y);
    renderer.drawRoundedRect(x, y, tileW, tileH, 2, 12, true);
    drawPet(p, profile, x + tileW / 2, y + tileH - 56, 3, false);
    renderer.drawText(UI_12_FONT_ID, x + 12, y + tileH - 54, p.name, true, EpdFontFamily::BOLD);
    renderer.drawText(SMALL_FONT_ID, x + 12, y + tileH - 26, moodName(moodOf(p)), true);
    addHit(x, y, tileW, tileH, ActOpenRoom, static_cast<int8_t>(i));
  }

  if (count(world, profile) < kMaxPets) {
    tileAt(t++, x, y);
    renderer.drawRoundedRect(x, y, tileW, tileH, 2, 12, true);
    renderer.drawText(UI_12_FONT_ID, x + 14, y + 14, tr(STR_PETS_NEW), true, EpdFontFamily::BOLD);
    const int cx = x + tileW / 2, cy = y + tileH / 2 + 12;
    renderer.fillRect(cx - 18, cy - 3, 36, 6, true);
    renderer.fillRect(cx - 3, cy - 18, 6, 36, true);
    addHit(x, y, tileW, tileH, ActOpenAdopt);
  }
  // the play room: all of this profile's pets together
  tileAt(t++, x, y);
  renderer.fillRoundedRect(x, y, tileW, tileH, 12, Color::Black);
  renderer.drawText(UI_12_FONT_ID, x + 14, y + 14, tr(STR_PETS_PLAYROOM), false, EpdFontFamily::BOLD);
  renderer.drawText(SMALL_FONT_ID, x + 14, y + 42, tr(STR_PETS_PLAYROOM_HINT), false);
  drawSprite(kProp_ball, 7, x + tileW - 50, y + tileH - 40, 3, false, false);
  addHit(x, y, tileW, tileH, ActOpenPlay);

}

void PetsActivity::drawRoom(int top, int bottom) {
  const int sw = renderer.getScreenWidth();
  const Pet& p = world.pets[profile][slot];
  const uint32_t now = nowSecs();
  const int pad = 16;

  // needs
  const int barW = (sw - 2 * pad - 3 * 12) / 4;
  const char* labels[4] = {tr(STR_PETS_FOOD), tr(STR_PETS_FUN), tr(STR_PETS_ENERGY), tr(STR_PETS_CLEANLINESS)};
  const int values[4] = {p.food, p.fun, p.energy, p.clean};
  if (!isEgg(p))
    for (int k = 0; k < 4; k++) drawBar(pad + k * (barW + 12), top, barW, labels[k], values[k]);

  // the room
  const int roomY = top + 52, roomH = bottom - roomY - 150;
  const int floorY = roomY + roomH * 3 / 4;
  renderer.drawRoundedRect(pad, roomY, sw - 2 * pad, roomH, 2, 14, true);
  renderer.drawLine(pad, floorY, sw - pad - 1, floorY, 2, true);
  // window
  const int wx = pad + 24, wy = roomY + 22, ww = 96, wh = 76;
  renderer.drawRect(wx, wy, ww, wh, 3, true);
  renderer.drawLine(wx + ww / 2, wy, wx + ww / 2, wy + wh, 2, true);
  renderer.drawLine(wx, wy + wh / 2, wx + ww, wy + wh / 2, 2, true);
  if (p.asleep) renderer.fillRectDither(wx + 3, wy + 3, ww - 6, wh - 6, Color::DarkGray);  // night outside
  // furniture: a fern for dinos, a bed and bowl for dogs
  const int fx = sw - pad - 90;
  if (profile == Dinos) {
    for (int k = -2; k <= 2; k++) renderer.drawLine(fx + 30, floorY, fx + 30 + k * 18, floorY - 70 + (k < 0 ? -k : k) * 10, 3, true);
    renderer.fillRect(fx + 14, floorY - 16, 32, 16, true);
  } else {
    renderer.drawRoundedRect(fx - 10, floorY - 26, 90, 26, 3, 12, true);
    renderer.fillRectDither(fx - 6, floorY - 22, 82, 18, Color::LightGray);
    renderer.drawRoundedRect(pad + 36, floorY - 18, 44, 18, 2, 6, true);
  }
  // poops, in the corner
  for (int k = 0; k < p.poops; k++) drawSprite(kProp_poop, kProp_poop_h, pad + 30 + k * 52, floorY + 12, 4, k % 2, false);

  // the pet
  const Stage st = stageOf(p, now);
  const int scale = scaleFor(st, 8);
  const int cx = sw / 2;
  drawPet(p, profile, cx, floorY + 6, scale, flip);
  addHit(cx - kSpriteW * scale / 2, floorY + 6 - kSpriteH * scale, kSpriteW * scale, kSpriteH * scale, ActPat);

  // what just happened
  const int petTop = floorY + 6 - kSpriteH * scale;
  switch (prop) {
    case Prop::Food:
      drawSprite(profile == Dogs ? kProp_bone : kProp_meat, profile == Dogs ? kProp_bone_h : kProp_meat_h,
                 cx + kSpriteW * scale / 2 - 10, floorY - 30, 4, false, false);
      break;
    case Prop::Ball:
      drawSprite(kProp_ball, kProp_ball_h, flip ? cx - kSpriteW * scale / 2 - 50 : cx + kSpriteW * scale / 2 + 10,
                 floorY - 40, 5, false, false);
      break;
    case Prop::Heart:
      drawSprite(kProp_heart, kProp_heart_h, cx - 18, petTop - 44, 5, false, false);
      break;
    case Prop::Sparkle:
      for (int k = 0; k < 5; k++) {
        const int sx = pad + 40 + k * (sw - 2 * pad - 80) / 4, sy = roomY + roomH - 40 - (k % 2) * 30;
        renderer.drawLine(sx - 8, sy, sx + 8, sy, 2, true);
        renderer.drawLine(sx, sy - 8, sx, sy + 8, 2, true);
      }
      break;
    case Prop::None:
      break;
  }

  // status line: what was said, or mood and age
  char line[96];
  if (message[0])
    snprintf(line, sizeof(line), "%s", message);
  else if (isEgg(p))
    snprintf(line, sizeof(line), "%s", tr(STR_PETS_SAY_EGG));
  else {
    char stage[24];
    snprintf(stage, sizeof(stage), "%s %s", stageName(st), speciesName(profile, p.species));
    char age[64];
    snprintf(age, sizeof(age), tr(STR_PETS_AGE), stage, ageDays(p, now));
    snprintf(line, sizeof(line), "%s · %s", moodName(moodOf(p)), age);
  }
  renderer.drawCenteredText(UI_10_FONT_ID, roomY + roomH + 10, line, true);

  // actions
  const int by = bottom - 104, bh = 56, bgap = 10;
  const int bw = (sw - 2 * pad - 3 * bgap) / 4;
  const bool egg = isEgg(p);
  if (!egg) {
    drawButton(pad, by, bw, bh, tr(STR_PETS_FEED), ActFeed);
    drawButton(pad + (bw + bgap), by, bw, bh, tr(STR_PETS_PLAY), ActPlay);
    drawButton(pad + 2 * (bw + bgap), by, bw, bh, tr(STR_PETS_CLEAN), ActClean, 0, p.poops > 0);
    drawButton(pad + 3 * (bw + bgap), by, bw, bh, (p.asleep ? tr(STR_PETS_WAKE) : tr(STR_PETS_SLEEP)), ActSleep);
  }
  const char* rel = tr(STR_PETS_RELEASE);
  const int rw = renderer.getTextWidth(SMALL_FONT_ID, rel) + 24;
  renderer.drawText(SMALL_FONT_ID, sw - pad - rw + 12, bottom - 34, rel, true);
  addHit(sw - pad - rw, bottom - 44, rw, 44, ActAskRelease);
}

void PetsActivity::drawAdopt(int top, int bottom) {
  const int sw = renderer.getScreenWidth();
  const int pad = 16, gap = 12;
  const int tileW = (sw - 2 * pad - gap) / 2, tileH = 200;
  for (int s = 0; s < kSpecies; s++) {
    const int x = pad + (s % 2) * (tileW + gap), y = top + (s / 2) * (tileH + gap);
    const bool on = s == species;
    renderer.drawRoundedRect(x, y, tileW, tileH, on ? 5 : 2, 12, true);
    Pet sample;
    sample.used = true;
    sample.born = 1;
    sample.species = static_cast<uint8_t>(s);
    drawPet(sample, profile, x + tileW / 2, y + tileH - 50, 6, false);
    const char* nm = speciesName(profile, static_cast<uint8_t>(s));
    const int tw = renderer.getTextWidth(UI_10_FONT_ID, nm, on ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
    renderer.drawText(UI_10_FONT_ID, x + (tileW - tw) / 2, y + tileH - 38, nm, true,
                      on ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
    addHit(x, y, tileW, tileH, ActSpecies, static_cast<int8_t>(s));
  }

  const int ny = top + 2 * (tileH + gap) + 16;
  char name[40];
  snprintf(name, sizeof(name), tr(STR_PETS_NAME), nameChoice(profile, nameIndex));
  renderer.drawText(UI_12_FONT_ID, pad + 4, ny + 14, name, true, EpdFontFamily::BOLD);
  const char* another = tr(STR_PETS_ANOTHER_NAME);
  const int aw = renderer.getTextWidth(UI_12_FONT_ID, another, EpdFontFamily::BOLD) + 36;
  drawButton(sw - pad - aw, ny, aw, 52, another, ActNextName);

  drawButton(pad, bottom - 76, sw - 2 * pad, 64, (profile == Dinos ? tr(STR_PETS_HATCH_EGG) : tr(STR_PETS_ADOPT)), ActDoAdopt,
             0, true);
}

void PetsActivity::drawPlay(int top, int bottom) {
  const int sw = renderer.getScreenWidth();
  const int pad = 16;
  Pet* list[kMaxGroup];
  const int n = groupList(list);

  const int roomY = top, roomH = bottom - top - 150;
  renderer.drawRoundedRect(pad, roomY, sw - 2 * pad, roomH, 2, 14, true);
  // a yard: sun, a fence along the back, grass tufts
  renderer.drawArc(28, sw - pad - 50, roomY + 50, 1, 1, 3, true);
  renderer.drawArc(28, sw - pad - 50, roomY + 50, -1, 1, 3, true);
  renderer.drawArc(28, sw - pad - 50, roomY + 50, 1, -1, 3, true);
  renderer.drawArc(28, sw - pad - 50, roomY + 50, -1, -1, 3, true);
  const int fenceY = roomY + 110;
  renderer.drawLine(pad, fenceY, sw - pad - 1, fenceY, 2, true);
  renderer.drawLine(pad, fenceY + 24, sw - pad - 1, fenceY + 24, 2, true);
  for (int fx = pad + 20; fx < sw - pad; fx += 40) renderer.drawLine(fx, fenceY - 14, fx, fenceY + 38, 3, true);

  if (n == 0) {
    renderer.drawCenteredText(UI_12_FONT_ID, roomY + roomH / 2, tr(STR_PETS_ROOM_EMPTY), true);
  }

  // More spots than pets, so shuffling moves them around; each pet fits its spot.
  const int cols = n <= 2 ? 2 : n <= 6 ? 3 : 4;
  const int rowsN = n <= 3 ? 2 : 3;
  const int cellW = (sw - 2 * pad) / cols;
  const int areaTop = fenceY + 50, areaBottom = roomY + roomH - 12;
  const int rowH = (areaBottom - areaTop) / rowsN;
  int scale = (cellW - 12) / kSpriteW;
  if ((rowH - 22) / kSpriteH < scale) scale = (rowH - 22) / kSpriteH;
  if (scale < 2) scale = 2;
  // the shuffled order, keeping only spots this layout has: every pet gets its own
  const int spots = cols * rowsN;
  uint8_t order[kMaxGroup];
  int m = 0;
  for (int i = 0; i < kMaxGroup; i++)
    if (places[i] < spots) order[m++] = places[i];
  const int ballSpot = (prop == Prop::Ball && n < m) ? order[n] : -1;
  for (int k = 0; k < n && k < m; k++) {
    const int spot = order[k];
    const int cx = pad + cellW / 2 + (spot % cols) * cellW;
    const int fy = areaTop + (spot / cols + 1) * rowH;
    const Pet& p = *list[k];
    const Profile prof = (list[k] >= &world.pets[Dogs][0]) ? Dogs : Dinos;
    const bool faceLeft = ballSpot >= 0 ? (ballSpot % cols) * cellW < (spot % cols) * cellW : (places[k] & 1);
    drawPet(p, prof, cx, fy - 18, scaleFor(stageOf(p, nowSecs()), scale), faceLeft);
    const int tw = renderer.getTextWidth(SMALL_FONT_ID, p.name);
    renderer.drawText(SMALL_FONT_ID, cx - tw / 2, fy - 16, p.name, true);
  }
  if (ballSpot >= 0) {
    const int cx = pad + cellW / 2 + (ballSpot % cols) * cellW;
    const int fy = areaTop + (ballSpot / cols + 1) * rowH;
    drawSprite(kProp_ball, kProp_ball_h, cx - 20, fy - 60, 5, false, false);
  }
  if (prop == Prop::Food) {
    for (int k = 0; k < 4; k++)
      drawSprite(kProp_bone, kProp_bone_h, pad + 40 + k * (sw - 2 * pad - 80) / 3 - 20, fenceY + 34, 3, false, false);
  }
  // friends next to each other who played get a heart between them
  if (prop == Prop::Ball && n >= 2)
    drawSprite(kProp_heart, kProp_heart_h, sw / 2 - 18, fenceY + 30, 4, false, false);

  char line[96];
  snprintf(line, sizeof(line), "%s", message[0] ? message : (park ? tr(STR_PETS_PARK_HINT) : tr(STR_PETS_PLAYROOM_HINT)));
  renderer.drawCenteredText(UI_10_FONT_ID, roomY + roomH + 10, line, true);

  bool anyAsleep = false;
  for (int k = 0; k < n; k++) anyAsleep |= list[k]->asleep;
  const int by = bottom - 104, bh = 56, bgap = 10;
  const int bw = (sw - 2 * pad - 2 * bgap) / 3;
  drawButton(pad, by, bw, bh, tr(STR_PETS_BALL), ActBall);
  drawButton(pad + bw + bgap, by, bw, bh, tr(STR_PETS_TREATS), ActTreats);
  drawButton(pad + 2 * (bw + bgap), by, bw, bh, (anyAsleep ? tr(STR_PETS_WAKE_ALL) : tr(STR_PETS_NAP)), ActNap);
}

void PetsActivity::drawRelease(int top, int bottom) {
  const int sw = renderer.getScreenWidth();
  const int pad = 24;
  const Pet& p = world.pets[profile][slot];
  drawPet(p, profile, sw / 2, top + 240, 7, false);
  char ask[160];
  snprintf(ask, sizeof(ask), tr(STR_PETS_RELEASE_ASK), p.name);
  UITheme::drawCenteredWrappedText(renderer, Rect{pad, top + 270, sw - 2 * pad, 120}, UI_12_FONT_ID, ask, 4);
  const int bw = (sw - 2 * pad - 16) / 2;
  drawButton(pad, bottom - 90, bw, 64, tr(STR_PETS_KEEP), ActKeep, 0, true);
  drawButton(pad + bw + 16, bottom - 90, bw, 64, tr(STR_PETS_RELEASE), ActRelease);
}
