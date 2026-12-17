#pragma once

// Quests change the hero's hair and take his clothes through the script
// interface; these calls can be left out.
namespace LookGuard {

// false if this Fable.exe differs
bool Available();
bool HairKept();
// false if the game code can't be hooked
bool KeepHair(bool on);
bool ClothesKept();
bool KeepClothes(bool on);

} // namespace LookGuard
