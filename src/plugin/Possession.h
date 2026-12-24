#pragma once

class CCamera;
class CThing;
class CWorld;

// The camera follows a creature; a key then lets the player play it: its brain is
// left out and the keys and the mouse drive its body, the hero stays where it stood.
// Nothing of this is saved.
namespace Possession {

bool Can(CThing *thing);
bool Is(CThing *thing);
// the keys drive it, not only the camera follows
bool Driving(CThing *thing);
bool Active();

// these two only from the world update
void Take(CThing *creature);
void Release();

// gives the hero back if the creature dies or goes, and when a load starts
void Update(CWorld *wrld);

// around the game's update of its camera
void Restore(CCamera *camera);
void Place(CCamera *camera);

} // namespace Possession
