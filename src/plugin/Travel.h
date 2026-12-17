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

struct Portal {
  float x, y; // where the gate stands in the world
  const char *key;
  const char *name;
};

extern const Portal portals[];
extern const int numPortals;

// -1 while the gate has not been found, else whether it is active
int PortalState(int portal);
// both have to run from the world update
void ScanPortals(CWorld *wrld);
void SetPortal(CWorld *wrld, int portal, bool open);

bool Request(Action action);
bool Busy();

// -1 until the first run
int OpenedTeleporters();
int TotalTeleporters();
// followers found by the last gathering, -1 before it
int Followers();

bool HasPreviousRecall();
bool HasMarker();
// where the map marker stands, false without one; from the world update
bool MarkerPosition(float (&position)[3]);
bool MarkerFailed();

void Update(CWorld *wrld);

} // namespace Travel
