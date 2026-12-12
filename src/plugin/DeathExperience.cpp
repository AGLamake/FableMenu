#include "DeathExperience.h"
#include "WorldActions.h"
#include "../core.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <cstring>
#include <map>
#include <mutex>

namespace {

std::mutex mutex;
std::map<unsigned long long, int> amounts;
// by the index of the kind, asking the game for it every frame is not free
std::map<int, int> kindAmounts;
uintptr_t gameRound = 0;

unsigned long long Uid(const CThing *thing) {
  unsigned long long uid;
  memcpy(&uid, reinterpret_cast<const char *>(thing) + 0x18, sizeof(uid));
  return uid;
}

bool Own(const CThing *creature, int &amount) {
  std::lock_guard<std::mutex> lock(mutex);
  const auto found = amounts.find(Uid(creature));
  if (found == amounts.end())
    return false;
  amount = found->second;
  return true;
}

int __cdecl DeathAmount(CThing *creature, int amount) {
  Own(creature, amount);
  return amount;
}

// takes the place of the rounding in the death code, ebp is the creature there
__declspec(naked) void DeathAmountStub() {
  __asm {
    call dword ptr [gameRound]
    push eax
    push ebp
    call DeathAmount
    add esp, 8
    ret
  }
}

void Install() {
  static bool installed = false;
  if (installed)
    return;
  installed = true;
  Memory::ReadCall(0x77A904, gameRound);
  Memory::VP::InjectHook(0x77A904, DeathAmountStub);
}

// the experience field of the creature definition, as the death code reads it
int ReadKindAmount(CThing *creature) {
  void *def = *reinterpret_cast<void **>(reinterpret_cast<char *>(creature) + 0x70);
  if (!def)
    return 0;
  void **counted = nullptr;
  if (!CallMethodAndReturn<bool, 0x485815, void *, void ***>(def, &counted) || !counted)
    return 1;
  const char *data = *reinterpret_cast<char **>(reinterpret_cast<char *>(counted) + 0x40);
  const int amount = *reinterpret_cast<const int *>(data + 0x34);
  // the definition is counted, give it back
  if (--reinterpret_cast<int *>(counted)[1] == 0)
    reinterpret_cast<void(__thiscall *)(void *)>((*reinterpret_cast<void ***>(counted))[1])(counted);
  return amount;
}

} // namespace

bool DeathExperience::Supported() {
  // the code is checked before the patch changes the last call
  static const bool matches =
      CThing::CanSetExperienceOrbs() &&
      Memory::MemEquals(0x77A894, {0x8B, 0xE9}) &&
      Memory::MemEquals(0x77A8FC, {0xDB, 0x44, 0x24, 0x14, 0xD8, 0x4C, 0x24, 0x18, 0xE8}) &&
      Memory::MemEquals(0x485815, {0x55, 0x8B, 0xEC, 0x51, 0x56, 0x57});
  return matches;
}

int DeathExperience::Amount(CThing *creature) {
  if (!Supported())
    return 0;
  int amount = 0;
  if (Own(creature, amount))
    return amount;
  if (!creature->LeavesExperienceOrbs())
    return 0;
  const int kind = creature->GetDefIndex();
  const auto found = kindAmounts.find(kind);
  if (found != kindAmounts.end())
    return found->second;
  return kindAmounts[kind] = ReadKindAmount(creature);
}

void DeathExperience::Set(CThing *creature, int amount) {
  if (!Supported())
    return;
  {
    std::lock_guard<std::mutex> lock(mutex);
    amounts[Uid(creature)] = amount;
  }
  WorldActions::QueueOnThing(creature, [amount](CWorld *, CThing *creature) {
    Install();
    creature->SetLeavesExperienceOrbs(amount > 0);
  });
}

void DeathExperience::Forget() {
  std::lock_guard<std::mutex> lock(mutex);
  amounts.clear();
}
