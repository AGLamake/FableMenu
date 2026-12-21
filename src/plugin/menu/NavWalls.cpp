#include "MenuCommon.h"
#include "../Gizmo.h"
#include "../NavWallGrid.h"
#include "../ThingTransform.h"
#include "../WorldPick.h"
#include "../../fable/ThingComponents/CreatureNavigation.h"
#include "../../fable/WorldMap.h"
#include <memory>
#include <mutex>

using namespace NavWalls;

namespace {

constexpr float wallHeight = 1.2f;
// a step that takes the walls along, in grid cells: the grid is fixed to the
// world, so it can lag the hero by a metre
constexpr int step = 4;
// doors and things change even when the hero stands still
constexpr DWORD refreshTime = 2000;

struct Sphere {
  CVector center;
  float radius;
};

// found in the world update, drawn from the D3D thread
std::mutex mutex;
std::vector<Wall> walls;
std::vector<Wall> faint;
CVector heroPos;

// the world update only
std::vector<Wall> found;
std::vector<Wall> hidden;
std::vector<Wall> foundFaint;
std::vector<CThing *> regionThings;
int lastX = 0, lastY = 0;
DWORD lastTime = 0;
bool sampled = false;

// buildings and objects that may be the visible reason of a closed cell
std::vector<Sphere> Things(const CVector &center) {
  std::vector<Sphere> result;
  for (int type : {3, 5}) {
    GetRegionThings(type, regionThings);
    for (CThing *thing : regionThings) {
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

void Sample(CWorldMap *map, CTCCreatureNavigation *navigation, const CVector &center, int x, int y) {
  auto passable = [&](int cx, int cy) { return map->IsPosPassable(cx, cy); };
  auto height = [&](float px, float py) {
    CVector pos(px, py, center.Z);
    return navigation->FindPosZAt(&pos);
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
  // too big for the game's stack
  const auto grid = std::make_unique<Grid<decltype(passable)>>(x, y, passable);
  grid->Trace(height, explained, found, &hidden);
  // walls at things and drops may be seen or not, so they stay as a faint hint
  RunOn(found, hidden, runOn, &foundFaint);
}

// whose walls are to be shown, null while there is nobody
CThing *WalledHero() {
  CWorld *wrld = GetMenu().m_bShowNavWalls && DeveloperMode() ? Game::World() : nullptr;
  return wrld && !wrld->isLoadRegion() && !wrld->isLoadSave() ? Game::Hero() : nullptr;
}

} // namespace

void UpdateNavWalls() {
  CThing *hero = WalledHero();
  CWorldMap *map = hero ? CThing::GetWorldMap() : nullptr;
  const CVector *position = map ? hero->GetPosition() : nullptr;
  if (!position || !hero->HasTC(TCI_NAVIGATION)) {
    if (sampled) {
      std::lock_guard<std::mutex> lock(mutex);
      walls.clear();
      faint.clear();
      sampled = false;
    }
    return;
  }

  const CVector center = *position;
  const int x = (int)std::floor(center.X / cell), y = (int)std::floor(center.Y / cell);
  const bool sample = !sampled || std::abs(x - lastX) >= step || std::abs(y - lastY) >= step ||
                      GetTickCount() - lastTime > refreshTime;
  if (sample) {
    Sample(map, (CTCCreatureNavigation *)hero->GetTC(TCI_NAVIGATION), center, x, y);
    lastX = x;
    lastY = y;
    lastTime = GetTickCount();
    sampled = true;
  }

  std::lock_guard<std::mutex> lock(mutex);
  heroPos = center;
  if (sample) {
    walls.swap(found);
    faint.swap(foundFaint);
  }
}

void FableMenu::DrawNavWalls() {
  if (!WalledHero())
    return;
  std::lock_guard<std::mutex> lock(mutex);
  if (walls.empty() && faint.empty())
    return;

  WorldPick::Camera camera;
  if (!WorldPick::ReadCamera(camera))
    return;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImDrawList *draw = ImGui::GetBackgroundDrawList();
  auto drawWall = [&](const Wall &wall, float strength) {
    const float corners[4][3] = {{wall.a.x, wall.a.y, wall.a.z},
                                 {wall.b.x, wall.b.y, wall.b.z},
                                 {wall.b.x, wall.b.y, wall.b.z + wallHeight},
                                 {wall.a.x, wall.a.y, wall.a.z + wallHeight}};
    // the part in front of the camera is drawn, so a wall beside the hero does not vanish
    WorldPick::Point shape[8];
    const int count = WorldPick::ProjectPolygon(camera, corners, 4, shape);
    if (count < 3)
      return;
    ImVec2 points[8];
    for (int i = 0; i < count; ++i) {
      const WorldPick::Point p = WorldPick::ToDisplay(camera, shape[i], display.x, display.y);
      points[i] = {p.x, p.y};
    }
    // far walls fade out softly, so they neither pile up into a solid red nor end with a cut
    const float dx = wall.a.x - heroPos.X, dy = wall.a.y - heroPos.Y;
    const float close = 1.0f - std::sqrt(dx * dx + dy * dy) / (reach * cell);
    const float fade = close > 0.7f ? 1.0f : close > 0.0f ? close / 0.7f : 0.0f;
    draw->AddConvexPolyFilled(points, count, IM_COL32(255, 60, 60, (int)(80 * fade * strength)));
    const ImU32 line = IM_COL32(255, 80, 80, (int)(230 * fade * strength));
    if (count == 4) {
      draw->AddLine(points[0], points[1], line, 2.0f);
      draw->AddLine(points[3], points[2], IM_COL32(255, 120, 120, (int)(150 * fade * strength)), 1.5f);
    } else {
      // cut at the camera: outline what is left
      draw->AddPolyline(points, count, line, ImDrawFlags_Closed, 1.5f);
    }
  };
  for (const Wall &wall : faint)
    drawWall(wall, 0.35f);
  for (const Wall &wall : walls)
    drawWall(wall, 1.0f);
}
