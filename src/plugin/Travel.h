#pragma once

class CWorld;

// Teleporters, guild seal recall point, followers and a map marker. The menu
// only queues an action; it runs from the world update.
namespace Travel {

enum class Action {
  None,
  OpenTeleporters,
  SetRecallHere,
  RestoreRecall,
  GatherFollowers,
  PlaceMarker,
  RemoveMarker,
  GoToMarker,
};

bool Request(Action action);
bool Busy();

// -1 until the first run
int OpenedTeleporters();
int TotalTeleporters();
// followers found by the last gathering, -1 before it
int Followers();

bool HasPreviousRecall();
bool HasMarker();
bool MarkerFailed();

void Update(CWorld *wrld);

} // namespace Travel
