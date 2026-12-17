#include "LookGuard.h"

#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include "../minhook/include/MinHook.h"
#include <atomic>

namespace LookGuard {

namespace {

// methods of CGameScriptInterface
constexpr uintptr_t changeHeroHairstyle = 0x89b450;
constexpr uintptr_t removeHeroHairstyle = 0x89b4d0;
constexpr uintptr_t removeHeroClothing = 0x89b390;

using ChangeFn = void(__thiscall *)(void *, const CCharString *);
using RemoveFn = void(__thiscall *)(void *);
ChangeFn originalChangeHair = nullptr;
RemoveFn originalRemoveHair = nullptr;
RemoveFn originalRemoveClothes = nullptr;

std::atomic<bool> hairKept{false};
std::atomic<bool> clothesKept{false};

void __fastcall ChangeHair(void *script, void *, const CCharString *style) {
  if (hairKept)
    LogInfo("A script was not let change the hero's hair");
  else
    originalChangeHair(script, style);
}

void __fastcall RemoveHair(void *script, void *) {
  if (hairKept)
    LogInfo("A script was not let remove the hero's hair");
  else
    originalRemoveHair(script);
}

void __fastcall RemoveClothes(void *script, void *) {
  if (clothesKept)
    LogInfo("A script was not let take the hero's clothes off");
  else
    originalRemoveClothes(script);
}

template <class Fn>
bool InstallHook(uintptr_t address, void *detour, Fn &original) {
  if (original)
    return true;
  auto *entry = reinterpret_cast<void *>(address);
  if (MH_CreateHook(entry, detour, reinterpret_cast<void **>(&original)) != MH_OK)
    return false;
  if (MH_EnableHook(entry) == MH_OK)
    return true;
  MH_RemoveHook(entry);
  original = nullptr;
  return false;
}

} // namespace

bool Available() {
  static const bool matches =
      Memory::MemEquals(changeHeroHairstyle, {0x51, 0x57, 0x8B, 0xF9, 0x8B, 0x4F, 0x14, 0xE8}) &&
      Memory::MemEquals(removeHeroHairstyle, {0x51, 0x8B, 0x49, 0x14, 0xE8, 0x97, 0xE4, 0xBA}) &&
      Memory::MemEquals(removeHeroClothing, {0x51, 0x8B, 0x49, 0x14, 0xE8, 0xD7, 0xE5, 0xBA});
  // the hooks change these bytes, the first answer is kept
  return matches;
}

bool HairKept() { return hairKept; }

bool KeepHair(bool on) {
  if (on && (!Available() ||
             !InstallHook(changeHeroHairstyle, reinterpret_cast<void *>(&ChangeHair), originalChangeHair) ||
             !InstallHook(removeHeroHairstyle, reinterpret_cast<void *>(&RemoveHair), originalRemoveHair))) {
    LogError("Unable to keep the hero's hair from scripts");
    return false;
  }
  hairKept = on;
  return true;
}

bool ClothesKept() { return clothesKept; }

bool KeepClothes(bool on) {
  if (on && (!Available() ||
             !InstallHook(removeHeroClothing, reinterpret_cast<void *>(&RemoveClothes), originalRemoveClothes))) {
    LogError("Unable to keep the hero's clothes from scripts");
    return false;
  }
  clothesKept = on;
  return true;
}

} // namespace LookGuard
