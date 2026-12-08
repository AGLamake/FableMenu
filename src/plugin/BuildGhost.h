#pragma once
#include <string>
#include "ThingTransform.h"

// The preview of a thing being placed. It is a real thing of the game, kept
// out of the savegame and thrown away; placing creates a fresh one
namespace BuildGhost {

// Removes the previous preview. False if the game cannot create the thing
// or this Fable.exe differs
bool Start(const std::string &name, bool creature, const CVector &position);
// A thing to look at: not saved, a creature stands still. The caller removes
// it; null on failure
CThing *Throwaway(const std::string &name, bool creature, const CVector &position);
// The preview, or null
CThing *Thing();
bool IsCreature();
void Cancel();
// Removes the preview and creates the thing in that state; null on failure
CThing *Place(const ThingTransform::State &state);
// A thing by name that the savegame does not keep; null on failure
CThing *Spawn(const std::string &name, bool creature, const ThingTransform::State &state);
// The world is gone, nothing left to remove
void Forget();

} // namespace BuildGhost
