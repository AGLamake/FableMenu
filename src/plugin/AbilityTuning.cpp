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

const char *const keys[numKinds] = {"iArrows", "iShots", "iStrikes", "iSwordTime"};

std::atomic<int> chosen[numKinds][numLevels];
std::atomic<bool> changed{false}, asked{false}, ready{false}, failed{false};

// set once, before ready
Arrows arrowsOriginal[numLevels];
int strikesOriginal[numLevels];
float timeOriginal[numLevels];
int *arrowsTotal, *arrowsPerShot, *strikes;
float *swordTime;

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
    if (!ReadDefs(defs)) {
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
