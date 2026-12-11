#pragma once
#include <cmath>

// What the ability sliders let through to the game
namespace AbilityValues {

enum Kind { ArrowsPerShot, Shots, Strikes, Swords, SwordTime, numKinds };
constexpr int numLevels = 4;

struct Range {
  int min, max;
};
// Ends of the sliders, only the lower one holds for a typed number.
// The game divides by the arrows per shot and needs two hits for the last one to count
constexpr Range ranges[numKinds] = {{1, 20}, {1, 20}, {2, 12}, {1, 12}, {5, 600}};
// keeps arrows per shot times shots within an int
constexpr int maxTyped = 10000;

// 0 stands for the game's own value
inline int Allowed(int kind, int value) {
  if (kind < 0 || kind >= numKinds || value <= 0)
    return 0;
  const int min = ranges[kind].min;
  return value < min ? min : value > maxTyped ? maxTyped : value;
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
