#pragma once

class CCamera;
class CWorld;

// A trial of the view from the hero's eyes, for developers: the game's camera
// moved to the hero's head
namespace FirstPerson {

extern bool headCamera;
extern float ahead, above;

// around the game's update of its camera
void Restore(CCamera *camera);
void Place(CCamera *camera);
// a loaded save starts with the game's camera
void Update(CWorld *wrld);

} // namespace FirstPerson
