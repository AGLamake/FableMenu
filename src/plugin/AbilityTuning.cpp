#include "AbilityTuning.h"

#include "GhostCreatures.h"
#include "HeroAbilities.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <atomic>

namespace AbilityTuning {

using namespace AbilityValues;

namespace {

// gets a definition by its index with an extra reference
constexpr uintptr_t getDef = 0x7CC8E0;
// CTCMultiStrike::FrameUpdate, the jump taken until the hits are counted
constexpr uintptr_t strikeJump = 0x7CCF1D;
// CTCGhostSword::MakeSwordsAppear and AddSword
constexpr uintptr_t makeSwords = 0x7C5DB0;
constexpr uintptr_t addSword = 0x7C57C0;

// EHeroAbility, counted from zero
enum { ForcePush, SlowTime, Enflame, Shield, Turncoat, DrainLife, RaiseDead, Berserk, MultiStrike, Summon,
       Lightning, BattleCharge, AssassinRush, HealLife, GhostSword, Fireball, MultiArrow, DivineWrath, UnholyPower };

enum Def { PushDef, TimeDef, EnflameDef, ShieldDef, TurncoatDef, DrainDef, BerserkDef, StrikeDef, SummonDef,
           LightningDef, ChargeDef, RushDef, HealDef, SwordDef, FireballDef, ArrowDef, DivineDef, UnholyDef,
           numDefs,
           // these are not one definition
           ShotDefs, AbilityDefs, NoDef };

// the vtable tells that the class is the one the offsets are for
const struct {
  const char *name;
  uintptr_t vtable;
} defs[numDefs] = {
    {"SPECIAL_ABILITIES_FORCE_PUSH_DEF_INSTANCE", 0x12342CC},
    {"SPECIAL_ABILITIES_BULLET_TIME_DEF_INSTANCE", 0x1234264},
    {"SPECIAL_ABILITIES_ENFLAME_DEF_INSTANCE", 0x1234334},
    {"SPECIAL_ABILITIES_PHYSICAL_SHIELD_DEF_INSTANCE", 0x123439C},
    {"SPECIAL_ABILITIES_TURNCOAT_SPELL_DEF_INSTANCE", 0x123453C},
    {"SPECIAL_ABILITIES_DRAIN_LIFE_DEF_INSTANCE", 0x1234404},
    {"SPECIAL_ABILITIES_BERSERK_DEF_INSTANCE", 0x12341FC},
    {"SPECIAL_ABILITIES_MULTI_STRIKE_DEF_INSTANCE", 0x123412C},
    {"SPECIAL_ABILITIES_SUMMON_SPELL_DEF_INSTANCE", 0x1234674},
    {"SPECIAL_ABILITIES_LIGHTNING_SPELL_DEF_INSTANCE", 0x123460C},
    {"SPECIAL_ABILITIES_BATTLE_CHARGE_DEF_INSTANCE", 0x12340C4},
    {"SPECIAL_ABILITIES_ASSASSIN_RUSH_DEF_INSTANCE", 0x123405C},
    {"SPECIAL_ABILITIES_HEAL_LIFE_DEF_INSTANCE", 0x123446C},
    {"SPECIAL_ABILITIES_GHOST_SWORD_DEF_INSTANCE", 0x12344D4},
    {"SPECIAL_ABILITIES_FIREBALL_SPELL_DEF_INSTANCE", 0x12345A4},
    {"SPECIAL_ABILITIES_MULTI_ARROW_DEF_INSTANCE", 0x1234194},
    {"SPECIAL_ABILITIES_DIVINE_WRATH_DEF_INSTANCE", 0x123487C},
    {"SPECIAL_ABILITIES_UNHOLY_POWER_DEF_INSTANCE", 0x12348E4},
};
constexpr uintptr_t shotVtable = 0x1234E2C;
const char *const shots[numLevels] = {"FIREBALL_1", "FIREBALL_2", "FIREBALL_3", "FIREBALL_4"};
constexpr uintptr_t abilityVtable = 0x1233974;
const char *const abilityDefs[HeroAbilities::numAbilities] = {
    "HERO_ABILITY_WILL_FORCE_PUSH", "HERO_ABILITY_SKILL_TIME_SPELL", "HERO_ABILITY_WILL_ENFLAME",
    "HERO_ABILITY_WILL_PHYSICAL_SHIELD_SPELL", "HERO_ABILITY_WILL_TURNCOAT", "HERO_ABILITY_WILL_DRAIN_LIFE",
    "HERO_ABILITY_WILL_RAISE_DEAD", "HERO_ABILITY_STENGTH_BERSERK", "HERO_ABILITY_STENGTH_DOUBLE_STRIKE",
    "HERO_ABILITY_WILL_SUMMON_SPELL", "HERO_ABILITY_WILL_LIGHTNING", "HERO_ABILITY_STRENGTH_BATTLE_CHARGE",
    "HERO_ABILITY_SKILL_ASSASSIN_RUSH", "HERO_ABILITY_WILL_HEAL_LIFE", "HERO_ABILITY_WILL_GHOST_SWORD",
    "HERO_ABILITY_WILL_FIREBALL", "HERO_ABILITY_SKILL_MULTI_ARROW", "HERO_ABILITY_SKILL_DIVINE_WRATH_SPELL",
    "HERO_ABILITY_SKILL_UNHOLY_POWER_SPELL",
};

// how the levels are kept: four numbers in a row, in a vector, or one for all
enum Store { Row, Vector, Single };

struct Param {
  int ability;
  const char *ini;
  const char *key, *name;
  int def;
  int offset;
  Store store;
  bool whole;
  float min, max;
  // a typed number does not go above this
  float limit = 10000;
  // what is shown for 1 in the game
  float scale = 1;
};

#define RADIUS "radius", "Radius"
#define DAMAGE "damage", "Damage"
#define DURATION "duration", "Duration, seconds"
#define RANGE "range", "Range"
#define PAUSE "pause", "Pause between hits, seconds"
#define MANA_SECOND "mana_second", "Mana per second"
#define SLOWDOWN "slowdown", "Time slowdown, times"

// The minimums matter: a pause below a frame or no healing at all would never
// end, and some counts are divided by
const Param params[] = {
    {ForcePush, "fPushDamage", DAMAGE, PushDef, 0x8c, Vector, false, 0, 200},
    {ForcePush, "fPushRadius", RADIUS, PushDef, 0x78, Vector, false, 0, 50},
    {ForcePush, "fPushSpeed", "push", "Push strength", PushDef, 0x88, Single, false, 0, 20, 100},
    {ForcePush, "fPushPause", "cast_pause", "Pause between casts, seconds", PushDef, 0x98, Vector, false, 0.1f, 5},
    {SlowTime, "fTimeLength", DURATION, TimeDef, 0x3c, Row, false, 1, 120},
    {SlowTime, "iTimeSlow", SLOWDOWN, TimeDef, 0x4c, Row, true, 1, 10, 100},
    {Enflame, "fEnflameDamage", DAMAGE, EnflameDef, 0x88, Row, false, 0, 300},
    {Enflame, "fEnflameRadius", RADIUS, EnflameDef, 0x98, Vector, false, 0, 50},
    {Shield, "fShieldMana", "mana_damage", "Mana per point of damage", ShieldDef, 0x138, Vector, false, 0, 200},
    {Turncoat, "fTurncoatTime", DURATION, TurncoatDef, 0x54, Vector, false, 1, 300},
    {Turncoat, "fTurncoatRange", RANGE, TurncoatDef, 0x60, Vector, false, 1, 50},
    {Turncoat, "fTurncoatSpeed", "subdue", "Subduing speed", TurncoatDef, 0x48, Vector, false, 1, 300},
    {Turncoat, "fTurncoatMana", MANA_SECOND, TurncoatDef, 0x3c, Vector, false, 0, 500},
    {DrainLife, "fDrainHealth", "drain", "Health taken", DrainDef, 0x3c, Vector, false, 0, 100},
    {DrainLife, "fDrainRange", RANGE, DrainDef, 0x54, Vector, false, 0, 30},
    {DrainLife, "iDrainStreams", "streams", "Streams", DrainDef, 0x48, Vector, true, 1, 12, 100},
    {Berserk, "fBerserkTime", DURATION, BerserkDef, 0x7c, Vector, false, 1, 300},
    {Berserk, "fBerserkDamage", "damage_enemy", "Damage to enemies, times", BerserkDef, 0x88, Vector, false, 0, 20},
    {Berserk, "fBerserkHurt", "damage_hero", "Damage to the hero, times", BerserkDef, 0x98, Vector, false, 0, 5},
    {Berserk, "fBerserkBehead", "behead", "Beheading chance, %", BerserkDef, 0x138, Vector, false, 0, 100, 100, 100},
    {Berserk, "fBerserkBlast", "blast", "Blast radius", BerserkDef, 0xbc, Single, false, 0, 50},
    {MultiStrike, "iStrikes", "strikes", "Hits", StrikeDef, 0x78, Vector, true, 2, 12},
    {MultiStrike, "fStrikeDamage", "damage_hit", "Damage per hit, times", StrikeDef, 0x84, Vector, false, 0, 10},
    {MultiStrike, "fStrikePause", PAUSE, StrikeDef, 0x6c, Vector, false, 0.1f, 2},
    {Summon, "fSummonTime", DURATION, SummonDef, 0x3c, Vector, false, 1, 600},
    {Lightning, "fLightningDamage", DAMAGE, LightningDef, 0x48, Vector, false, 0, 50},
    {Lightning, "fLightningSide", "damage_side", "Damage of the side beams", LightningDef, 0x54, Vector, false, 0, 50},
    {Lightning, "fLightningRange", RANGE, LightningDef, 0x3c, Vector, false, 1, 50},
    {Lightning, "iLightningBeams", "beams", "Beams", LightningDef, 0x84, Vector, true, 1, 10, 100},
    {Lightning, "iLightningSideBeams", "beams_side", "Side beams", LightningDef, 0x9c, Vector, true, 0, 20, 100},
    {Lightning, "fLightningPause", PAUSE, LightningDef, 0x100, Vector, false, 0.1f, 3},
    {Lightning, "fLightningMana", MANA_SECOND, LightningDef, 0xc0, Vector, false, 0, 500, 10000, -1},
    {BattleCharge, "fChargeDamage", DAMAGE, ChargeDef, 0x58, Vector, false, 0, 300},
    {BattleCharge, "iChargePeople", "people", "Enemies hit", ChargeDef, 0x90, Vector, true, 1, 30},
    {AssassinRush, "fRushDistance", "distance", "Distance", RushDef, 0x80, Vector, false, 1, 50},
    {AssassinRush, "fRushTime", "slow_time", "Time slowed for, seconds", RushDef, 0x70, Single, false, 0.1f, 10},
    {AssassinRush, "iRushSlow", SLOWDOWN, RushDef, 0x78, Single, true, 1, 10, 100},
    {HealLife, "fHealHealth", "heal", "Health restored", HealDef, 0x48, Vector, false, 1, 500},
    {HealLife, "fHealSpeed", "heal_speed", "Healing speed", HealDef, 0x3c, Vector, false, 0.1f, 50},
    {HealLife, "fHealRadius", RADIUS, HealDef, 0x54, Vector, false, 0, 50},
    // without a place in a definition the number is for MakeSwords
    {GhostSword, "iSwords", "swords", "Swords", NoDef, 0, Row, true, 1, 12},
    {GhostSword, "iSwordTime", DURATION, SwordDef, 0x3c, Row, false, 5, 600},
    {Fireball, "fFireballDamage", "damage_direct", "Damage of a direct hit", ShotDefs, 0x54, Row, false, 0, 300},
    {Fireball, "fFireballMana", "mana", "Mana", FireballDef, 0x44, Vector, false, 0, 2000},
    {MultiArrow, "iArrows", "arrows", "Arrows per shot", ArrowDef, 0x4c, Row, true, 1, 20},
    {MultiArrow, "iShots", "shots", "Shots", ArrowDef, 0x3c, Row, true, 1, 20},
    {MultiArrow, "fArrowDamage", "damage_arrow", "Damage per arrow, times", ArrowDef, 0x74, Vector, false, 0, 10},
    {DivineWrath, "fDivineDamage", "damage_hit_points", "Damage per hit", DivineDef, 0x94, Vector, false, 0, 100},
    {DivineWrath, "fDivineRadius", RADIUS, DivineDef, 0xac, Vector, false, 1, 50},
    {DivineWrath, "fDivineTime", DURATION, DivineDef, 0xa0, Vector, false, 1, 60},
    {DivineWrath, "fDivinePause", PAUSE, DivineDef, 0x88, Vector, false, 0.1f, 2},
    {DivineWrath, "fDivineMana", MANA_SECOND, DivineDef, 0xdc, Vector, false, 0, 1000},
    {UnholyPower, "fUnholyDamage", "damage_hit_points", "Damage per hit", UnholyDef, 0x94, Vector, false, 0, 100},
    {UnholyPower, "fUnholyRadius", RADIUS, UnholyDef, 0xac, Vector, false, 1, 50},
    {UnholyPower, "fUnholyTime", DURATION, UnholyDef, 0xa0, Vector, false, 1, 60},
    {UnholyPower, "fUnholyPause", PAUSE, UnholyDef, 0x88, Vector, false, 0.1f, 2},
    {UnholyPower, "fUnholyMana", MANA_SECOND, UnholyDef, 0xdc, Vector, false, 0, 1000},
#define COSTS(ability) \
    {ability, "iMana" #ability, "mana", "Mana", AbilityDefs, 0x70, Vector, true, 0, 3000, 1000000}, \
    {ability, "iExp" #ability, "experience", "Experience to learn", AbilityDefs, 0x80, Vector, true, 0, 100000, 10000000}
#define EXPERIENCE(ability) \
    {ability, "iExp" #ability, "experience", "Experience to learn", AbilityDefs, 0x80, Vector, true, 0, 100000, 10000000}
    COSTS(ForcePush), COSTS(SlowTime), COSTS(Enflame), COSTS(Shield), COSTS(Turncoat), COSTS(DrainLife),
    COSTS(RaiseDead), COSTS(Berserk), COSTS(MultiStrike), COSTS(Summon), COSTS(Lightning), COSTS(BattleCharge),
    COSTS(AssassinRush), COSTS(HealLife), COSTS(GhostSword), COSTS(MultiArrow),
    // their mana is in their own definitions
    EXPERIENCE(Fireball), EXPERIENCE(DivineWrath), EXPERIENCE(UnholyPower),
#undef COSTS
#undef EXPERIENCE
};
const int numParams = sizeof(params) / sizeof(params[0]);

std::atomic<float> chosen[numParams][numLevels];
std::atomic<bool> changed{false}, asked{false}, ready{false}, failed{false};

// set once, before ready
bool usable[numParams];
unsigned char *cells[numParams][numLevels];
unsigned char saved[numParams][numLevels][4];
int arrowsParam = -1, shotsParam = -1, swordsParam = -1;
float swordDistance;

using MakeSwordsFn = void(__fastcall *)(unsigned char *, int);
MakeSwordsFn originalMakeSwords = nullptr;

// the game places one to four swords, by the level
void __fastcall MakeSwords(unsigned char *ghostSword, int edx) {
  const GhostCreatures::Call call(ghostSword);
  const int level = *reinterpret_cast<int *>(ghostSword + 0x3c);
  const int count = level >= 0 && level < numLevels ? (int)chosen[swordsParam][level] : 0;
  CThing *caster = *reinterpret_cast<CThing **>(ghostSword + 4);
  if (count <= 0 || !caster) {
    originalMakeSwords(ghostSword, edx);
    return;
  }
  const CVector center = *caster->GetPosition();
  ThingTransform::State state;
  if (!ThingTransform::Read(caster, state))
    state.orientation.Forward = {};
  for (int i = 0; i < count; ++i) {
    const Offset offset = SwordOffset(i, count, swordDistance, state.orientation.Forward.X,
                                      state.orientation.Forward.Y);
    CVector place = center;
    place.X += offset.x;
    place.Y += offset.y;
    CallMethod<addSword, unsigned char *, const CVector *>(ghostSword, &place);
  }
}

bool HookSwords() {
  auto *entry = reinterpret_cast<void *>(makeSwords);
  if (MH_CreateHook(entry, reinterpret_cast<void *>(&MakeSwords),
                    reinterpret_cast<void **>(&originalMakeSwords)) != MH_OK)
    return false;
  if (MH_EnableHook(entry) == MH_OK)
    return true;
  MH_RemoveHook(entry);
  originalMakeSwords = nullptr;
  return false;
}

unsigned char *AcquireDef(CGameDefinitionManager *manager, const char *def, uintptr_t vtable) {
  CCharString name(const_cast<char *>(def));
  const int index = manager->GetDefGlobalIndexFromName(&name);
  unsigned char *result = nullptr;
  // never released: the numbers are changed in place
  if (index <= 0 ||
      !CallMethodAndReturn<bool, getDef, CGameDefinitionManager *, int, unsigned char **>(manager, index, &result) ||
      !result || *reinterpret_cast<uintptr_t *>(result) != vtable) {
    LogWarning("Ability definition %s was not found", def);
    return nullptr;
  }
  return result;
}

bool CodeMatches() {
  return Memory::MemEquals(getDef, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7e}) &&
         Memory::MemEquals(strikeJump, {0x75, 0x0c, 0x68, 0x87}) &&
         Memory::MemEquals(makeSwords, {0x81, 0xec, 0x9c, 0x00, 0x00, 0x00, 0x56, 0x8b, 0xf1}) &&
         Memory::MemEquals(addSword, {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec, 0x3c}) &&
         Memory::MemEquals(0x7C5E13, {0xd9, 0x41, 0x54});
}

float ReadCell(int param, const unsigned char *cell) {
  float value;
  if (params[param].whole) {
    int whole;
    memcpy(&whole, cell, sizeof(whole));
    value = (float)whole;
  } else {
    memcpy(&value, cell, sizeof(value));
  }
  return value * params[param].scale;
}

// finds the numbers of one parameter in its definition, or four of them
bool Locate(int param, unsigned char *const def[numLevels]) {
  const Param &p = params[param];
  for (int i = 0; i < Levels(param); ++i) {
    if (!def[i])
      return false;
    unsigned char *place = def[i] + p.offset;
    if (p.store == Vector) {
      unsigned char *begin = *reinterpret_cast<unsigned char **>(place);
      unsigned char *end = *reinterpret_cast<unsigned char **>(place + 4);
      if (!begin || end < begin || end - begin < numLevels * 4)
        return false;
      place = begin + i * 4;
    } else if (p.store == Row && p.def != ShotDefs) {
      place += i * 4;
    }
    const float value = ReadCell(param, place);
    if (!(value >= 0 && value < 10000000))
      return false;
    cells[param][i] = place;
    memcpy(saved[param][i], place, 4);
  }
  return true;
}

bool ReadDefs(CGameDefinitionManager *manager) {
  if (!CodeMatches())
    return false;
  unsigned char *loaded[numDefs], *shot[numLevels];
  for (int i = 0; i < numDefs; ++i)
    loaded[i] = AcquireDef(manager, defs[i].name, defs[i].vtable);
  for (int i = 0; i < numLevels; ++i)
    shot[i] = AcquireDef(manager, shots[i], shotVtable);
  unsigned char *ability[HeroAbilities::numAbilities];
  for (int i = 0; i < HeroAbilities::numAbilities; ++i)
    ability[i] = AcquireDef(manager, abilityDefs[i], abilityVtable);

  for (int i = 0; i < numParams; ++i) {
    const Param &p = params[i];
    if (p.def == NoDef) {
      swordsParam = i;
      swordDistance = loaded[SwordDef] ? *reinterpret_cast<float *>(loaded[SwordDef] + 0x54) : 0;
      usable[i] = swordDistance > 0 && swordDistance < 100 && HookSwords();
      continue;
    }
    if (p.def == ShotDefs) {
      usable[i] = Locate(i, shot);
      continue;
    }
    unsigned char *def = p.def == AbilityDefs ? ability[p.ability] : loaded[p.def];
    unsigned char *const same[numLevels] = {def, def, def, def};
    usable[i] = Locate(i, same);
    if (p.def == ArrowDef && p.offset == 0x4c)
      arrowsParam = i;
    if (p.def == ArrowDef && p.offset == 0x3c)
      shotsParam = i;
  }

  // the two are changed together
  bool arrows = usable[arrowsParam] && usable[shotsParam];
  for (int i = 0; arrows && i < numLevels; ++i) {
    const float perShot = ReadCell(arrowsParam, saved[arrowsParam][i]);
    arrows = perShot >= 1 && ReadCell(shotsParam, saved[shotsParam][i]) >= perShot;
  }
  usable[arrowsParam] = usable[shotsParam] = arrows;

  bool any = false;
  for (bool param : usable)
    any = any || param;
  return any;
}

void Apply() {
  for (int i = 0; i < numParams; ++i) {
    const Param &p = params[i];
    if (!usable[i] || i == arrowsParam || i == shotsParam || i == swordsParam)
      continue;
    for (int level = 0; level < Levels(i); ++level) {
      const float value = chosen[i][level];
      if (value < 0) {
        memcpy(cells[i][level], saved[i][level], 4);
      } else if (p.whole) {
        const int whole = (int)(value / p.scale + 0.5f);
        memcpy(cells[i][level], &whole, 4);
      } else {
        const float number = value / p.scale;
        memcpy(cells[i][level], &number, 4);
      }
    }
  }
  if (!usable[arrowsParam])
    return;
  for (int level = 0; level < numLevels; ++level) {
    const float perShot = chosen[arrowsParam][level], count = chosen[shotsParam][level];
    const Arrows arrows = MakeArrows({(int)ReadCell(shotsParam, saved[shotsParam][level]),
                                      (int)ReadCell(arrowsParam, saved[arrowsParam][level])},
                                     perShot > 0 ? (int)perShot : 0, count > 0 ? (int)count : 0);
    memcpy(cells[shotsParam][level], &arrows.total, 4);
    memcpy(cells[arrowsParam][level], &arrows.perShot, 4);
  }
}

std::string IniKey(int param, int level) { return params[param].ini + std::to_string(level + 1); }

void Load() {
  CIniReader user((char *)MOD_USER_INI);
  for (int i = 0; i < numParams; ++i) {
    for (int level = 0; level < numLevels; ++level) {
      const float value = user.ReadFloat("Abilities", IniKey(i, level).c_str(), own);
      chosen[i][level] = value < params[i].min ? own : Allowed(params[i].min, params[i].limit, value);
    }
  }
  GhostCreatures::Load();
  if (AnyChosen(-1))
    asked = changed = true;
}

} // namespace

bool Failed() { return failed; }

bool Ready() {
  asked = true;
  return ready;
}

int ParamCount() { return numParams; }
bool Usable(int param) { return usable[param]; }
int Ability(int param) { return params[param].ability; }
const char *Key(int param) { return params[param].key; }
const char *Name(int param) { return params[param].name; }
int Levels(int param) { return params[param].store == Single ? 1 : numLevels; }
bool Whole(int param) { return params[param].whole; }
float SliderMin(int param) { return params[param].min; }
float SliderMax(int param) { return params[param].max; }

float Original(int param, int level) {
  if (param == swordsParam)
    return level + 1.0f;
  const float value = ReadCell(param, saved[param][level]);
  if (param == shotsParam)
    return (float)(int)(value / ReadCell(arrowsParam, saved[arrowsParam][level]));
  return value;
}

float Value(int param, int level) {
  const float value = chosen[param][level];
  return value < 0 ? Original(param, level) : value;
}

void Choose(int param, int level, float value) {
  const Param &p = params[param];
  if (p.whole)
    value = std::floor(value + 0.5f);
  value = Allowed(p.min, p.limit, value);
  chosen[param][level] = std::fabs(value - Original(param, level)) < 0.0001f ? own : value;
  changed = true;
}

void Save(int param, int level) {
  CIniReader user((char *)MOD_USER_INI);
  char text[32];
  snprintf(text, sizeof(text), "%.8g", chosen[param][level].load());
  user.WriteString("Abilities", IniKey(param, level).c_str(), text);
}

bool Summons(int ability) {
  return ability == GhostSword && usable[swordsParam] && GhostCreatures::Available();
}

bool AnyChosen(int ability) {
  if ((ability < 0 || ability == GhostSword) && GhostCreatures::Chosen() >= 0)
    return true;
  for (int i = 0; i < numParams; ++i)
    if (ability < 0 || params[i].ability == ability)
      for (const auto &value : chosen[i])
        if (value >= 0)
          return true;
  return false;
}

void Reset(int ability) {
  if ((ability < 0 || ability == GhostSword) && GhostCreatures::Chosen() >= 0) {
    GhostCreatures::Choose(-1);
    GhostCreatures::Save();
  }
  for (int i = 0; i < numParams; ++i) {
    if (ability >= 0 && params[i].ability != ability)
      continue;
    for (int level = 0; level < numLevels; ++level) {
      if (chosen[i][level] < 0)
        continue;
      chosen[i][level] = own;
      Save(i, level);
    }
  }
  changed = true;
}

void Update(bool loading) {
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    Load();
  }
  CGameDefinitionManager *manager = CGameDefinitionManager::GetDefinitionManager();
  if (loading || failed || !asked || !manager)
    return;
  if (!ready) {
    if (!ReadDefs(manager)) {
      failed = true;
      LogWarning("Ability numbers were not found in this Fable.exe");
      return;
    }
    // jne -> jl: with fewer hits set in the middle of a strike the counter
    // would already be past the last one and the strike would never end
    Patch<unsigned char>(strikeJump, 0x7c);
    ready = true;
  }
  if (changed.exchange(false))
    Apply();
}

} // namespace AbilityTuning
