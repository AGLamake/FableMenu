#pragma once

// The shield hurts the attacker: a share of the damage it takes goes back to
// them. Only the hero's shield, and never to the hero or to those on their side.
namespace ShieldThorns {

// false when the game code does not match this Fable.exe
bool Available();
bool Enabled();
void Set(bool on);
// Game thread: the game code is changed there, the first time the mode is on
void Update();

} // namespace ShieldThorns
