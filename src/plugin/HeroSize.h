#pragma once

class CThing;

// Size of the hero and of the hero's weapons, on top of what the game sets:
// the berserk spell still makes the hero grow. Only the looks change.
// Kept in user.ini.
namespace HeroSize {

const float minSize = 0.1f;
const float maxSize = 10.0f;

// false if the game code doesn't match
bool Available();

// 1 is the game's own size
float Hero();
float Weapon();
void SetHero(float size);
void SetWeapon(float size);
// the size of the body the hero is shown with, on top of the chosen one; not kept
void SetBody(float size);
// to user.ini
void Save();

void Update(CThing *hero, bool loading);

} // namespace HeroSize
