#pragma once

class CWorld;

// Saving on demand, beds and cutscene skipping. The menu only queues an
// action; it runs from the world update.
namespace GameFlow {

enum class SaveBlock {
  None,
  Loading,
  NoHero,
  Disabled,    // a quest or script has saving turned off
  Cutscene,
  Enemies,
  OtherSaveMode, // quest regions switch saves elsewhere
};

enum class Action {
  None,
  Save,
  CheckPoint,
  OpenBeds,
};

bool Request(Action action);
bool Busy();

// as the menu last saw it, kept up to date only while it is open
SaveBlock SaveBlocked();
// asks the game, from the game thread
SaveBlock CheckSave(CWorld *wrld);
// -1 until the first save, then 0 or 1
int LastSaveResult();
SaveBlock LastSaveBlock();

// -1 until the first run
int OpenedBeds();
int TotalBeds();

bool SkipCutscenes();
void SetSkipCutscenes(bool skip);

// Called on the game thread right before the game writes any save, manual or
// automatic, so temporary things can leave the world first. Returns false if
// the save hook is not available for this Fable.exe.
bool WatchSaves(void (*beforeSave)());

void Update(CWorld *wrld, bool menuOpen);

} // namespace GameFlow
