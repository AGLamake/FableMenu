#include "DeathExperience.h"
#include "DeathXpRule.h"
#include "NpcGroups.h"
#include "WorldActions.h"
#include "../core.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include "../utils/ModPaths.h"
#include "menu/MenuCommon.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <vector>

namespace {

std::mutex mutex;
// the creatures with an amount of their own, kept in a file
DeathXpRule::Table own;
bool loaded = false;
// by the index of the kind, asking the game for it every frame is not free
std::map<int, int> kindAmounts;
// the amount chosen for the whole kind, -1 when there is none
std::map<int, int> kindChoices;
const int maxAmount = DeathXpRule::maxAmount;
uintptr_t gameRound = 0;

unsigned long long Uid(const CThing *thing) {
  unsigned long long uid;
  memcpy(&uid, reinterpret_cast<const char *>(thing) + 0x18, sizeof(uid));
  return uid;
}

std::string FilePath() { return GetModDir() + "death_xp.txt"; }

// call with the mutex taken
void Load() {
  if (loaded)
    return;
  loaded = true;
  std::ifstream file(FilePath(), std::ios::binary);
  if (!file)
    return;
  std::stringstream text;
  text << file.rdbuf();
  own = DeathXpRule::Parse(text.str());
}

void Save() {
  const std::string text = DeathXpRule::Serialize(own);
  std::ofstream file(FilePath(), std::ios::binary | std::ios::trunc);
  if (!file || !file.write(text.data(), text.size()))
    LogWarning("Cannot save the experience of creatures");
}

// the creature's own amount, or the one of its group
bool Own(const CThing *creature, int &amount) {
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    const DeathXpRule::Entry *entry = DeathXpRule::Find(own, Uid(creature), creature->GetDefIndex());
    if (entry) {
      amount = entry->amount;
      return true;
    }
  }
  const int grouped = NpcGroups::Xp(Uid(creature), creature->GetDefIndex());
  if (grouped < 0)
    return false;
  amount = grouped;
  return true;
}

int __cdecl DeathAmount(CThing *creature, int amount) {
  if (!Own(creature, amount)) {
    const int chosen = DeathExperience::KindOverride(creature);
    if (chosen >= 0)
      amount = chosen;
  }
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

std::string KindName(CThing *creature) {
  const CDefString def = creature->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, def.tablePos);
  const char *name = buffer.unk ? buffer.GetStringData() : nullptr;
  return name ? name : "";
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
  const int chosen = KindOverride(creature);
  return chosen >= 0 ? chosen : KindAmount(creature);
}

int DeathExperience::KindAmount(CThing *creature) {
  if (!Supported())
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
  amount = DeathXpRule::Clamp(amount);
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    if (!DeathXpRule::Set(own, Uid(creature), creature->GetDefIndex(), amount, creature->LeavesExperienceOrbs()))
      return;
    Save();
  }
  WorldActions::QueueOnThing(creature, [amount](CWorld *, CThing *creature) {
    Install();
    creature->SetLeavesExperienceOrbs(amount > 0);
  });
}

bool DeathExperience::Changed(CThing *creature) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  return DeathXpRule::Find(own, Uid(creature), creature->GetDefIndex()) != nullptr;
}

void DeathExperience::Reset(CThing *creature) {
  if (!Supported())
    return;
  bool wasOrbs;
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    const DeathXpRule::Entry *entry = DeathXpRule::Find(own, Uid(creature), creature->GetDefIndex());
    if (!entry)
      return;
    wasOrbs = entry->wasOrbs;
    DeathXpRule::Remove(own, Uid(creature), creature->GetDefIndex());
    Save();
  }
  WorldActions::QueueOnThing(creature, [wasOrbs](CWorld *, CThing *creature) {
    creature->SetLeavesExperienceOrbs(wasOrbs);
  });
}

void DeathExperience::Update(CWorld *wrld) {
  static DWORD last = 0;
  if (!wrld || !Supported())
    return;
  if (wrld->isLoadRegion() || wrld->isLoadSave()) {
    // the creatures are made again, their orbs come back at once
    last = 0;
    return;
  }
  bool any;
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    any = !own.empty();
  }
  const std::vector<NpcGroupRule::Member> left = NpcGroups::TakeReleased();
  if (!any && left.empty() && !NpcGroups::AnyXp())
    return;
  if (left.empty() && GetTickCount() - last < 500)
    return;
  last = GetTickCount();

  // the orbs flag is of the thing, the game gives it from the kind of the creature
  static std::vector<CThing *> creatures;
  GetRegionThings(1, creatures);
  for (CThing *creature : creatures) {
    if (creature == Game::Hero())
      continue;
    int amount;
    if (Own(creature, amount)) {
      if (creature->LeavesExperienceOrbs() != (amount > 0))
        creature->SetLeavesExperienceOrbs(amount > 0);
      continue;
    }
    // it has lost the group's amount, the orbs are as they were
    for (const NpcGroupRule::Member &member : left)
      if (member.uid == Uid(creature) && member.def == creature->GetDefIndex())
        creature->SetLeavesExperienceOrbs(member.wasOrbs);
  }
}
int DeathExperience::KindOverride(CThing *creature) {
  const int kind = creature->GetDefIndex();
  std::lock_guard<std::mutex> lock(mutex);
  const auto found = kindChoices.find(kind);
  if (found != kindChoices.end())
    return found->second;

  int value = -1;
  const std::string name = KindName(creature);
  if (!name.empty()) {
    CIniReader user((char *)MOD_USER_INI);
    const int saved = user.ReadInteger("DeathExperience", name.c_str(), -1);
    if (saved >= 0 && saved <= maxAmount)
      value = saved;
  }
  return kindChoices[kind] = value;
}

void DeathExperience::SetKindOverride(CThing *creature, int amount) {
  if (!Supported())
    return;
  const int value = amount < 0 ? -1 : (std::min)(amount, maxAmount);
  {
    std::lock_guard<std::mutex> lock(mutex);
    kindChoices[creature->GetDefIndex()] = value;
  }
  Install();
}

void DeathExperience::SaveKindOverride(CThing *creature) {
  const std::string name = KindName(creature);
  if (name.empty())
    return;
  const int value = KindOverride(creature);
  CIniReader user((char *)MOD_USER_INI);
  user.WriteInteger("DeathExperience", name.c_str(), value);
  LogInfo("Experience of %s: %d", name.c_str(), value);
}

void DeathExperience::Start() {
  if (Supported())
    Install();
}
