#include "SpellEffects.h"

#include "EffectSwaps.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"

namespace SpellEffects {

namespace {

// CTCSpecialAbilities::CreateParticleEffect: every effect of the hero's
// abilities is made here, the lightning beams included
constexpr uintptr_t createEffect = 0x72AB70;

using CreateEffectFn = CThing *(__fastcall *)(int, const CVector *);
CreateEffectFn originalCreate = nullptr;

EffectSwaps swaps;
RecentEffects recent;

CThing *__fastcall CreateEffect(int effect, const CVector *pos) {
  recent.Note(effect);
  const int shown = swaps.Find(effect);
  if (shown != effect) {
    if (CThing *thing = originalCreate(shown, pos))
      return thing;
  }
  return originalCreate(effect, pos);
}

} // namespace

bool Install() {
  static bool failed = false;
  if (originalCreate)
    return true;
  if (failed)
    return false;
  auto *entry = reinterpret_cast<void *>(createEffect);
  failed = true;
  if (Memory::MemEquals(createEffect, {0x51, 0x56, 0x6a, 0x00, 0xe8, 0x07, 0x5d, 0xfb, 0xff}) &&
      MH_CreateHook(entry, reinterpret_cast<void *>(&CreateEffect),
                    reinterpret_cast<void **>(&originalCreate)) == MH_OK) {
    if (MH_EnableHook(entry) == MH_OK) {
      failed = false;
    } else {
      MH_RemoveHook(entry);
      originalCreate = nullptr;
    }
  }
  if (failed)
    LogWarning("Ability effect code does not match this Fable.exe, effect swaps are disabled");
  return !failed;
}

bool Installed() { return originalCreate != nullptr; }

int Recent(int index) { return recent.Get(index); }
int RecentCount() { return RecentEffects::size; }
void ClearRecent() { recent.Clear(); }

bool Swap(int from, int to) { return swaps.Set(from, to); }
int SwapCount() { return swaps.Count(); }
bool GetSwap(int index, int &from, int &to) { return swaps.Get(index, from, to); }
int SwapSlots() { return EffectSwaps::size; }
void ClearSwaps() { swaps.Clear(); }

} // namespace SpellEffects
