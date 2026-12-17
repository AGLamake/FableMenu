#pragma once
#include <cmath>

// How much of the hero's scars is seen, percent of the game's own strength
namespace ScarRule {

constexpr int minPercent = 0;
constexpr int maxPercent = 200;
constexpr int gamePercent = 100;

inline int Percent(int percent) {
  return percent < minPercent ? minPercent : percent > maxPercent ? maxPercent : percent;
}

// The game makes the alpha of the scar decal out of this, 0 to 1.
inline float Strength(float strength, int percent) {
  if (percent == gamePercent || !std::isfinite(strength))
    return strength;
  const float scaled = strength * Percent(percent) / 100.0f;
  return scaled < 0.0f ? 0.0f : scaled > 1.0f ? 1.0f : scaled;
}

} // namespace ScarRule
