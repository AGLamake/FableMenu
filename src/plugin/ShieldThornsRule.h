#pragma once
#include <cmath>

// Damage taken by the hero's shield that goes back to whoever hit it
namespace ShieldThornsRule {

constexpr int minPercent = 10;
constexpr int maxPercent = 200;
constexpr int defaultPercent = 50;

inline int Percent(int percent) {
  return percent < minPercent ? minPercent : percent > maxPercent ? maxPercent : percent;
}

// The game gives the shield the damage as a loss of health, below zero.
// What the attacker loses, the same way; 0 when there is nothing to give back.
inline float Loss(float taken, int percent) {
  if (!std::isfinite(taken) || taken >= 0)
    return 0;
  return taken * Percent(percent) / 100.0f;
}

} // namespace ShieldThornsRule
