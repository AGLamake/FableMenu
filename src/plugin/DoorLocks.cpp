#include "DoorLocks.h"
#include "../fable/Pointer.h"
#include "../utils/MemoryMgr.h"
#include "menu/MenuCommon.h"
#include <map>

namespace DoorLocks {
namespace {

constexpr uintptr_t lockAllDoors = 0x82DB00;
constexpr uintptr_t isLockableByOwner = 0x730610;
constexpr uintptr_t isUnderScript = 0x4C7E90;
constexpr uintptr_t buildingOnCreate = 0x82D6F0;
constexpr int thingUid = 0x18;
constexpr int thingState = 0x91;
constexpr unsigned char destroyedBit = 0x01;
// the list of what a building owns, its doors among it
constexpr int ownedList = 0xC;

struct Node {
  Node *next;
  Node *prev;
  CIntelligentPointer thing;
};

struct Hold {
  bool locked;
  bool wasLocked;
};
std::map<unsigned __int64, Hold> holds;

bool CodeMatches() {
  static const bool matches =
      Memory::MemEquals(lockAllDoors, {0x83, 0xec, 0x10, 0x57, 0x8b, 0xf9, 0xf6, 0x47}) &&
      Memory::MemEquals(isLockableByOwner, {0x8b, 0x41, 0x20, 0x85, 0xc0, 0x74, 0x0d, 0x8a}) &&
      Memory::MemEquals(isUnderScript, {0x83, 0xec, 0x14, 0xa1, 0xfc, 0x89, 0x3b, 0x01}) &&
      Memory::MemEquals(buildingOnCreate, {0x51, 0x53, 0x56, 0x8b, 0xf1, 0x0f, 0xb7, 0x8e});
  return matches;
}

unsigned __int64 Uid(CThing *thing) {
  return *reinterpret_cast<unsigned __int64 *>(reinterpret_cast<char *>(thing) + thingUid);
}

bool Scripted(CThing *thing) { return CallMethodAndReturn<bool, isUnderScript, CThing *>(thing); }

DoorLockRule::Building Look(CThing *building) {
  DoorLockRule::Building seen;
  if (!building || !CodeMatches() || !building->IsBuilding() || !building->HasTC(TCI_THING_OWNER))
    return seen;
  seen.scripted = Scripted(building);
  seen.forcedOpen = building->IsForcedOpen();
  seen.offSchedule = building->GetOverrideAutomaticLocking();

  char *owner = reinterpret_cast<char *>(building->GetTC(TCI_THING_OWNER));
  Node *head = *reinterpret_cast<Node **>(owner + ownedList);
  for (Node *node = head->next; node != head; node = node->next) {
    CThing *thing = *node->thing;
    if (!thing || (reinterpret_cast<unsigned char *>(thing)[thingState] & destroyedBit) ||
        !thing->HasTC(TCI_DOOR))
      continue;
    CTCDoor *door = reinterpret_cast<CTCDoor *>(thing->GetTC(TCI_DOOR));
    if (!door->IsLockableByOwner() || !door->IsScriptTriggered())
      continue;
    seen.scripted = seen.scripted || Scripted(thing);
    ++seen.doors;
    if (door->WantsOpen())
      ++seen.open;
  }
  return seen;
}

void Apply(CThing *building, bool locked) {
  building->SetOverrideAutomaticLocking(true);
  // the game leaves open a door that would close on somebody
  building->LockAllDoors(locked, true);
}

} // namespace

State Read(CThing *building) {
  const DoorLockRule::Building seen = Look(building);
  State state;
  if (!seen.doors)
    return state;
  const auto hold = holds.find(Uid(building));
  state.held = hold != holds.end();
  state.reason = DoorLockRule::Check(seen, state.held);
  state.locked = state.held && state.reason == DoorLockRule::can ? hold->second.locked
                                                               : DoorLockRule::Locked(seen);
  return state;
}

void Set(CThing *building, bool locked) {
  const State state = Read(building);
  if (state.reason != DoorLockRule::can)
    return;
  const bool was = DoorLockRule::Locked(Look(building));
  holds.emplace(Uid(building), Hold{locked, was}).first->second.locked = locked;
  Apply(building, locked);
  LogInfo("Doors of a building %s from the menu", locked ? "locked" : "opened");
}

void Release(CThing *building) {
  if (!Look(building).doors)
    return;
  const auto hold = holds.find(Uid(building));
  if (hold == holds.end())
    return;
  building->SetOverrideAutomaticLocking(false);
  building->LockAllDoors(hold->second.wasLocked, true);
  holds.erase(hold);
}

void Update(CWorld *wrld) {
  static DWORD last = 0;
  if (!wrld || wrld->isLoadSave()) {
    // another save has its own doors
    holds.clear();
    return;
  }
  if (holds.empty() || wrld->isLoadRegion() || GetTickCount() - last < 500)
    return;
  last = GetTickCount();

  static std::vector<CThing *> buildings;
  GetRegionThings(3, buildings);
  for (CThing *building : buildings) {
    if (!building->IsBuilding())
      continue;
    const auto hold = holds.find(Uid(building));
    if (hold == holds.end())
      continue;
    const DoorLockRule::Building seen = Look(building);
    const DoorLockRule::Reason reason = DoorLockRule::Check(seen, true);
    if (reason == DoorLockRule::script) {
      // a quest has taken the house, its doors are the script's now
      building->SetOverrideAutomaticLocking(false);
      holds.erase(hold);
    } else if (reason == DoorLockRule::can && DoorLockRule::Behind(seen, hold->second.locked)) {
      Apply(building, hold->second.locked);
    }
  }
}

} // namespace DoorLocks
