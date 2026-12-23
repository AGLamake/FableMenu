#pragma once

class CThing;

// The animations of the creature a body model belongs to, played by the hero
// while he is shown with that body. His face animations never fit another head,
// so those give way to the creature's with any such body.
namespace ModelAnims {

// model is the mesh the hero is drawn with, 0 for his own
void Update(CThing *hero, unsigned int model);

bool Enabled();
void SetEnabled(bool on);

} // namespace ModelAnims
