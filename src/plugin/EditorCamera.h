#pragma once

// Free camera of the editor: the mouse turns it only while the right button is
// held, Shift flies faster and the wheel changes the speed.
namespace EditorCamera {

const float minSpeed = 10.0f;
const float maxSpeed = 5000.0f;
const float fastFactor = 4.0f;
// one wheel notch
const int wheelStep = 120;

inline float Clamp(float speed) {
  return speed < minSpeed ? minSpeed : speed > maxSpeed ? maxSpeed : speed;
}

// each notch up adds a fifth, each notch down takes it back
inline float WheelSpeed(float speed, int wheel) {
  speed = Clamp(speed);
  for (int notches = wheel / wheelStep; notches > 0; --notches)
    speed *= 1.2f;
  for (int notches = wheel / wheelStep; notches < 0; ++notches)
    speed /= 1.2f;
  return Clamp(speed);
}

inline float MoveSpeed(float speed, bool fast) { return fast ? speed * fastFactor : speed; }

// Turning starts when the button goes down outside the menu windows and lasts
// until it is released, even if the cursor then crosses a window.
class TurnGate {
public:
  bool Update(bool held, bool overMenu) {
    if (!held)
      turning = false;
    else if (!wasHeld)
      turning = !overMenu;
    wasHeld = held;
    return turning;
  }
  bool Turning() const { return turning; }

private:
  bool turning = false;
  bool wasHeld = false;
};

} // namespace EditorCamera
