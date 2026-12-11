#pragma once

class CThing;

// Multiplies the damage of the hero's hits and shots with one weapon. The game
// makes the thing of a weapon anew from its definition, so the weapon is known
// by the definition; the same weapon of anyone else is left alone.
// Kept in user.ini.
namespace WeaponDamage {

const float maxMultiplier = 100.0f;

// hooks the game, once; false if the game code doesn't match
bool Install();

// 1 is the game's own damage
float Get(CThing *weapon);
void Set(CThing *weapon, float multiplier);
// to user.ini
void Save(CThing *weapon);

} // namespace WeaponDamage
