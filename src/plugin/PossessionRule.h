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
// a new goal makes the game look for the way, up to four updates without a step
constexpr int stillLimit = 7;
// goals turned aside before the creature gives up and only comes closer
constexpr int slideTries = 4;
// how far the creature walks aside before it tries straight on again
constexpr float slideDistance = 6.0f;
constexpr float slideReach = 4.0f;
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
  // anchor is what the game was given with the last new goal, goal is kept ahead of the creature for it to read
  Point heading{}, goal{}, anchor{}, aimed{}, last{};
  float ahead = reach;
  int still = 0;
  // why the last call asked for a new goal, for the log
  const char *why = "";
  // at an obstacle the goal is turned aside for a while, the creature slides along it
  int jams = 0;
  float slideLeft = 0.0f;

  void Stop() {
    going = false;
    jams = 0;
    slideLeft = 0.0f;
  }

  // true when the goal is new
  bool Update(const Point &pos, const Point &direction, Gait wanted) {
    const float x = pos.x - last.x, y = pos.y - last.y;
    bool slid = false;
    if (slideLeft > 0.0f) {
      slideLeft -= sqrtf(x * x + y * y);
      if (slideLeft <= 0.0f) {
        jams = 0;
        slid = true;
      }
    }
    still = going && x * x + y * y < 0.005f * 0.005f ? still + 1 : 0;
    last = pos;
    const float gx = anchor.x - pos.x, gy = anchor.y - pos.y;
    // a new goal makes the creature start its walk over, so it comes before the old one is half way
    const float close = ahead / 2;
    // eighteen degrees, a small turn of the mouse keeps the walk going
    const bool turned = direction.x * heading.x + direction.y * heading.y < 0.95f;
    const bool stopped = still >= stillLimit;
    if (going && !turned && !stopped && !slid && wanted == gait && gx * gx + gy * gy > close * close) {
      // the walk goes on, and the goal goes on with it, if the game reads it again there is no new search
      goal = {pos.x + aimed.x * ahead, pos.y + aimed.y * ahead, pos.z};
      return false;
    }
    why = !going ? "start" : wanted != gait ? "gait" : turned ? "turn" : stopped ? "stuck" : slid ? "slide" : "near";
    if (!going || turned) {
      jams = 0;
      slideLeft = 0.0f;
    }
    Point aim = direction;
    if (stopped && !turned) {
      jams++;
      if (jams <= slideTries) {
        // aside by 45 degrees, then to the other side, then 90
        static const float turn[slideTries][2] = {{0.7071f, 0.7071f}, {0.7071f, -0.7071f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
        const float c = turn[jams - 1][0], s = turn[jams - 1][1];
        aim = {direction.x * c - direction.y * s, direction.x * s + direction.y * c, 0.0f};
        slideLeft = slideDistance;
        ahead = slideReach;
      } else {
        // nowhere to slide, the goal comes close in a few steps, not one half at a time
        ahead = ahead / 4 > minReach ? ahead / 4 : minReach;
      }
    } else {
      ahead = reach;
    }
    going = true;
    still = 0;
    gait = wanted;
    heading = direction;
    aimed = aim;
    goal = {pos.x + aim.x * ahead, pos.y + aim.y * ahead, pos.z};
    anchor = goal;
    return true;
  }
};

inline Point CameraPos(const Point &focus, float yaw, float pitch, float distance) {
  const Point look = Look(yaw, pitch);
  return {focus.x - look.x * distance, focus.y - look.y * distance, focus.z - look.z * distance};
}

} // namespace PossessionRule
