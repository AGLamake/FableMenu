#pragma once

class CThing;

// How many keys a chest asks for. The game takes the number from the
// definition of the chest, here it can be changed for every chest of one kind
// or for a single one, and the changes are kept in the user settings.
namespace ChestKeys {

void Install();
// the number the game itself has, 0 if this chest is not locked by keys
int Original(CThing *chest);
// -1 if not changed
int OfKind(CThing *chest);
int Own(CThing *chest);
// -1 takes the change away
void SetKind(CThing *chest, int count);
void SetOwn(CThing *chest, int count);

} // namespace ChestKeys
