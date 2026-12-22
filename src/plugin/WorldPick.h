#pragma once
#include <cmath>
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

// A flat shape of up to 4 world points on the screen, cut at the camera's near
// plane so the part in front of the camera stays; returns the points made (0 if
// nothing is in front), at most 8
inline int ProjectPolygon(const Camera &camera, const float (*world)[3], int count, Point *out) {
  constexpr float nearPlane = 0.05f;
  const float *m = camera.view;
  float view[4][3];
  for (int i = 0; i < count; ++i)
    for (int c = 0; c < 3; ++c)
      view[i][c] = world[i][0] * m[c] + world[i][1] * m[3 + c] + world[i][2] * m[6 + c] + m[9 + c];
  int made = 0;
  for (int i = 0; i < count; ++i) {
    const float *a = view[i], *b = view[(i + 1) % count];
    const bool aIn = a[2] > nearPlane, bIn = b[2] > nearPlane;
    float cut[2];
    const bool crosses = aIn != bIn;
    if (crosses) {
      const float t = (nearPlane - a[2]) / (b[2] - a[2]);
      cut[0] = a[0] + (b[0] - a[0]) * t;
      cut[1] = a[1] + (b[1] - a[1]) * t;
    }
    auto put = [&](const float xy[2], float depth) {
      out[made++] = {camera.centerX + camera.halfWidth * xy[0] / depth,
                     camera.centerY - camera.halfHeight * xy[1] / depth};
    };
    if (aIn) {
      const float corner[2] = {a[0], a[1]};
      put(corner, a[2]);
    }
    if (crosses)
      put(cut, nearPlane);
  }
  return made;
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

// How far in front of the camera a point of the world is
inline float Depth(const Camera &camera, float x, float y, float z) {
  const float *m = camera.view;
  return x * m[2] + y * m[5] + z * m[8] + m[11];
}

// Pixels a sphere of the world takes from its middle to its edge, 0 when the
// middle is behind the camera
inline float ScreenRadius(const Camera &camera, float x, float y, float z, float radius) {
  const float *m = camera.view;
  const float depth = Depth(camera, x, y, z);
  if (!(depth > 0.0f))
    return 0.0f;
  const float scale = std::sqrt(m[0] * m[0] + m[3] * m[3] + m[6] * m[6]);
  return camera.halfWidth * scale * radius / depth;
}

// What a thing covers on the screen: everything within radius of the line from
// a to b. depth is how far it is, size is its radius in the world
struct Shape {
  Point a, b;
  float radius, depth, size;
};

// From the cursor to the edge of the shape, below zero inside it
inline float EdgeDistance(const Shape &shape, Point cursor) {
  const float dx = shape.b.x - shape.a.x, dy = shape.b.y - shape.a.y;
  const float length = dx * dx + dy * dy;
  float t = 0.0f;
  if (length > 0.0f)
    t = ((cursor.x - shape.a.x) * dx + (cursor.y - shape.a.y) * dy) / length;
  t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
  const float x = shape.a.x + dx * t - cursor.x;
  const float y = shape.a.y + dy * t - cursor.y;
  return std::sqrt(x * x + y * y) - shape.radius;
}

// Index of the shape the cursor points at, or -1. Of those under it the front
// one, but a thing much smaller standing within it wins, as a man against a
// house or inside one. With nothing under the cursor the nearest edge within
// slack pixels
inline int Under(const std::vector<Shape> &shapes, Point cursor, float slack) {
  int front = -1, beside = -1;
  float margin = slack;
  for (int i = 0; i < (int)shapes.size(); ++i) {
    const float edge = EdgeDistance(shapes[i], cursor);
    if (edge <= 0.0f) {
      if (front < 0 || shapes[i].depth < shapes[front].depth)
        front = i;
    } else if (edge <= margin) {
      margin = edge;
      beside = i;
    }
  }
  if (front < 0)
    return beside;
  int best = front;
  for (int i = 0; i < (int)shapes.size(); ++i) {
    if (shapes[i].size * 2 < shapes[front].size && shapes[i].size < shapes[best].size &&
        shapes[i].depth < shapes[front].depth + shapes[front].size && EdgeDistance(shapes[i], cursor) <= 0.0f)
      best = i;
  }
  return best;
}

// a ray of the world, way is of length 1
struct Line {
  float from[3], way[3];
};

// The ray from the camera under a point of the game's window, Project undone.
// False for a camera that can't be turned back
inline bool Ray(const Camera &camera, Point screen, Line &out) {
  if (camera.halfWidth <= 0 || camera.halfHeight <= 0)
    return false;
  const float *m = camera.view;
  // view[c] = dot(world, row c) + offset c
  const float a[3][3] = {{m[0], m[3], m[6]}, {m[1], m[4], m[7]}, {m[2], m[5], m[8]}};
  const float inverse[3][3] = {
      {a[1][1] * a[2][2] - a[1][2] * a[2][1], a[0][2] * a[2][1] - a[0][1] * a[2][2],
       a[0][1] * a[1][2] - a[0][2] * a[1][1]},
      {a[1][2] * a[2][0] - a[1][0] * a[2][2], a[0][0] * a[2][2] - a[0][2] * a[2][0],
       a[0][2] * a[1][0] - a[0][0] * a[1][2]},
      {a[1][0] * a[2][1] - a[1][1] * a[2][0], a[0][1] * a[2][0] - a[0][0] * a[2][1],
       a[0][0] * a[1][1] - a[0][1] * a[1][0]}};
  const float det = a[0][0] * inverse[0][0] + a[0][1] * inverse[1][0] + a[0][2] * inverse[2][0];
  if (std::fabs(det) < 1e-6f)
    return false;
  const float view[3] = {(screen.x - camera.centerX) / camera.halfWidth,
                         (camera.centerY - screen.y) / camera.halfHeight, 1.0f};
  for (int i = 0; i < 3; ++i) {
    out.from[i] = out.way[i] = 0.0f;
    for (int c = 0; c < 3; ++c) {
      out.from[i] -= inverse[i][c] / det * m[9 + c];
      out.way[i] += inverse[i][c] / det * view[c];
    }
  }
  const float length = std::sqrt(out.way[0] * out.way[0] + out.way[1] * out.way[1] + out.way[2] * out.way[2]);
  if (!(length > 0.0f))
    return false;
  for (float &v : out.way)
    v /= length;
  return true;
}

// True when the ray passes within radius of a point ahead of its start
inline bool NearRay(const Line &line, float x, float y, float z, float radius) {
  const float to[3] = {x - line.from[0], y - line.from[1], z - line.from[2]};
  float along = to[0] * line.way[0] + to[1] * line.way[1] + to[2] * line.way[2];
  if (along < 0.0f)
    along = 0.0f;
  float distance = 0.0f;
  for (int i = 0; i < 3; ++i) {
    const float off = to[i] - line.way[i] * along;
    distance += off * off;
  }
  return distance <= radius * radius;
}

// Where the ray first goes under the ground within reach. ground(x, y, z) gives
// the height there, false where there is no map
template <typename Ground> bool GroundHit(const Line &line, Ground ground, float reach, float (&hit)[3]) {
  const float step = 0.5f;
  bool above = false;
  float before = 0.0f;
  for (float at = 0.0f; at <= reach; at += step) {
    float point[3], height;
    for (int i = 0; i < 3; ++i)
      point[i] = line.from[i] + line.way[i] * at;
    if (!ground(point[0], point[1], height)) {
      above = false;
      continue;
    }
    if (point[2] > height) {
      above = true;
      before = at;
      continue;
    }
    if (!above)
      continue;
    float low = before, high = at;
    for (int half = 0; half < 20; ++half) {
      const float middle = (low + high) / 2;
      for (int i = 0; i < 3; ++i)
        point[i] = line.from[i] + line.way[i] * middle;
      if (ground(point[0], point[1], height) && point[2] <= height)
        high = middle;
      else
        low = middle;
    }
    for (int i = 0; i < 3; ++i)
      hit[i] = line.from[i] + line.way[i] * high;
    return true;
  }
  return false;
}

// The camera the game drew this frame with; false if this Fable.exe differs
bool ReadCamera(Camera &camera);

} // namespace WorldPick
