#pragma once
#include <vector>

// World to screen for the level editor, the way the game's CEngineCamera
// does it, and picking the thing nearest to the cursor.
namespace WorldPick {

struct Camera {
  // CEngineCamera::ViewTransform, four columns of three; the X/Y field of
  // view scale is already in it
  float view[12];
  float halfWidth, halfHeight;
  float centerX, centerY;
};

struct Point {
  float x, y;
};

// Screen point in the game's window coordinates; false behind the camera
inline bool Project(const Camera &camera, float x, float y, float z, Point &out) {
  const float *m = camera.view;
  float v[3];
  for (int c = 0; c < 3; ++c)
    v[c] = x * m[c] + y * m[3 + c] + z * m[6 + c] + m[9 + c];
  if (!(v[2] > 0.0f))
    return false;
  const float inv = 1.0f / v[2];
  out.x = camera.centerX + camera.halfWidth * v[0] * inv;
  out.y = camera.centerY - camera.halfHeight * v[1] * inv;
  return true;
}

// From the game's window to a display of the given size (the menu's)
inline Point ToDisplay(const Camera &camera, Point p, float displayWidth,
                       float displayHeight) {
  if (camera.halfWidth <= 0 || camera.halfHeight <= 0)
    return p;
  const float left = camera.centerX - camera.halfWidth;
  const float top = camera.centerY - camera.halfHeight;
  return {(p.x - left) * displayWidth / (2 * camera.halfWidth),
          (p.y - top) * displayHeight / (2 * camera.halfHeight)};
}

// Index of the point nearest to the cursor within the radius, or -1
inline int Nearest(const std::vector<Point> &points, Point cursor, float radius) {
  int best = -1;
  float bestDistance = radius * radius;
  for (int i = 0; i < (int)points.size(); ++i) {
    const float dx = points[i].x - cursor.x;
    const float dy = points[i].y - cursor.y;
    const float distance = dx * dx + dy * dy;
    if (distance <= bestDistance) {
      bestDistance = distance;
      best = i;
    }
  }
  return best;
}

// The camera the game drew this frame with; false if this Fable.exe differs
bool ReadCamera(Camera &camera);

} // namespace WorldPick
