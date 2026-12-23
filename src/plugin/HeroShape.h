#pragma once

class CThing;

// The bone morphs a creature's definition gives its body, put on the hero while
// he is shown with that body.
namespace HeroShape {

// model is the mesh the hero is drawn with, 0 for his own
void Update(CThing *hero, unsigned int model);

// the definition of the creature the body model belongs to, or null; released by
// the caller, as any definition
unsigned char *Creature(unsigned int model);
void Release(unsigned char *def);

bool Enabled();
void SetEnabled(bool on);

// how much bigger than the hero the game draws the creature of the model. A beast
// always has its size, a person only with the figure turned on.
float Size(CThing *hero, unsigned int model);

// the eye mesh of the creature the body model belongs to, 0 for the hero's own
unsigned int Eyes(unsigned int model);
bool EyesEnabled();
void SetEyesEnabled(bool on);

} // namespace HeroShape
