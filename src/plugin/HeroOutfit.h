#pragma once

class CThing;

namespace HeroOutfit {

// false if this Fable.exe differs
bool Available();
// Puts on those of the pieces the hero owns, instead of what he wears now.
// To be called from the world update.
void Wear(CThing *hero, const char *const *pieces, int count);

} // namespace HeroOutfit
