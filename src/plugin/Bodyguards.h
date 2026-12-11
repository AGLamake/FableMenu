#pragma once

class CWorld;
class CThing;

// Any creature in the hero's company: it follows the hero, goes to other
// regions too, and the hero's enemies are its enemies.
namespace Bodyguards {

// false for the hero and things that are not creatures
bool Can(CThing *thing);
// also true for followers the game has given to the hero, and for bodyguards left behind
bool Is(CThing *thing);
// its script may be in charge of it
bool HasScript(CThing *thing);

// these two only from the world update
bool Add(CThing *creature);
void Dismiss(CThing *creature);

// after a save is loaded the bodyguards get their brains back
void Update(CWorld *wrld);

} // namespace Bodyguards
