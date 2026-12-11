#pragma once
#include <string>

class CThing;
class CWorld;

// The model of a creature standing in front of the hero or of an item hanging
// in front of the camera while the menu asks for it
namespace HeroPreview {

// Call every frame while it should be seen; an empty or unsafe name shows nothing
void Show(const std::string &name, bool creature);
// Once per world update; world is null outside the game
void Update(CWorld *world, bool menuOpen);
// The preview thing, or null
CThing *Thing();

} // namespace HeroPreview
