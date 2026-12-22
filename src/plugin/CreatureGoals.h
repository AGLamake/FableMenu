#pragma once
#include <string>

class CThing;
class CWorld;

// What a creature is doing and where it is going, read from the game and drawn
// over the world while the card of the creature asks for it
namespace CreatureGoals {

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
};

bool Watching(CThing *thing);
void Watch(CThing *thing, bool on);
// the last reading of a watched creature
Goals Latest(CThing *thing);
// the words for what the game calls it, in the language of the menu
std::string Title(const char *kind, const std::string &core);

// in the update of the world: reads the watched creatures
void Update(CWorld *wrld);
// the lines to the destinations, over the world
void Draw();

} // namespace CreatureGoals
