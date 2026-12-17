#pragma once

class CThing;
class CWorld;

// The experience a creature leaves when it dies. The game takes it from the
// kind of the creature, here one can be given its own, for one creature or for
// the whole kind. A creature is kept in FableMenu\death_xp.txt by its uid and kind.
namespace DeathExperience {

bool Supported();
// what this creature would leave
int Amount(CThing *creature);
void Set(CThing *creature, int amount);
// what the game gives for its kind
int KindAmount(CThing *creature);
// the amount chosen for the whole kind of this creature, -1 when there is none.
// Kept in user.ini
int KindOverride(CThing *creature);
void SetKindOverride(CThing *creature, int amount);
void SaveKindOverride(CThing *creature);
// hooks the game so a saved choice works from the start
void Start();
// the amount of this very creature is chosen
bool Changed(CThing *creature);
// the creature leaves what its kind gives again
void Reset(CThing *creature);
// from the world update: gives the chosen amounts to the creatures made again
void Update(CWorld *wrld);

} // namespace DeathExperience
