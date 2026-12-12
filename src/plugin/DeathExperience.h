#pragma once

class CThing;

// The experience a creature leaves when it dies. The game takes it from the
// kind of the creature, here one can be given its own.
namespace DeathExperience {

bool Supported();
// what this creature would leave
int Amount(CThing *creature);
void Set(CThing *creature, int amount);
// a save or an area is loading, the creatures are made again
void Forget();

} // namespace DeathExperience
