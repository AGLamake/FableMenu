#pragma once
#include <cmath>

// What the number fields of the menu let through to the game
namespace InputLimits {

// Puts the typed number into value, moved to the nearest bound if it is past one.
// False, and value is left alone, for nan and infinity
inline bool Accept(float typed, float min, float max, float &value) {
  if (!std::isfinite(typed))
    return false;
  value = typed < min ? min : typed > max ? max : typed;
  return true;
}

inline int Clamp(int typed, int min, int max) {
  return typed < min ? min : typed > max ? max : typed;
}

const float maxHealth = 1000000.0f;
const int maxWill = 1000000;
const int maxGold = 100000000;
const int maxExperience = 100000000;
// each one is created in the same world update
const int maxSpawned = 100;

} // namespace InputLimits
