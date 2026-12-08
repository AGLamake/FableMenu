#pragma once
#include "WorldPick.h"
#include <cmath>

// Arrows and rings of the level editor: screen math only, the menu draws
// them and applies the result to the thing
namespace Gizmo {

struct Vec3 {
  float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 Normalize(Vec3 a) {
  const float length = std::sqrt(Dot(a, a));
  return length > 1e-6f ? a * (1.0f / length) : a;
}

// The game's camera and the size of the menu display
struct View {
  WorldPick::Camera camera;
  float width, height;
};

inline bool ToScreen(const View &view, Vec3 p, WorldPick::Point &out) {
  WorldPick::Point screen;
  if (!WorldPick::Project(view.camera, p.x, p.y, p.z, screen))
    return false;
  out = WorldPick::ToDisplay(view.camera, screen, view.width, view.height);
  return true;
}

// World length that looks about `pixels` long at the point, so the gizmo
// keeps its size on screen; 0 if the point is off camera
inline float WorldLength(const View &view, Vec3 at, float pixels) {
  WorldPick::Point o, p;
  if (!ToScreen(view, at, o))
    return 0;
  // projected unit axes: their squared lengths add up to twice the scale squared
  float sum = 0;
  const Vec3 axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  for (const Vec3 &axis : axes) {
    if (!ToScreen(view, at + axis * 0.01f, p))
      return 0;
    const float dx = (p.x - o.x) * 100, dy = (p.y - o.y) * 100;
    sum += dx * dx + dy * dy;
  }
  const float perUnit = std::sqrt(sum * 0.5f);
  return perUnit > 1e-6f ? pixels / perUnit : 0;
}

inline float SegmentDistance(WorldPick::Point p, WorldPick::Point a, WorldPick::Point b) {
  const float abx = b.x - a.x, aby = b.y - a.y;
  const float apx = p.x - a.x, apy = p.y - a.y;
  const float lengthSq = abx * abx + aby * aby;
  float t = lengthSq > 0 ? (apx * abx + apy * aby) / lengthSq : 0;
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  const float dx = apx - abx * t, dy = apy - aby * t;
  return std::sqrt(dx * dx + dy * dy);
}

// How far along the axis the mouse moved from `from` to `to`, in world
// units; the axis is drawn from origin to origin + axis * length
inline float AlongAxis(WorldPick::Point origin, WorldPick::Point tip, float length,
                       WorldPick::Point from, WorldPick::Point to) {
  const float sx = tip.x - origin.x, sy = tip.y - origin.y;
  const float lengthSq = sx * sx + sy * sy;
  if (lengthSq < 1e-6f)
    return 0;
  return ((to.x - from.x) * sx + (to.y - from.y) * sy) / lengthSq * length;
}

inline float Snap(float value, float step) {
  return step > 0 ? std::floor(value / step + 0.5f) * step : value;
}

// Two unit vectors across the axis, u x v = axis
inline void Across(Vec3 axis, Vec3 &u, Vec3 &v) {
  const Vec3 other = std::fabs(axis.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
  u = Normalize(Cross(other, axis));
  v = Cross(axis, u);
}

inline Vec3 RingPoint(Vec3 center, Vec3 u, Vec3 v, float radius, float angle) {
  return center + (u * std::cos(angle) + v * std::sin(angle)) * radius;
}

// +1 if turning the mouse clockwise on screen turns the ring by a positive
// angle around its axis, -1 if the other way round
inline float RingDirection(WorldPick::Point center, WorldPick::Point pu, WorldPick::Point pv) {
  const float cross = (pu.x - center.x) * (pv.y - center.y) - (pu.y - center.y) * (pv.x - center.x);
  return cross >= 0 ? 1.0f : -1.0f;
}

// Signed screen angle from `from` to `to` around the center, -pi..pi
inline float ScreenTurn(WorldPick::Point center, WorldPick::Point from, WorldPick::Point to) {
  const float pi = 3.14159265f;
  float turn = std::atan2(to.y - center.y, to.x - center.x) -
               std::atan2(from.y - center.y, from.x - center.x);
  if (turn > pi)
    turn -= 2 * pi;
  else if (turn < -pi)
    turn += 2 * pi;
  return turn;
}

// Rodrigues' rotation around a unit axis
inline Vec3 Rotate(Vec3 p, Vec3 axis, float angle) {
  const float c = std::cos(angle), s = std::sin(angle);
  return p * c + Cross(axis, p) * s + axis * (Dot(axis, p) * (1 - c));
}

// Forward and up back to unit length and square to each other
inline void Orthonormalize(Vec3 &forward, Vec3 &up) {
  forward = Normalize(forward);
  up = Normalize(up - forward * Dot(up, forward));
}

// Heading in degrees around world Z, 0 along +Y, 90 along -X
inline float Heading(Vec3 forward) {
  return std::atan2(-forward.x, forward.y) * 57.2957795f;
}

} // namespace Gizmo
