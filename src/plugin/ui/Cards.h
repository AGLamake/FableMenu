#pragma once

class CThing;

// The cards of chosen creatures, items and buildings, drawn with the menu
namespace Cards {

// opens the card of a thing of the region, an open one is raised
void Open(CThing *thing, int type);
void Draw();
// a save or another game is loading, its things are other ones
void Forget();

} // namespace Cards
