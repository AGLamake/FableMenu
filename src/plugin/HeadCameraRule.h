#pragma once
#include <math.h>

// Where the camera that looks from the hero's head sits
namespace HeadCameraRule {

struct Point {
  float x, y, z;
};

// ahead of the head the way the camera looks, kept level, so it clears the face
inline Point Place(Point head, const Point &look, float ahead, float above) {
  const float flat = sqrtf(look.x * look.x + look.y * look.y);
  if (flat > 0.0001f) {
    head.x += look.x / flat * ahead;
    head.y += look.y / flat * ahead;
  }
  head.z += above;
  return head;
}

} // namespace HeadCameraRule
