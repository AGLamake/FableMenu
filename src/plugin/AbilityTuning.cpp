#include "AbilityTuning.h"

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

const char *const keys[numKinds] = {"iArrows", "iShots", "iStrikes", "iSwords", "iSwordTime"};

std::atomic<int> chosen[numKinds][numLevels];
std::atomic<bool> changed{false}, asked{false}, ready{false}, failed{false};

// set once, before ready
Arrows arrowsOriginal[numLevels];
int strikesOriginal[numLevels];
float timeOriginal[numLevels];
int *arrowsTotal, *arrowsPerShot, *strikes;
float *swordTime;
float swordDistance;

using MakeSwordsFn = void(__fastcall *)(unsigned char *, int);
MakeSwordsFn originalMakeSwords = nullptr;

// the game places one to four swords, by the level
void __fastcall MakeSwords(unsigned char *ghostSword, int edx) {
  const int level = *reinterpret_cast<int *>(ghostSword + 0x3c);
  const int count = level >= 0 && level < numLevels ? chosen[Swords][level].load() : 0;
  CThing *caster = *reinterpret_cast<CThing **>(ghostSword + 4);
  if (!count || !caster) {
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

unsigned char *AcquireDef(CGameDefinitionManager *defs, const char *def) {
  CCharString name(const_cast<char *>(def));
  const int index = defs->GetDefGlobalIndexFromName(&name);
  unsigned char *result = nullptr;
  // never released: the numbers are changed in place
  if (index <= 0 ||
      !CallMethodAndReturn<bool, getDef, CGameDefinitionManager *, int, unsigned char **>(defs, index, &result))
    return nullptr;
  return result;
}

bool CodeMatches() {
  // what reads the numbers, for their offsets
  return Memory::MemEquals(getDef, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7e}) &&
         Memory::MemEquals(0x7CC563, {0x8b, 0x54, 0x81, 0x3c}) &&
         Memory::MemEquals(0x7CC56A, {0x8b, 0x7c, 0x81, 0x4c}) &&
         Memory::MemEquals(0x7CCF16, {0x8b, 0x49, 0x78, 0x3b, 0x04, 0x91}) &&
         Memory::MemEquals(strikeJump, {0x75, 0x0c, 0x68, 0x87}) &&
         Memory::MemEquals(makeSwords, {0x81, 0xec, 0x9c, 0x00, 0x00, 0x00, 0x56, 0x8b, 0xf1}) &&
         Memory::MemEquals(addSword, {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec, 0x3c}) &&
         Memory::MemEquals(0x7C5E13, {0xd9, 0x41, 0x54}) &&
         Memory::MemEquals(0x7C5C7F, {0xd8, 0x4c, 0x90, 0x3c});
}

bool ReadDefs(CGameDefinitionManager *defs) {
  if (!CodeMatches())
    return false;
  unsigned char *arrow = AcquireDef(defs, "SPECIAL_ABILITIES_MULTI_ARROW_DEF_INSTANCE");
  unsigned char *strike = AcquireDef(defs, "SPECIAL_ABILITIES_MULTI_STRIKE_DEF_INSTANCE");
  unsigned char *sword = AcquireDef(defs, "SPECIAL_ABILITIES_GHOST_SWORD_DEF_INSTANCE");
  if (!arrow || !strike || !sword)
    return false;

  arrowsTotal = reinterpret_cast<int *>(arrow + 0x3c);
  arrowsPerShot = reinterpret_cast<int *>(arrow + 0x4c);
  strikes = *reinterpret_cast<int **>(strike + 0x78);
  int *strikesEnd = *reinterpret_cast<int **>(strike + 0x7c);
  swordTime = reinterpret_cast<float *>(sword + 0x3c);
  swordDistance = *reinterpret_cast<float *>(sword + 0x54);
  if (!(swordDistance > 0 && swordDistance < 100))
    return false;
  if (!strikes || strikesEnd - strikes < numLevels)
    return false;

  for (int i = 0; i < numLevels; ++i) {
    arrowsOriginal[i] = {arrowsTotal[i], arrowsPerShot[i]};
    strikesOriginal[i] = strikes[i];
    timeOriginal[i] = swordTime[i];
    if (arrowsPerShot[i] < 1 || arrowsTotal[i] < arrowsPerShot[i] || arrowsTotal[i] > 1000 ||
        strikes[i] < 1 || strikes[i] > 1000 || !(swordTime[i] >= 1 && swordTime[i] < 100000))
      return false;
  }
  return true;
}

void Apply() {
  for (int i = 0; i < numLevels; ++i) {
    const Arrows arrows = MakeArrows(arrowsOriginal[i], chosen[ArrowsPerShot][i], chosen[Shots][i]);
    arrowsTotal[i] = arrows.total;
    arrowsPerShot[i] = arrows.perShot;
    const int hits = chosen[Strikes][i], time = chosen[SwordTime][i];
    strikes[i] = hits ? hits : strikesOriginal[i];
    swordTime[i] = time ? (float)time : timeOriginal[i];
  }
}

void Load() {
  CIniReader user((char *)MOD_USER_INI);
  for (int kind = 0; kind < numKinds; ++kind) {
    for (int i = 0; i < numLevels; ++i) {
      const auto key = keys[kind] + std::to_string(i + 1);
      chosen[kind][i] = Allowed(kind, user.ReadInteger("Abilities", key.c_str(), 0));
    }
  }
  if (AnyChosen())
    asked = changed = true;
}

} // namespace

bool Failed() { return failed; }

bool Ready() {
  asked = true;
  return ready;
}

int Original(int kind, int level) {
  switch (kind) {
  case ArrowsPerShot:
    return arrowsOriginal[level].perShot;
  case Shots:
    return arrowsOriginal[level].total / arrowsOriginal[level].perShot;
  case Strikes:
    return strikesOriginal[level];
  case Swords:
    return level + 1;
  default:
    return (int)(timeOriginal[level] + 0.5f);
  }
}

int Chosen(int kind, int level) { return chosen[kind][level]; }

void Choose(int kind, int level, int value) {
  value = Allowed(kind, value);
  chosen[kind][level] = value == Original(kind, level) ? 0 : value;
  changed = true;
}

bool AnyChosen() {
  for (const auto &levels : chosen)
    for (const auto &value : levels)
      if (value)
        return true;
  return false;
}

void Reset() {
  for (auto &levels : chosen)
    for (auto &value : levels)
      value = 0;
  changed = true;
}

void Save() {
  CIniReader user((char *)MOD_USER_INI);
  for (int kind = 0; kind < numKinds; ++kind)
    for (int i = 0; i < numLevels; ++i)
      user.WriteInteger("Abilities", (keys[kind] + std::to_string(i + 1)).c_str(), chosen[kind][i]);
}

void Update(bool loading) {
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    Load();
  }
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (loading || failed || !asked || !defs)
    return;
  if (!ready) {
    if (!ReadDefs(defs) || !HookSwords()) {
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
