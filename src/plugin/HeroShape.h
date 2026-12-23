#pragma once

class CThing;

// The bone morphs a creature's definition gives its body, put on the hero while
// he is shown with that body.
namespace HeroShape {

// model is the mesh the hero is drawn with, 0 for his own
void Update(CThing *hero, unsigned int model);

bool Enabled();
void SetEnabled(bool on);

} // namespace HeroShape
