#pragma once
#include "MenuFunction.h"

// What the player changed from the menu, and putting it back. Only toggles,
// numbers and sliders; the value before the first change is kept until a save
// is loaded.

namespace Changes {

// Call right before the menu sets the function
void Remember(const MenuFunction &fn);
// Whether the function is not as it was before the menu changed it
bool Differs(const MenuFunction &fn);
// Puts the value back as it was; nothing if it cannot be done now
void Revert(const MenuFunction &fn);

} // namespace Changes

void ToggleChangesWindow();
void DrawChangesWindow();
