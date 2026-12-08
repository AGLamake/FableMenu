#pragma once
#include "WeaponChoiceList.h"

class CThing;
class CWorld;

// The game draws the weapons written in a creature's kind, making new ones if
// the creature has none, so a weapon added to it is never used on its own.
namespace NpcWeapons {

// false if this Fable.exe differs
bool Available();
WeaponChoice::Own Own(CThing *creature);
// zeros when the creature draws its own
WeaponChoice::Choice Get(CThing *creature);
bool Set(CThing *creature, bool ranged, int weapon);
void Reset(CThing *creature);

void Update(CWorld *wrld);

} // namespace NpcWeapons
