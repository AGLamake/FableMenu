#pragma once
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Section icons as SVG path strings of the menu mockup, 24 units a side, and a
// reader that turns them into lines

struct Vec2 {
  float x, y;
};

inline const char *IconData(const std::string &name) {
  static const struct {
    const char *name, *path;
  } icons[] = {
      {"home", "M3 11l9-8 9 8v9a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z"},
      {"hero", "M12 12a4 4 0 1 0 0-8 4 4 0 0 0 0 8zM4 21c0-5 4-7 8-7s8 2 8 7"},
      {"bag", "M5 9h14l1 12H4zM9 9V7a3 3 0 0 1 6 0v2"},
      {"eye", "M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12zM12 15a3 3 0 1 0 0-6 3 3 0 0 0 0 6z"},
      {"house", "M3 12l5-5 5 5v8H3zM13 20h8v-9l-5-5-4 4M7 20v-4h2v4M16 12h2"},
      {"plus", "M12 4v16M4 12h16"},
      {"map", "M3 6l6-2 6 2 6-2v14l-6 2-6-2-6 2zM9 4v14M15 6v14"},
      {"sun", "M12 16a4 4 0 1 0 0-8 4 4 0 0 0 0 8zM12 2v3M12 19v3M2 12h3M19 12h3M5 5l2 2M17 17l2 2M19 5l-2 2M7 17l-2 2"},
      {"scroll", "M6 3h12v15a3 3 0 0 1-3 3H6a3 3 0 0 0 3-3zM6 3a3 3 0 0 0-3 3v2h3M10 8h5M10 12h5"},
      {"cam", "M3 7h12v11H3zM15 11l6-4v11l-6-4"},
      {"gear", "M4 7h10M18 7h2M4 17h2M10 17h10M16 4v6M8 14v6"},
      {"window", "M3 5h18v14H3zM3 9h18"},
      {"lua", "M3 5h18v14H3zM7 9.5l3 2.5-3 2.5M12.5 15H17"},
      {"wand", "M4 20 15 9M15 3v3M15 12v2M9 9h3M18 9h3M11 5l2 2M19 5l-2 2M19 13l-2-2"},
      {"star", "M12 3l3 6 6 1-4 4 1 7-6-3-6 3 1-7-4-4 6-1z"},
  };
  for (const auto &icon : icons)
    if (name == icon.name)
      return icon.path;
  return nullptr;
}

namespace IconPathDetail {

inline void Curve(std::vector<Vec2> &line, Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3) {
  const int steps = 10;
  for (int i = 1; i <= steps; i++) {
    const float t = (float)i / steps, u = 1.0f - t;
    const float a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
    line.push_back({a * p0.x + b * p1.x + c * p2.x + d * p3.x, a * p0.y + b * p1.y + c * p2.y + d * p3.y});
  }
}

// The SVG arc, from its two ends to a centre (SVG 1.1, F.6)
inline void Arc(std::vector<Vec2> &line, Vec2 from, float rx, float ry, float turn, bool large, bool sweep, Vec2 to) {
  const float pi = 3.14159265f;
  if (from.x == to.x && from.y == to.y)
    return;
  rx = std::fabs(rx);
  ry = std::fabs(ry);
  if (rx == 0.0f || ry == 0.0f) {
    line.push_back(to);
    return;
  }
  const float phi = turn * pi / 180.0f, cosPhi = std::cos(phi), sinPhi = std::sin(phi);
  const float dx = (from.x - to.x) / 2, dy = (from.y - to.y) / 2;
  const float x = cosPhi * dx + sinPhi * dy, y = -sinPhi * dx + cosPhi * dy;
  const float grow = x * x / (rx * rx) + y * y / (ry * ry);
  if (grow > 1.0f) {
    rx *= std::sqrt(grow);
    ry *= std::sqrt(grow);
  }
  const float below = rx * rx * y * y + ry * ry * x * x;
  float scale = (rx * rx * ry * ry - below) / below;
  scale = std::sqrt(scale > 0.0f ? scale : 0.0f) * (large == sweep ? -1.0f : 1.0f);
  const float cx = scale * rx * y / ry, cy = -scale * ry * x / rx;
  const float start = std::atan2((y - cy) / ry, (x - cx) / rx);
  float angle = std::atan2((-y - cy) / ry, (-x - cx) / rx) - start;
  if (sweep && angle < 0.0f)
    angle += 2 * pi;
  else if (!sweep && angle > 0.0f)
    angle -= 2 * pi;
  // a piece for every 15 degrees
  int steps = (int)std::ceil(std::fabs(angle) / (pi / 12));
  steps = steps < 4 ? 4 : steps;
  const float centreX = cosPhi * cx - sinPhi * cy + (from.x + to.x) / 2;
  const float centreY = sinPhi * cx + cosPhi * cy + (from.y + to.y) / 2;
  for (int i = 1; i < steps; i++) {
    const float a = start + angle * i / steps;
    const float px = rx * std::cos(a), py = ry * std::sin(a);
    line.push_back({cosPhi * px - sinPhi * py + centreX, sinPhi * px + cosPhi * py + centreY});
  }
  line.push_back(to);
}

} // namespace IconPathDetail

// The lines of a path drawn at this size. Knows M m L l H h V v C c S s A a Z z,
// what the icons use; anything else ends the path
inline std::vector<std::vector<Vec2>> ParsePath(const char *d, float size) {
  std::vector<std::vector<Vec2>> lines;
  std::vector<Vec2> line;
  Vec2 at = {0, 0}, start = {0, 0}, control = {0, 0};
  char command = 0, last = 0;
  auto finish = [&] {
    if (line.size() > 1)
      lines.push_back(line);
    line.clear();
  };
  auto skip = [&] {
    while (*d == ' ' || *d == ',' || *d == '\n')
      ++d;
  };
  auto number = [&](float &value) {
    skip();
    char *end = nullptr;
    value = std::strtof(d, &end);
    if (end == d)
      return false;
    d = end;
    return true;
  };
  // the two flags of an arc may stand without anything between them
  auto flag = [&](bool &value) {
    skip();
    if (*d != '0' && *d != '1')
      return false;
    value = *d++ == '1';
    return true;
  };
  for (;;) {
    skip();
    if (!*d)
      break;
    if (std::strchr("MmLlHhVvCcSsAaZz", *d))
      command = *d++;
    else if (!command || command == 'Z' || command == 'z')
      break;
    const bool relative = command >= 'a';
    const Vec2 from = relative ? at : Vec2{0, 0};
    auto point = [&](Vec2 &p) {
      if (!number(p.x) || !number(p.y))
        return false;
      p.x += from.x;
      p.y += from.y;
      return true;
    };
    Vec2 to = at;
    const char kind = (char)(command | 0x20);
    if (kind == 'z') {
      if (!line.empty())
        line.push_back(start);
      finish();
      at = start;
      last = kind;
      continue;
    }
    if (kind == 'm') {
      if (!point(to))
        break;
      finish();
      at = start = to;
      line.push_back(at);
      // the pairs after a move are lines
      command = relative ? 'l' : 'L';
      last = kind;
      continue;
    }
    if (line.empty())
      line.push_back(at);
    if (kind == 'l') {
      if (!point(to))
        break;
      line.push_back(to);
    } else if (kind == 'h' || kind == 'v') {
      float value;
      if (!number(value))
        break;
      if (kind == 'h')
        to.x = relative ? at.x + value : value;
      else
        to.y = relative ? at.y + value : value;
      line.push_back(to);
    } else if (kind == 'c' || kind == 's') {
      Vec2 first = at, second;
      if (kind == 'c') {
        if (!point(first))
          break;
      } else if (last == 'c' || last == 's') {
        first = {2 * at.x - control.x, 2 * at.y - control.y};
      }
      if (!point(second) || !point(to))
        break;
      IconPathDetail::Curve(line, at, first, second, to);
      control = second;
    } else {
      float rx, ry, turn;
      bool large, sweep;
      if (!number(rx) || !number(ry) || !number(turn) || !flag(large) || !flag(sweep) || !point(to))
        break;
      IconPathDetail::Arc(line, at, rx, ry, turn, large, sweep, to);
    }
    at = to;
    last = kind;
  }
  finish();
  for (auto &each : lines)
    for (Vec2 &p : each) {
      p.x *= size / 24.0f;
      p.y *= size / 24.0f;
    }
  return lines;
}
