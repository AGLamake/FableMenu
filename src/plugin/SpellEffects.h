#pragma once

// Particle effects of the hero's abilities shown as other effects: lightning
// beams, hand glows, cast and hit effects. Only the look changes, damage and
// the ability stay the same. Kept in memory until the game is closed.
namespace SpellEffects {

// false when the game code does not match this Fable.exe
bool Install();
bool Installed();

// an effect created by the abilities since the hook was installed, 0 when empty
int Recent(int index);
int RecentCount();
void ClearRecent();

// to == from or to <= 0 brings the effect back; false when the table is full
bool Swap(int from, int to);
int SwapCount();
bool GetSwap(int index, int &from, int &to);
int SwapSlots();
void ClearSwaps();

} // namespace SpellEffects
