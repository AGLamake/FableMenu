#include "ModelAnims.h"

#include "HeroShape.h"
#include "../core.h"
#include "../fable/FCore.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <iterator>
#include <map>
#include <vector>

namespace ModelAnims {
namespace {

// the sub definition of a creature that holds its animation set
constexpr uintptr_t getAnimDef = 0x42B0A2;
constexpr int setOffset = 0x34;
constexpr int thingDef = 0x70;
constexpr int modeManager = 0x134;
constexpr uintptr_t calcCrc = 0x4014A0;
constexpr uintptr_t preloadAnims = 0x663610;
constexpr uintptr_t headAnims = 0x752640;
constexpr uintptr_t assignPointer = 0x754F10;
constexpr uintptr_t animateThing = 0x70B460;
constexpr uintptr_t removeLayer = 0x70D8C0;
// CModeStandBase::OnActivate reads the walk and the run once
constexpr uintptr_t standActivate = 0x8621A0;
constexpr int activateSlot = 5;
// CEntitySoundDef::SoundIdentifier, the sounds inside an animation are looked up
// with it: the hero would cry out in his own voice on the model's animations
constexpr uintptr_t getSoundDef = 0x65F604;
constexpr uintptr_t assignString = 0x99EFB0;
constexpr int soundIdentifier = 0x48;

// CTCLook keeps the two head turns here
constexpr int headTurnH = 0xBC;
constexpr int headTurnV = 0xC4;

// CAnimationSet is a vector of these sorted by the name
struct Record {
  unsigned int name;
  int anim;
  int unk;
  unsigned int group; // the name again, noGroup without one
  int *properties; // counted at +4
};
static_assert(sizeof(Record) == 0x14, "record of CAnimationSet");

struct Range {
  Record *begin;
  Record *end;
  Record *capacity;
};

const char *const faceNames[] = {"DEFAULT_FACE", "ST_BLINK", "ST_HEAD_TURN_H", "ST_HEAD_TURN_V"};
// 0x14 the face, 0xd the blink, 0xb and 0xc the head turns
const int faceLayers[] = {0x14, 0xd, 0xb, 0xc};

// the ways to stand and move, and what to play when the model has none
struct Move {
  const char *name;
  const char *instead;
};
const Move moves[] = {{"ST_IDLE", nullptr},
                      {"ST_IDLE_SUBTLE", "ST_IDLE"},
                      {"ST_IDLE_BREATHE", "ST_IDLE"},
                      {"ST_IDLE_SHIFT_WEIGHT_INTO", "ST_IDLE"},
                      {"ST_IDLE_SHIFT_WEIGHT_LOOP", "ST_IDLE"},
                      {"ST_IDLE_SHIFT_WEIGHT_OUTOF", "ST_IDLE"},
                      {"ST_IDLE_EVIL", "ST_IDLE"},
                      {"ST_IDLE_GOOD", "ST_IDLE"},
                      {"ST_IDLE_WILL", "ST_IDLE"},
                      {"ST_IDLE_SKILL", "ST_IDLE"},
                      {"ST_IDLE_STRENGTH", "ST_IDLE"},
                      {"ST_IDLE_OLD", "ST_IDLE"},
                      {"ST_WALK", nullptr},
                      {"ST_SLOW_WALK", "ST_WALK"},
                      {"ST_RUN", "ST_WALK"},
                      {"ST_JOG", "ST_RUN"},
                      {"ST_SPRINT", "ST_RUN"}};

constexpr unsigned int noGroup = 0xFFFFFFFF;

std::atomic<bool> enabled{false};

unsigned char *heroDef = nullptr;
Range own{};
Range installed{};
// the game may keep pointers into a set, so the made ones stay
std::map<std::pair<unsigned int, bool>, Range> made;

unsigned char *heroSound = nullptr;
// the data of a CCharString, counted by the game
void *ownVoice = nullptr;

bool CodeMatches() {
  return Memory::MemEquals(getAnimDef, {0x55, 0x8b, 0xec, 0x51, 0x56, 0x57}) &&
         Memory::MemEquals(preloadAnims, {0x83, 0xec, 0x20, 0x56, 0x57}) &&
         Memory::MemEquals(headAnims, {0x83, 0xec, 0x10, 0x56, 0x8b, 0xf1}) &&
         Memory::MemEquals(assignPointer, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x8b, 0x18}) &&
         Memory::MemEquals(animateThing, {0x8b, 0x41, 0x0c, 0xc3}) &&
         Memory::MemEquals(removeLayer, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1}) &&
         Memory::MemEquals(standActivate, {0x83, 0xec, 0x14, 0x53, 0x55, 0x56}) &&
         Memory::MemEquals(getSoundDef, {0x55, 0x8b, 0xec, 0x51, 0x56, 0x57, 0x6a, 0xff}) &&
         Memory::MemEquals(assignString, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1});
}

unsigned int Crc(const char *name) {
  typedef unsigned int(__fastcall * Calc)(unsigned int, const void *, unsigned int);
  return reinterpret_cast<Calc>(calcCrc)(0, name, static_cast<unsigned int>(std::strlen(name)));
}

Range &SetOf(unsigned char *def) { return *reinterpret_cast<Range *>(def + setOffset); }

// the caller releases it
unsigned char *AnimDef(unsigned char *def) {
  unsigned char *sub = nullptr;
  if (def)
    CallMethodAndReturn<bool, getAnimDef, unsigned char *, unsigned char **>(def, &sub);
  return sub;
}

// the caller releases it
unsigned char *SoundDef(unsigned char *def) {
  unsigned char *sub = nullptr;
  if (def)
    CallMethodAndReturn<bool, getSoundDef, unsigned char *, unsigned char **>(def, &sub);
  return sub;
}

void SetVoice(void *voice) {
  if (heroSound && voice)
    CallMethod<assignString, void *, void *>(heroSound + soundIdentifier, &voice);
}

bool IsSorted(const Range &set) {
  return set.begin && std::is_sorted(set.begin, set.end, [](const Record &a, const Record &b) {
    return a.name < b.name;
  });
}

std::vector<Record> Named(const Range &set, unsigned int name) {
  std::vector<Record> found;
  for (const Record *it = set.begin; it != set.end; ++it)
    if (it->name == name)
      found.push_back(*it);
  return found;
}

void Replace(std::vector<Record> &set, unsigned int name, const std::vector<Record> &with) {
  set.erase(std::remove_if(set.begin(), set.end(),
                           [name](const Record &record) { return record.name == name; }),
            set.end());
  for (auto record : with) {
    record.name = name;
    set.push_back(record);
  }
}

std::vector<Record> MoveOf(const Range &model, const char *name) {
  auto found = Named(model, Crc(name));
  for (const auto &move : moves)
    if (found.empty() && move.instead && !std::strcmp(move.name, name))
      return MoveOf(model, move.instead);
  return found;
}

// The hero is left with as many records in each group as he had: the game asks for
// some by number and does not check the end.
void Take(std::vector<Record> &set, unsigned int name, std::vector<Record> with) {
  const unsigned int stand = Crc("STAND");
  if (with.empty())
    return;
  std::map<unsigned int, size_t> count;
  for (const auto &record : set)
    if (record.name == name)
      ++count[record.group];
  // the game falls back to one without a group
  count[noGroup] = (std::max)(count[noGroup], size_t(1));

  std::vector<Record> pick;
  for (unsigned int group : {noGroup, stand})
    if (pick.empty())
      std::copy_if(with.begin(), with.end(), std::back_inserter(pick),
                   [group](const Record &record) { return record.group == group; });
  if (pick.empty())
    pick.push_back(with.front());

  for (const auto &need : count) {
    size_t have = std::count_if(with.begin(), with.end(), [&need](const Record &record) {
      return record.group == need.first;
    });
    for (size_t i = 0; have < need.second; ++have, ++i) {
      auto record = pick[i % pick.size()];
      record.group = need.first;
      with.push_back(record);
    }
  }
  Replace(set, name, with);
}

Range Merge(const Range &hero, const Range &model, bool all) {
  std::vector<Record> set(hero.begin, hero.end);
  if (all) {
    std::map<unsigned int, bool> plain;
    for (const auto &record : set) {
      const auto it = plain.emplace(record.name, true).first;
      it->second = it->second && record.group == noGroup;
    }
    for (const Record *it = model.begin; it != model.end; ++it) {
      if (it != model.begin && it[-1].name == it->name)
        continue;
      // an action made for a weapon stays the hero's
      const auto known = plain.find(it->name);
      if (known == plain.end())
        Replace(set, it->name, Named(model, it->name));
      else if (known->second)
        Take(set, it->name, Named(model, it->name));
    }
    for (const auto &move : moves)
      Take(set, Crc(move.name), MoveOf(model, move.name));
  }
  for (const char *name : faceNames)
    Replace(set, Crc(name), Named(model, Crc(name)));

  std::stable_sort(set.begin(), set.end(),
                   [](const Record &a, const Record &b) { return a.name < b.name; });
  auto *records = reinterpret_cast<Record *>(GameMalloc(set.size() * sizeof(Record)));
  if (!records)
    return hero;
  std::copy(set.begin(), set.end(), records);
  for (const auto &record : set)
    if (record.properties)
      ++record.properties[1];
  return {records, records + set.size(), records + set.size()};
}

void LogMoves(const Range &hero, const Range &model, const Range &result) {
  const auto first = [](const Range &set, const char *name) {
    const auto found = Named(set, Crc(name));
    for (const auto &record : found)
      if (record.group == Crc("STAND"))
        return record.anim;
    return found.empty() ? -1 : found.front().anim;
  };
  for (const auto &move : moves)
    LogInfo("%s: hero %d, model %d, now %d", move.name, first(hero, move.name),
            first(model, move.name), first(result, move.name));
  for (const char *name : faceNames)
    LogInfo("%s: hero %d, model %d, now %d", name, first(hero, name), first(model, name),
            first(result, name));
}

// the definition is held, so a set of ours is never freed by the game
bool TakeHeroDef(CThing *hero) {
  auto *def = AnimDef(*reinterpret_cast<unsigned char **>(reinterpret_cast<char *>(hero) + thingDef));
  if (!def)
    return false;
  if (def == heroDef) {
    HeroShape::Release(def);
    return true;
  }
  if (heroDef) {
    SetOf(heroDef) = own;
    HeroShape::Release(heroDef);
    made.clear();
  }
  heroDef = def;
  own = installed = SetOf(def);

  SetVoice(ownVoice);
  HeroShape::Release(heroSound);
  heroSound = SoundDef(*reinterpret_cast<unsigned char **>(reinterpret_cast<char *>(hero) + thingDef));
  if (heroSound)
    CallMethod<assignString, void *, void *>(&ownVoice, heroSound + soundIdentifier);
  return true;
}

void Install(const Range &set) {
  if (heroDef)
    SetOf(heroDef) = set;
  installed = set;
}

// what the game has already taken from the old set
void Forget(CThing *hero) {
  if (auto *look = hero->GetTC(TCI_LOOK)) {
    int none[2] = {};
    for (int offset : {headTurnH, headTurnV})
      CallMethod<assignPointer, char *, int *>(reinterpret_cast<char *>(look) + offset, none);
    CallMethod<headAnims, CTCBase *>(look);
  }
  if (auto *component = hero->GetTC(TCI_ANIMATION))
    if (auto *anims = CallMethodAndReturn<void *, animateThing, CTCBase *>(component))
      for (int layer : faceLayers)
        CallMethod<removeLayer, void *, int>(anims, layer);
  CallMethod<preloadAnims, CThing *>(hero);
}

// true once the hero stands again with the new walk and run
bool StandAgain(CThing *hero) {
  auto *manager = *reinterpret_cast<char **>(reinterpret_cast<char *>(hero) + modeManager);
  if (!manager)
    return false;
  auto **head = *reinterpret_cast<void ***>(manager + 0xc);
  if (!head || *head == head)
    return false;
  auto *mode = static_cast<void **>(*head)[2];
  if (!mode || (*reinterpret_cast<uintptr_t **>(mode))[activateSlot] != standActivate)
    return false;
  CallMethod<standActivate, void *>(mode);
  return true;
}

} // namespace

bool Enabled() { return enabled; }

void SetEnabled(bool on) { enabled = on; }

void Update(CThing *hero, unsigned int model) {
  static CThing *changedHero = nullptr;
  static unsigned int changedModel = 0;
  static bool changedAll = false;
  static bool waiting = false;

  const bool all = enabled && model;
  if (!hero) {
    if (installed.begin != own.begin)
      Install(own);
    SetVoice(ownVoice);
    changedHero = nullptr;
    changedModel = 0;
    changedAll = waiting = false;
    return;
  }
  static const bool matches = CodeMatches();
  if (!matches)
    return;
  if (model == changedModel && all == changedAll && (hero == changedHero || !model)) {
    if (waiting && StandAgain(hero))
      waiting = false;
    return;
  }
  changedHero = hero;
  changedModel = model;
  changedAll = all;
  if (!TakeHeroDef(hero))
    return;

  Range set = own;
  if (model) {
    const auto known = made.find({model, all});
    if (known != made.end()) {
      set = known->second;
    } else {
      unsigned char *creature = HeroShape::Creature(model);
      unsigned char *def = AnimDef(creature);
      if (def && def != heroDef && IsSorted(own) && IsSorted(SetOf(def))) {
        set = Merge(own, SetOf(def), all);
        made[{model, all}] = set;
        LogMoves(own, SetOf(def), set);
      }
      HeroShape::Release(def);
      HeroShape::Release(creature);
    }
  }
  Install(set);
  SetVoice(ownVoice);
  if (all) {
    unsigned char *creature = HeroShape::Creature(model);
    unsigned char *sound = SoundDef(creature);
    if (sound)
      SetVoice(*reinterpret_cast<void **>(sound + soundIdentifier));
    HeroShape::Release(sound);
    HeroShape::Release(creature);
  }
  Forget(hero);
  waiting = !StandAgain(hero);
  LogInfo("Animations with model %u: %s, %d of %d", model,
          !model ? "own" : all ? "the model's" : "own but the face", int(set.end - set.begin),
          int(own.end - own.begin));
}

} // namespace ModelAnims
