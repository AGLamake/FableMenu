#include "NpcWeapons.h"

#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <mutex>

namespace NpcWeapons {
namespace {

WeaponChoice::List list;
std::mutex mutex;

// CThing keeps its creature definition at +0xE0
const unsigned char *Kind(const CThing *creature) {
  return *reinterpret_cast<const unsigned char *const *>(
      reinterpret_cast<const unsigned char *>(creature) + 0xE0);
}

// every unsheathe of a creature's weapon ends up here
using UnsheatheWeapon = void(__thiscall *)(CThing *, long, bool);
UnsheatheWeapon original = nullptr;

void __fastcall Unsheathe(CThing *creature, void *, long weapon, bool rightHand) {
  {
    std::lock_guard<std::mutex> lock(mutex);
    weapon = list.Replace(creature, Kind(creature), weapon, Own(creature));
  }
  original(creature, weapon, rightHand);
}

bool InstallHook() {
  static bool failed = false;
  if (original)
    return true;
  if (failed)
    return false;
  auto *entry = reinterpret_cast<void *>(0x6648D0);
  if (MH_CreateHook(entry, reinterpret_cast<void *>(&Unsheathe), reinterpret_cast<void **>(&original)) != MH_OK) {
    failed = true;
  } else if (MH_EnableHook(entry) != MH_OK) {
    MH_RemoveHook(entry);
    original = nullptr;
    failed = true;
  }
  if (failed)
    LogWarning("Unable to hook the weapon unsheathing");
  return !failed;
}

} // namespace

bool Available() {
  // the function itself and its callers reading the weapons from the definition
  static const bool matches =
      Memory::MemEquals(0x6648D0, {0x51, 0x55, 0x8B, 0x6C, 0x24, 0x0C, 0x85, 0xED}) &&
      Memory::MemEquals(0x6649E1, {0x8B, 0x8E, 0xE0, 0x00, 0x00, 0x00, 0x8B, 0x91, 0xD8, 0x00, 0x00, 0x00}) &&
      Memory::MemEquals(0x664A31, {0x8B, 0x8E, 0xE0, 0x00, 0x00, 0x00, 0x8B, 0x91, 0xE0, 0x00, 0x00, 0x00});
  return matches;
}

WeaponChoice::Own Own(CThing *creature) {
  const unsigned char *kind = Kind(creature);
  if (!kind)
    return {0, 0};
  return {*reinterpret_cast<const int *>(kind + 0xD8), *reinterpret_cast<const int *>(kind + 0xE0)};
}

WeaponChoice::Choice Get(CThing *creature) {
  std::lock_guard<std::mutex> lock(mutex);
  const WeaponChoice::Choice *choice = list.Find(creature, Kind(creature));
  return choice ? *choice : WeaponChoice::Choice();
}

bool Set(CThing *creature, bool ranged, int weapon) {
  if (!Available() || weapon <= 0 || !InstallHook())
    return false;
  std::lock_guard<std::mutex> lock(mutex);
  list.Set(creature, Kind(creature), ranged, weapon);
  return true;
}

void Reset(CThing *creature) {
  std::lock_guard<std::mutex> lock(mutex);
  list.Remove(creature);
}

void Update(CWorld *wrld) {
  // the creatures are gone with their area
  if (!wrld || wrld->isLoadRegion() || wrld->isLoadSave()) {
    std::lock_guard<std::mutex> lock(mutex);
    list.Clear();
  }
}

} // namespace NpcWeapons
