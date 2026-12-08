#include "MenuCommon.h"
#include "../Gizmo.h"
#include "../ThingTransform.h"
#include "../WorldPick.h"
#include "../../fable/ThingComponents/CreatureNavigation.h"
#include "../../fable/WorldMap.h"
#include <map>

namespace {

constexpr float cell = 0.25f;
// cells to each side of the hero
constexpr int reach = 36;
constexpr int side = reach * 2 + 1;
// how many times a crossing between two cells is halved, about 1 cm
constexpr int refine = 5;
constexpr float wallHeight = 0.4f;
// the hero's physics feels closed ground cells from this far
constexpr float feel = 1.4f;
constexpr DWORD refreshTime = 500;

struct Wall {
  Gizmo::Vec3 a, b;
};

struct Sphere {
  CVector center;
  float radius;
};

std::vector<Wall> walls;
int lastX = 0, lastY = 0;
DWORD lastTime = 0;

// buildings and objects that may be the visible reason of a closed cell
std::vector<Sphere> Things(const CVector &center) {
  std::vector<Sphere> result;
  for (int type : {3, 5}) {
    for (CThing *thing : GetRegionThings(type)) {
      Sphere sphere;
      // small things like items on the ground stop nobody
      if (!ThingTransform::Bounds(thing, sphere.center, sphere.radius) || sphere.radius < 0.4f)
        continue;
      const float dx = sphere.center.X - center.X, dy = sphere.center.Y - center.Y;
      const float limit = reach * cell + feel + sphere.radius;
      if (dx * dx + dy * dy < limit * limit)
        result.push_back(sphere);
    }
  }
  return result;
}

// How strongly CTCPhysicsControlled holds the hero back at the point: it takes
// away this share of the speed towards the closed cells, so from 1 on he
// cannot get any further
template <class Passable> float Push(float px, float py, const Passable &passable) {
  const int cx = (int)px, cy = (int)py;
  float x = 0, y = 0;
  for (int j = cy - 1; j <= cy + 1; ++j) {
    for (int i = cx - 1; i <= cx + 1; ++i) {
      const float dx = i + 0.5f - px, dy = j + 0.5f - py;
      const float distance = std::sqrt(dx * dx + dy * dy);
      if (distance == 0 || distance >= feel || passable(i, j))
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

// The invisible walls are made by the ground map: CTCPhysicsControlled looks
// at the 3x3 cells around the hero and stops him short of the closed ones.
// Ask the same about a grid of points and, between two that disagree, search
// for the edge itself, so the line follows the real shape instead of the grid
void Sample(CWorldMap *map, CTCCreatureNavigation *navigation, const CVector &center, int x, int y) {
  // every ground cell is asked once
  std::map<std::pair<int, int>, bool> cells;
  auto passable = [&](int cx, int cy) {
    const auto found = cells.find({cx, cy});
    if (found != cells.end())
      return found->second;
    return cells[{cx, cy}] = map->IsPosPassable(cx, cy);
  };
  auto walkable = [&](float px, float py) {
    return passable((int)px, (int)py) && Push(px, py, passable) < 1.0f;
  };

  const std::vector<Sphere> things = Things(center);
  // a thing or a drop of the ground at the closed cell explains the wall
  auto explained = [&](float bx, float by, float groundZ) {
    CVector pos(bx, by, center.Z);
    if (std::fabs(map->GetGroundZ(&pos) - groundZ) > 0.8f)
      return true;
    for (const Sphere &thing : things) {
      const float dx = thing.center.X - bx, dy = thing.center.Y - by;
      const float dz = thing.center.Z - groundZ;
      // the sphere is wider than the thing stands on the ground
      const float footprint = thing.radius * 0.75f;
      if (dx * dx + dy * dy < footprint * footprint && std::fabs(dz) < thing.radius + 1.5f)
        return true;
    }
    return false;
  };
  const float left = (x - reach) * cell, bottom = (y - reach) * cell;

  std::vector<char> open(side * side);
  for (int j = 0; j < side; ++j)
    for (int i = 0; i < side; ++i)
      open[j * side + i] = walkable(left + i * cell, bottom + j * cell);

  // the edge between grid points a and b, on the ground
  auto crossing = [&](int ai, int aj, int bi, int bj) {
    float inX = left + ai * cell, inY = bottom + aj * cell;
    float outX = left + bi * cell, outY = bottom + bj * cell;
    if (!open[aj * side + ai]) {
      std::swap(inX, outX);
      std::swap(inY, outY);
    }
    for (int step = 0; step < refine; ++step) {
      const float midX = (inX + outX) * 0.5f, midY = (inY + outY) * 0.5f;
      if (walkable(midX, midY)) {
        inX = midX;
        inY = midY;
      } else {
        outX = midX;
        outY = midY;
      }
    }
    CVector pos(inX, inY, center.Z);
    return Gizmo::Vec3{inX, inY, navigation->FindPosZAt(&pos)};
  };

  // keep only the pieces with nothing to be seen behind them
  auto add = [&](const Gizmo::Vec3 &a, const Gizmo::Vec3 &b) {
    const float x = (a.x + b.x) * 0.5f, y = (a.y + b.y) * 0.5f;
    // the closed cell nearest to the piece made it
    const float cx = (int)x + 0.5f, cy = (int)y + 0.5f;
    float bx = 0, by = 0, best = 1e9f;
    for (int j = -2; j <= 2; ++j) {
      for (int i = -2; i <= 2; ++i) {
        const float px = cx + i, py = cy + j;
        const float distance = (px - x) * (px - x) + (py - y) * (py - y);
        if (distance < best && !passable((int)px, (int)py)) {
          best = distance;
          bx = px;
          by = py;
        }
      }
    }
    if (best == 1e9f || !explained(bx, by, (a.z + b.z) * 0.5f))
      walls.push_back({a, b});
  };

  walls.clear();
  for (int j = 0; j + 1 < side; ++j) {
    for (int i = 0; i + 1 < side; ++i) {
      const bool sw = open[j * side + i] != 0, se = open[j * side + i + 1] != 0;
      const bool nw = open[(j + 1) * side + i] != 0, ne = open[(j + 1) * side + i + 1] != 0;
      Gizmo::Vec3 points[4];
      int count = 0;
      // south, east, north, west
      if (sw != se)
        points[count++] = crossing(i, j, i + 1, j);
      if (se != ne)
        points[count++] = crossing(i + 1, j, i + 1, j + 1);
      if (nw != ne)
        points[count++] = crossing(i, j + 1, i + 1, j + 1);
      if (sw != nw)
        points[count++] = crossing(i, j, i, j + 1);

      if (count == 2) {
        add(points[0], points[1]);
      } else if (count == 4) {
        // opposite corners agree: keep the walkable ones joined
        add(points[0], points[sw ? 1 : 3]);
        add(points[2], points[sw ? 3 : 1]);
      }
    }
  }
}

} // namespace

void FableMenu::DrawNavWalls() {
  CMainGameComponent *mgc = CMainGameComponent::Get();
  CWorld *wrld = m_bShowNavWalls && mgc ? mgc->GetWorld() : nullptr;
  CPlayerManager *players = wrld && !wrld->isLoadRegion() && !wrld->isLoadSave()
                                ? mgc->GetPlayerManager()
                                : nullptr;
  CPlayer *plr = players ? players->GetMainPlayer() : nullptr;
  CThing *hero = plr ? plr->GetCharacterThing() : nullptr;
  CWorldMap *map = hero ? CThing::GetWorldMap() : nullptr;
  if (!map || !hero->HasTC(TCI_NAVIGATION)) {
    walls.clear();
    lastTime = 0;
    return;
  }

  const CVector center = *hero->GetPosition();
  const int x = (int)std::floor(center.X / cell), y = (int)std::floor(center.Y / cell);
  // the grid is fixed to the world, so it can lag the hero by a metre
  if (!lastTime || std::abs(x - lastX) >= 4 || std::abs(y - lastY) >= 4 ||
      GetTickCount() - lastTime > refreshTime) {
    Sample(map, (CTCCreatureNavigation *)hero->GetTC(TCI_NAVIGATION), center, x, y);
    lastX = x;
    lastY = y;
    lastTime = GetTickCount();
  }

  WorldPick::Camera camera;
  if (!WorldPick::ReadCamera(camera))
    return;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const Gizmo::View view = {camera, display.x, display.y};
  ImDrawList *draw = ImGui::GetBackgroundDrawList();
  const Gizmo::Vec3 up = {0, 0, wallHeight};
  for (const Wall &wall : walls) {
    WorldPick::Point a, b, c, d;
    if (!Gizmo::ToScreen(view, wall.a, a) || !Gizmo::ToScreen(view, wall.b, b) ||
        !Gizmo::ToScreen(view, wall.b + up, c) || !Gizmo::ToScreen(view, wall.a + up, d))
      continue;
    // far walls fade out, so they don't pile up into a solid red
    const float dx = wall.a.x - center.X, dy = wall.a.y - center.Y;
    const float close = 1.0f - std::sqrt(dx * dx + dy * dy) / (reach * cell);
    const float fade = close > 0.5f ? 1.0f : close > 0.0f ? close * 2.0f : 0.0f;
    draw->AddQuadFilled({a.x, a.y}, {b.x, b.y}, {c.x, c.y}, {d.x, d.y},
                        IM_COL32(255, 60, 60, (int)(45 * fade)));
    draw->AddLine({a.x, a.y}, {b.x, b.y}, IM_COL32(255, 80, 80, (int)(230 * fade)), 1.5f);
  }
}
