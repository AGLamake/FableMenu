#pragma once
#include <math.h>

// Keys and the mouse turned into where a controlled creature goes and where the
// camera looks at it from. Z is up, the yaw is zero along +Y and grows to the right.
namespace PossessionRule {

struct Point {
  float x, y, z;
};

// EMovementType of the game, the ones between these have no speed or another
enum Gait { walk = 3, jog = 5, run = 7 };

// how far ahead the creature is told to go, it gets there only if the key is held
constexpr float reach = 8.0f;
// how close the goal comes when the creature can't walk towards it
constexpr float minReach = 0.5f;
// updates without moving after which the goal is given again
constexpr int stillLimit = 5;
constexpr float minPitch = -1.2f;
constexpr float maxPitch = 0.6f;

inline Gait Pick(bool running, bool walking) { return walking ? walk : running ? run : jog; }

inline float ClampPitch(float pitch) {
  return pitch < minPitch ? minPitch : pitch > maxPitch ? maxPitch : pitch;
}

inline Point Look(float yaw, float pitch) {
  return {sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)};
}

// the mouse counts down the screen, pushed away it looks up
inline void Aim(float &yaw, float &pitch, float right, float down) {
  yaw += right;
  pitch = ClampPitch(pitch - down);
}

// level and of unit length, false if the keys cancel out
inline bool Direction(float yaw, bool forward, bool back, bool left, bool right, Point &out) {
  const float ahead = (forward ? 1.0f : 0.0f) - (back ? 1.0f : 0.0f);
  const float side = (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
  if (ahead == 0.0f && side == 0.0f)
    return false;
  const float x = sinf(yaw) * ahead + cosf(yaw) * side;
  const float y = cosf(yaw) * ahead - sinf(yaw) * side;
  const float length = sqrtf(x * x + y * y);
  out = {x / length, y / length, 0.0f};
  return true;
}

// Where the game is told to walk the creature. A new goal makes it find the way
// again, so it is given only when the old one no longer does.
struct Walk {
  bool going = false;
  Gait gait = jog;
  Point heading{}, goal{}, last{};
  float ahead = reach;
  int still = 0;
  // why the last call asked for a new goal, for the log
  const char *why = "";

  void Stop() { going = false; }

  // true when the goal is new
  bool Update(const Point &pos, const Point &direction, Gait wanted) {
    const float x = pos.x - last.x, y = pos.y - last.y;
    still = going && x * x + y * y < 0.005f * 0.005f ? still + 1 : 0;
    last = pos;
    const float gx = goal.x - pos.x, gy = goal.y - pos.y;
    // a new goal makes the creature start its walk over, so it comes before the old one is half way
    const float close = ahead / 2;
    // eighteen degrees, a small turn of the mouse keeps the walk going
    const bool turned = direction.x * heading.x + direction.y * heading.y < 0.95f;
    const bool stopped = still >= stillLimit;
    if (going && !turned && !stopped && wanted == gait && gx * gx + gy * gy > close * close)
      return false;
    // at an obstacle the goal comes close in a few steps, not one half at a time
    why = !going ? "start" : wanted != gait ? "gait" : turned ? "turn" : stopped ? "stuck" : "near";
    ahead = !stopped ? reach : ahead / 4 > minReach ? ahead / 4 : minReach;
    going = true;
    still = 0;
    gait = wanted;
    heading = direction;
    goal = {pos.x + direction.x * ahead, pos.y + direction.y * ahead, pos.z};
    return true;
  }
};

inline Point CameraPos(const Point &focus, float yaw, float pitch, float distance) {
  const Point look = Look(yaw, pitch);
  return {focus.x - look.x * distance, focus.y - look.y * distance, focus.z - look.z * distance};
}

} // namespace PossessionRule
