#pragma once

class CWorld;

// The return point: the hero and the world as they were, put back without
// loading a save. The menu only queues; the work is done in the world update.
// The point is kept until the game is closed.
namespace HeroSnapshot {

enum class Result {
  None,
  Taken,
  Restored,
  Moving,      // the hero is on the way, maybe through a region load
  Unavailable, // no hero, he is dead or a region is loading
  Cutscene,
  NotMoved,    // everything but the place is back
};

struct Info {
  bool taken = false;
  float time = 0.0f; // of day, 0 to 1
  int health = 0, gold = 0;
};

void RequestTake();
void RequestRestore();
bool Busy();
Info Point();
Result LastResult();

void Update(CWorld *wrld);

} // namespace HeroSnapshot
