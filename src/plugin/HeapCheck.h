#pragma once

// Temporary: finds the moment a heap of the game gets damaged and the block
// before the damage. Stops after the first find.
namespace HeapCheck {
void Now(const char *where);
// a full dump next to the log when the game crashes
void Watch();
// from the world update, a few times a second
void Sometimes(const char *where);
} // namespace HeapCheck
