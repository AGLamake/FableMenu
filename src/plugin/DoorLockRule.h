#pragma once

// What the menu may do with the doors of a building
namespace DoorLockRule {

struct Building {
  // the ones that can be locked, and how many of them are wanted open
  int doors = 0;
  int open = 0;
  bool scripted = false;
  bool forcedOpen = false;
  // the village leaves its doors alone
  bool offSchedule = false;
};

enum Reason { can, noDoors, script, game };

// held is one whose doors the menu has taken over
inline Reason Check(const Building &building, bool held) {
  if (!building.doors)
    return noDoors;
  if (building.scripted)
    return script;
  if (building.forcedOpen || (building.offSchedule && !held))
    return game;
  return can;
}

inline bool Locked(const Building &building) { return building.doors && !building.open; }

// a held building that is not as it was asked to be
inline bool Behind(const Building &building, bool locked) {
  return !building.offSchedule || (locked ? building.open > 0 : building.open < building.doors);
}

} // namespace DoorLockRule
