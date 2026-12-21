#pragma once
#include "Gizmo.h"
#include <cmath>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

// The invisible walls are made by the ground map: CTCPhysicsControlled looks
// at the 3x3 cells around the hero and stops him short of the closed ones.
// Ask the same about a grid of points and, between two that disagree, search
// for the edge itself, so the line follows the real shape instead of the grid
namespace NavWalls {

constexpr float cell = 0.25f;
// cells to each side of the hero
constexpr int reach = 36;
constexpr int side = reach * 2 + 1;
// how many times a crossing between two cells is halved, about 1 cm
constexpr int refine = 5;
// the hero's physics feels closed ground cells from this far
constexpr float feel = 1.4f;

struct Wall {
  Gizmo::Vec3 a, b;
};

// x, y is the hero's place in grid cells, passable(x, y) tells about a ground cell
template <class Passable> class Grid {
  // ground cells under the grid and the ones around it
  static constexpr int margin = 3;
  static constexpr int ground = (int)(reach * 2 * cell) + margin * 2 + 1;
  enum State : char { Unknown, Closed, Free, Near };

  const Passable &passable;
  const float left, bottom;
  const int groundX, groundY;
  // 1 is open, -1 is closed, 0 is not asked yet
  signed char cells[ground][ground];
  State states[ground][ground];
  bool open[side][side];
  // edges to the east and to the north of a point
  Gizmo::Vec3 edges[2][side][side];
  bool known[2][side][side];

  bool Open(int x, int y) {
    const int i = x - groundX, j = y - groundY;
    if (i < 0 || j < 0 || i >= ground || j >= ground)
      return passable(x, y);
    signed char &value = cells[j][i];
    if (!value)
      value = passable(x, y) ? 1 : -1;
    return value > 0;
  }

  State Look(int x, int y) {
    if (!Open(x, y))
      return Closed;
    for (int j = y - 1; j <= y + 1; ++j)
      for (int i = x - 1; i <= x + 1; ++i)
        if (!Open(i, j))
          return Near;
    return Free;
  }

  State CellState(int x, int y) {
    const int i = x - groundX, j = y - groundY;
    if (i < 0 || j < 0 || i >= ground || j >= ground)
      return Look(x, y);
    if (states[j][i] == Unknown)
      states[j][i] = Look(x, y);
    return states[j][i];
  }

  // How strongly CTCPhysicsControlled holds the hero back at the point: it takes
  // away this share of the speed towards the closed cells, so from 1 on he
  // cannot get any further
  float Push(float px, float py) {
    const int cx = (int)px, cy = (int)py;
    float x = 0, y = 0;
    for (int j = cy - 1; j <= cy + 1; ++j) {
      for (int i = cx - 1; i <= cx + 1; ++i) {
        if (Open(i, j))
          continue;
        const float dx = i + 0.5f - px, dy = j + 0.5f - py;
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance == 0 || distance >= feel)
          continue;
        const float weight = distance > 1.0f ? (feel - distance) * 2.5f : 1.0f;
        // along the unit vector to the cell, divided by the distance squared
        const float scale = weight / (distance * distance * distance);
        x += dx * scale;
        y += dy * scale;
      }
    }
    return std::sqrt(x * x + y * y);
  }

  bool Walkable(float px, float py) {
    const State state = CellState((int)px, (int)py);
    return state == Free || (state == Near && Push(px, py) < 1.0f);
  }

  // the edge between the point and the next one, on the ground
  template <class Height> Gizmo::Vec3 Crossing(int i, int j, bool north, const Height &height) {
    Gizmo::Vec3 &edge = edges[north][j][i];
    if (known[north][j][i])
      return edge;
    known[north][j][i] = true;

    float inX = left + i * cell, inY = bottom + j * cell;
    float outX = left + (north ? i : i + 1) * cell, outY = bottom + (north ? j + 1 : j) * cell;
    if (!open[j][i]) {
      std::swap(inX, outX);
      std::swap(inY, outY);
    }
    for (int step = 0; step < refine; ++step) {
      const float midX = (inX + outX) * 0.5f, midY = (inY + outY) * 0.5f;
      if (Walkable(midX, midY)) {
        inX = midX;
        inY = midY;
      } else {
        outX = midX;
        outY = midY;
      }
    }
    edge = {inX, inY, height(inX, inY)};
    return edge;
  }

  // keep only the pieces with nothing to be seen behind them, the rest go to hidden
  template <class Explained>
  void Add(const Gizmo::Vec3 &a, const Gizmo::Vec3 &b, const Explained &explained,
           std::vector<Wall> &walls, std::vector<Wall> *hidden) {
    const float x = (a.x + b.x) * 0.5f, y = (a.y + b.y) * 0.5f;
    // the closed cell nearest to the piece made it
    const float cx = (int)x + 0.5f, cy = (int)y + 0.5f;
    float bx = 0, by = 0, best = 1e9f;
    for (int j = -2; j <= 2; ++j) {
      for (int i = -2; i <= 2; ++i) {
        const float px = cx + i, py = cy + j;
        const float distance = (px - x) * (px - x) + (py - y) * (py - y);
        if (distance < best && !Open((int)px, (int)py)) {
          best = distance;
          bx = px;
          by = py;
        }
      }
    }
    if (best == 1e9f || !explained(bx, by, (a.z + b.z) * 0.5f))
      walls.push_back({a, b});
    else if (hidden)
      hidden->push_back({a, b});
  }

public:
  Grid(int x, int y, const Passable &passable)
      : passable(passable), left((x - reach) * cell), bottom((y - reach) * cell),
        groundX((int)std::floor(left) - margin), groundY((int)std::floor(bottom) - margin) {
    std::memset(cells, 0, sizeof(cells));
    std::memset(states, 0, sizeof(states));
    std::memset(known, 0, sizeof(known));
  }
  Grid(const Grid &) = delete;
  Grid &operator=(const Grid &) = delete;

  // height(x, y) is the ground there, explained(x, y, z) tells that the closed
  // cell at x, y has a visible reason; the pieces left out for it go to hidden
  template <class Height, class Explained>
  void Trace(const Height &height, const Explained &explained, std::vector<Wall> &walls,
             std::vector<Wall> *hidden = nullptr) {
    for (int j = 0; j < side; ++j)
      for (int i = 0; i < side; ++i)
        open[j][i] = Walkable(left + i * cell, bottom + j * cell);

    walls.clear();
    if (hidden)
      hidden->clear();
    for (int j = 0; j + 1 < side; ++j) {
      for (int i = 0; i + 1 < side; ++i) {
        const bool sw = open[j][i], se = open[j][i + 1];
        const bool nw = open[j + 1][i], ne = open[j + 1][i + 1];
        Gizmo::Vec3 points[4];
        int count = 0;
        // south, east, north, west
        if (sw != se)
          points[count++] = Crossing(i, j, false, height);
        if (se != ne)
          points[count++] = Crossing(i + 1, j, true, height);
        if (nw != ne)
          points[count++] = Crossing(i, j + 1, false, height);
        if (sw != nw)
          points[count++] = Crossing(i, j, true, height);

        if (count == 2) {
          Add(points[0], points[1], explained, walls, hidden);
        } else if (count == 4) {
          // opposite corners agree: keep the walkable ones joined
          Add(points[0], points[sw ? 1 : 3], explained, walls, hidden);
          Add(points[2], points[sw ? 3 : 1], explained, walls, hidden);
        }
      }
    }
  }
};

// A wall does not stop where it runs into a hill or a thing. The pieces left
// out as explained are taken back when they join two shown walls, however long
// the way, and at a free end for this many pieces in a row
constexpr int runOn = 16;

// what is still left of hidden goes to rest, to be shown faintly
inline void RunOn(std::vector<Wall> &walls, const std::vector<Wall> &hidden, int count = runOn,
                  std::vector<Wall> *rest = nullptr) {
  using Key = std::pair<float, float>;
  auto key = [](const Gizmo::Vec3 &p) { return Key(p.x, p.y); };
  std::map<Key, std::vector<size_t>> joints;
  for (size_t i = 0; i < hidden.size(); ++i) {
    joints[key(hidden[i].a)].push_back(i);
    joints[key(hidden[i].b)].push_back(i);
  }
  std::vector<char> taken(hidden.size(), 0);
  std::vector<Key> ends;
  std::map<Key, bool> shown;
  for (const Wall &wall : walls) {
    ends.push_back(key(wall.a));
    ends.push_back(key(wall.b));
    shown[key(wall.a)] = shown[key(wall.b)] = true;
  }

  // a stretch of hidden pieces that touches the shown walls at both ends
  std::vector<char> seen(hidden.size(), 0);
  for (size_t first = 0; first < hidden.size(); ++first) {
    if (seen[first])
      continue;
    std::vector<size_t> stretch = {first};
    std::map<Key, bool> touches;
    seen[first] = 1;
    for (size_t at = 0; at < stretch.size(); ++at) {
      for (const Gizmo::Vec3 &end : {hidden[stretch[at]].a, hidden[stretch[at]].b}) {
        if (shown.count(key(end)))
          touches[key(end)] = true;
        for (size_t i : joints[key(end)]) {
          if (!seen[i]) {
            seen[i] = 1;
            stretch.push_back(i);
          }
        }
      }
    }
    if (touches.size() < 2)
      continue;
    for (size_t i : stretch) {
      taken[i] = 1;
      walls.push_back(hidden[i]);
    }
  }

  // the rest grows from the shown walls a few pieces
  for (int round = 0; round < count && !ends.empty(); ++round) {
    std::vector<Key> next;
    for (const Key &end : ends) {
      const auto found = joints.find(end);
      if (found == joints.end())
        continue;
      for (size_t i : found->second) {
        if (taken[i])
          continue;
        taken[i] = 1;
        walls.push_back(hidden[i]);
        next.push_back(key(hidden[i].a));
        next.push_back(key(hidden[i].b));
      }
    }
    ends.swap(next);
  }
  if (rest) {
    rest->clear();
    for (size_t i = 0; i < hidden.size(); ++i)
      if (!taken[i])
        rest->push_back(hidden[i]);
  }
}

} // namespace NavWalls
