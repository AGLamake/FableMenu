#pragma once

class CThing;

// Worn clothing that is not drawn: the hero keeps it on, so protection and
// attractiveness stay, and the body under it shows. The saves are not touched.
namespace WornHide {

// head, torso, hands, legs, feet: WornHideRule::Part
const int parts = 5;

// false if this Fable.exe differs
bool Available();
bool Hidden(int part);
// false if the game code can't be hooked
bool Set(int part, bool hide);

// Everything worn and the hair, while the hero is shown with another body.
// false if the game code can't be hooked
bool HideAll(bool hide);

// From the world update; null hero while the game loads.
void Update(CThing *hero, bool loading);

} // namespace WornHide
