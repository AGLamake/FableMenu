#pragma once
#include "GoalText.h"
#include <string>
#include <vector>

class CThing;
class CWorld;

// What a creature is doing and where it is going, read from the game and drawn
// over the world while the card of the creature asks for it
namespace CreatureGoals {

// which of the lists a name of a class is in
enum class Kind { Activity, Action, Mode };

// a doing the mind of the creature can take up: a state group of its brain
struct Group {
  // the priority, which the brain keeps the groups by
  int key = 0;
  std::string core;
  bool enabled = true;
  bool active = false;
};

struct Goals {
  bool valid = false;
  // the class names of the game, cut down (GoalText::CoreName); empty when unknown
  std::string activity, action, mode, task;
  // walking now
  bool moving = false;
  // the point it walks to, until it is there
  bool hasDestination = false;
  float destination[3] = {};
  float position[3] = {};
  // the distance to the destination
  float distance = 0;
  // by priority, the highest first
  std::vector<Group> groups;
  // the corners of the route still ahead, from the creature; empty without a route
  std::vector<GoalText::Spot> way;
};

bool Watching(CThing *thing);
void Watch(CThing *thing, bool on);
// the last reading of a watched creature
Goals Latest(CThing *thing);
// the words for what the game calls it, in the language of the menu
std::string Title(Kind kind, const std::string &core);

// switches a doing of the brain, in the update of the world; the creature may have changed its brain since
void SetGroupEnabled(CThing *creature, int key, const std::string &core, bool enabled);
// shows the switch turned before the world gets to it
void ShowGroupEnabled(CThing *creature, int key, const std::string &core, bool enabled);

// true when the creature has what the code of the doing (Doings::Doing::core) relies on
bool CanTakeUp(CThing *creature, const std::string &core);
// gives the brain one more doing, in the update of the world. It stays until the
// creature gets another brain or is loaded again
bool AddGroup(CThing *creature, const std::string &core);

// in the update of the world: reads the watched creatures
void Update(CWorld *wrld);
// the lines to the destinations, over the world
void Draw();

} // namespace CreatureGoals
