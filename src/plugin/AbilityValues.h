#pragma once
#include <cmath>

// What the ability sliders let through to the game
namespace AbilityValues {

constexpr int numLevels = 4;

// stands for the game's own value, all of ours are zero or more
constexpr float own = -1;

// The ends of a slider are softer than these: a typed number can pass them
inline float Allowed(float min, float max, float value) {
  if (!(value >= 0))
    return own;
  return value < min ? min : value > max ? max : value;
}

struct Arrows {
  int total, perShot;
};

// The total is a whole number of shots, unless both are the game's own
inline Arrows MakeArrows(Arrows original, int perShot, int shots) {
  if (!perShot && !shots)
    return original;
  if (!perShot)
    perShot = original.perShot;
  if (!shots)
    shots = original.total / original.perShot;
  return {perShot * shots, perShot};
}

struct Offset {
  float x, y;
};

// Place of a sword in the ring around the hero, the first one in front.
// The ring is wider for many swords, so that they do not stand in each other
inline Offset SwordOffset(int sword, int count, float distance, float forwardX, float forwardY) {
  // but not so wide that it leaves the map
  const int wider = count < 4 ? 4 : count > 20 ? 20 : count;
  const float radius = distance * wider / 4;
  const float length = std::sqrt(forwardX * forwardX + forwardY * forwardY);
  if (!(length > 0.001f)) {
    forwardX = 1;
    forwardY = 0;
  } else {
    forwardX /= length;
    forwardY /= length;
  }
  const float angle = 6.2831853f * sword / count;
  const float c = std::cos(angle), s = std::sin(angle);
  return {radius * (forwardX * c - forwardY * s), radius * (forwardX * s + forwardY * c)};
}

} // namespace AbilityValues
