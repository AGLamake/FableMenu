#pragma once
#include "DoorLockRule.h"

class CWorld;
class CThing;

// Locks on the doors of buildings. The villages lock and unlock them by the
// time of day, a building set from the menu is taken off that schedule.
namespace DoorLocks {

struct State {
  DoorLockRule::Reason reason = DoorLockRule::noDoors;
  bool locked = false;
  // set from the menu, locked is what was asked for
  bool held = false;
};

State Read(CThing *building);

// these two only from the world update
void Set(CThing *building, bool locked);
// back to how it was and to the village's schedule
void Release(CThing *building);

// keeps what was set over the time of day and other regions, until a load
void Update(CWorld *wrld);

} // namespace DoorLocks
