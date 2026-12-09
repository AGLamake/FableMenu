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
// Whether Write also turns it, some things can only be moved
bool CanRotate(CThing *thing);
// Sphere around the thing's physics
bool Bounds(CThing *thing, CVector &center, float &radius);
// Physics kind of the thing, for the log
void LogPhysics(CThing *thing);
// Puts the thing there at once, the way the game resets a thing it places:
// no sliding from the old place. False if the physics is of a kind we do
// not know or this Fable.exe differs
bool Write(CThing *thing, const State &state);
// Whether the map under this point is loaded, so a thing put there has ground
bool MapLoadedAt(const CVector &position);
// Moves the thing, keeping its orientation, with Write. Only to a loaded map;
// False if it was not moved
bool MoveTo(CThing *thing, const CVector &position);

} // namespace ThingTransform
