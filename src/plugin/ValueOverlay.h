#pragma once

class CWorld;

// Values the player picked, in a corner of the screen while the menu is closed
namespace ValueOverlay {

// reads the values, on the game thread; nothing is done while none is picked
void Update(CWorld *wrld);
void Draw();

} // namespace ValueOverlay
