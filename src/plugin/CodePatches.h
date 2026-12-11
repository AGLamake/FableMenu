#pragma once

// Byte patches of the game code behind the menu toggles. Each one is checked
// against the bytes it expects the first time it is used and written only when
// its value changes. On a Fable.exe that doesn't match, the patch stays off.
namespace CodePatches {

enum Id {
  CameraFov,
  FreezeTime,
  NoBodyguardsLimit,
  ForceLoadRegion,
  NoSlotsLimit,
  LandFishing,
  NoRegionBounds,
  NoCreatureDecay,
  HideAutoSave,
  KeepSummon,
  RushNoTarget,
  DropSheathed,
  TakeStockItems,
  ReinitCharacter,
  // one at a time, they share the same code
  WalkMovement,
  JogMovement,
  RunMovement,
  Count
};

// True when the code is the one the patch was made for
bool Available(Id id);

// Turns the patch on or off. Returns false, and writes nothing, if the code
// doesn't match.
bool Set(Id id, bool on);

} // namespace CodePatches
