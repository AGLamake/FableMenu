#pragma once

// The field of view set from the menu. The game keeps it in turns, the menu
// shows degrees.
namespace CameraFovRule {

constexpr float minDegrees = 30.0f, maxDegrees = 120.0f;

inline float Degrees(float turns) { return turns * 360.0f; }
inline float Turns(float degrees) { return degrees / 360.0f; }

// what the slider starts from, so turning it on changes nothing to see
inline float Start(float turns) {
  const float degrees = static_cast<float>(static_cast<int>(Degrees(turns) + 0.5f));
  return degrees < minDegrees ? minDegrees : degrees > maxDegrees ? maxDegrees : degrees;
}

// keeps the game's own value to give it back
struct Override {
  float game = 0.0f;
  float written = 0.0f;
  bool applied = false;

  // what the camera is to hold, from what it holds now
  float Frame(float now, bool on, float custom) {
    if (!applied || now != written)
      game = now;
    applied = on;
    written = custom;
    return on ? custom : game;
  }
};

} // namespace CameraFovRule
