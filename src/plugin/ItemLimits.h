#pragma once

// Raises the number of items of one kind the hero can carry
namespace ItemLimits {

// Hooks the game, once. Done even with the limits left as they are: the game
// cuts a stack that is already above its limit when one more item is added.
bool Install();

bool Raised();
// how many of the item the hero may carry now, 0 if the hooks are not in
int Carried(int item);
// returns false if the game code doesn't match
bool Set(bool raise);

} // namespace ItemLimits
