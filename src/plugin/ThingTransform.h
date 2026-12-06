#pragma once
#include "../fable/FCore.h"

class CThing;

// Position and orientation of a thing through its physics component
namespace ThingTransform {

struct State {
  CVector position;
  RHSet orientation;
};

bool Read(CThing *thing, State &state);
// Whether Write can place this thing
bool CanWrite(CThing *thing);
// Puts the thing there at once, the way the game resets a thing it places:
// no sliding from the old place. False if the physics is of a kind we do
// not know or this Fable.exe differs
bool Write(CThing *thing, const State &state);

} // namespace ThingTransform
