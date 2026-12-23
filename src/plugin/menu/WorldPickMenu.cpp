#include "MenuCommon.h"
#include "MakeParts.h"
#include "../../fable/GameAccess.h"
#include "../../fable/WorldMap.h"
#include "../BuildGhost.h"
#include "../ui/Strings.h"
#include "../ui/Theme.h"
#include "../Gizmo.h"
#include "../HeroPreview.h"
#include "../Placement.h"
#include "../PickShape.h"
#include "../ThingGlow.h"
#include "../ui/Cards.h"
#include "../ThingTransform.h"
#include "../WorldPick.h"
#include "../../gui/log.h"
#include <chrono>

namespace {

// creatures, buildings, other objects
constexpr int pickTypes[] = {1, 3, 5};
// with nothing under the cursor a thing this far from it still counts, in pixels
constexpr float pickSlack = 8.0f;
// a thing with no shape to test is caught only this close to its middle
constexpr float unknownReach = 14.0f;
// a far or a small thing is never harder to hit than this
constexpr float smallestPick = 8.0f;
// the most a big thing takes around its middle, so it does not cover all beside
constexpr float pickReachLimit = 150.0f;
// the bounding sphere is wider than the thing itself
constexpr float boundsFill = 0.85f;
// a creature's half width to its height
constexpr float creatureWidth = 0.22f;
// how long the ray under the cursor is, and how much wider than its bounding
// sphere a thing is still tested against it
constexpr float rayReach = 200.0f;
constexpr float rayMargin = 1.2f;
constexpr float creatureReach = 1.2f;
// gizmo size and how close the cursor must be to grab a handle, in pixels
constexpr float gizmoSize = 90.0f;
constexpr float grabRadius = 7.0f;
constexpr int ringSegments = 48;
constexpr size_t historyLimit = 100;
constexpr float degrees = 57.2957795f;

struct Picked {
  CThing *thing = nullptr;
  int type = 0;
  std::string name;
  // for the button, deleting checks it again
  bool deletable = false;
};

Picked picked;
// waiting for a point of the ground, see PickGround
std::function<void(const CVector &)> groundWanted;
// the windows of the old menu, the new one has cards
FableMenu::CreatureDataWindow pickedCreature;
FableMenu::ObjectDataWindow pickedObject;

enum class Mode { Move, Rotate };

struct Settings {
  Mode mode = Mode::Move;
  bool local = false;
  bool snap = false;
  float moveStep = 0.5f;
  float angleStep = 15.0f;
} gizmo;

struct Drag {
  CThing *thing = nullptr;
  int axis = -1;
  ThingTransform::State start;
  Gizmo::Vec3 direction;
  WorldPick::Point from;
  WorldPick::Point previous;
  // move: the arrow on screen at the start; rotate: the ring's center
  WorldPick::Point origin, tip;
  float length = 0;
  float ringDirection = 1;
  float turn = 0;
} drag;

struct Undo {
  CThing *thing;
  int type;
  ThingTransform::State state;
};
std::vector<Undo> history;

Gizmo::Vec3 ToVec(const CVector &v) { return {v.X, v.Y, v.Z}; }
CVector ToCVector(Gizmo::Vec3 v) { return CVector(v.x, v.y, v.z); }

std::string ThingName(CThing *thing, int type) {
  const CDefString defName = thing->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, defName.tablePos);
  const char *name = buffer.GetStringData();
  if (!name)
    return "?";
  auto result = findValue(type == 1 ? crt_dir : type == 3 ? building_dir : object_dir, name);
  return isPairEmpty(result) ? name : result.second.translate;
}

bool ToMenu(const WorldPick::Camera &camera, const CVector &pos, WorldPick::Point &out) {
  WorldPick::Point screen;
  if (!WorldPick::Project(camera, pos.X, pos.Y, pos.Z, screen))
    return false;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  out = WorldPick::ToDisplay(camera, screen, display.x, display.y);
  return true;
}

// What the thing covers on the screen: a creature stands as a line from its
// feet to its head, the rest is a circle around its middle
bool ShapeOf(const WorldPick::Camera &camera, CThing *thing, int type, WorldPick::Shape &out) {
  const CVector *pos = thing->GetPosition();
  if (!pos)
    return false;
  const CVector feet = *pos;
  CVector center;
  float size = 0.0f;
  const bool bounds = ThingTransform::Bounds(thing, center, size) && size > 0.0f;
  if (!bounds)
    center = feet;
  CVector from = center, to = center;
  float width = size * boundsFill;
  if (type == 1) {
    float height = 2 * (center.Z - feet.Z);
    if (height < 0.3f)
      height = bounds ? 2 * size : 1.8f;
    width = (std::min)(bounds ? size : height, height * creatureWidth);
    from = feet;
    to = feet;
    from.Z += width;
    to.Z += height - width;
    size = width;
  }
  if (!ToMenu(camera, from, out.a) || !ToMenu(camera, to, out.b))
    return false;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  // from the game's window to the display of the menu
  const float pixels =
      WorldPick::ScreenRadius(camera, center.X, center.Y, center.Z, width) * display.x / (2 * camera.halfWidth);
  out.radius = (std::min)((std::max)(pixels, smallestPick), pickReachLimit);
  out.depth = WorldPick::Depth(camera, center.X, center.Y, center.Z);
  out.size = size;
  return true;
}

// Without its own card when the thing already has one open from a list
void Select(CThing *thing, int type, bool card = true) {
  picked.thing = thing;
  picked.type = type;
  picked.name = ThingName(picked.thing, picked.type);
  picked.deletable = CanDelete(picked.thing);
  ThingTransform::LogPhysics(picked.thing);
  const bool window = card && SettingsMgr->bOldMenu;
  pickedCreature = {};
  pickedCreature.creature = picked.type == 1 ? picked.thing : nullptr;
  pickedCreature.isOpen = window && picked.type == 1;
  pickedObject = {};
  pickedObject.isOpen = window && picked.type != 1;
  if (card && !SettingsMgr->bOldMenu)
    Cards::Open(thing, type);
}

// the ray of the world under a point of the menu
bool ScreenRay(const WorldPick::Camera &camera, ImVec2 at, WorldPick::Line &line) {
  const ImGuiIO &io = ImGui::GetIO();
  if (camera.halfWidth <= 0 || io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0)
    return false;
  // from the menu's display to the game's window
  const WorldPick::Point screen = {
      camera.centerX - camera.halfWidth + at.x * 2 * camera.halfWidth / io.DisplaySize.x,
      camera.centerY - camera.halfHeight + at.y * 2 * camera.halfHeight / io.DisplaySize.y};
  return WorldPick::Ray(camera, screen, line);
}

// The bounding sphere of a creature may leave its head out, so the ray is
// held against its whole height
bool NearCreature(const WorldPick::Line &line, const CVector &feet) {
  for (float up : {0.3f, 1.1f, 1.9f}) {
    if (WorldPick::NearRay(line, feet.X, feet.Y, feet.Z + up, creatureReach))
      return true;
  }
  return false;
}

// how the thing under the cursor was found, for the log
struct Found {
  const char *way = "";
  int tested = 0;
};

// the thing a click would take, nullptr for none. Things with a shape to test
// count only when the ray hits them, the rest by their rough shape
CThing *UnderMouse(const WorldPick::Camera &camera, int &type, Found &found) {
  WorldPick::Line line;
  if (!ScreenRay(camera, ImGui::GetIO().MousePos, line))
    return nullptr;
  float to[3];
  for (int i = 0; i < 3; ++i)
    to[i] = line.from[i] + line.way[i] * rayReach;
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  std::vector<CThing *> things;
  std::vector<int> types;
  std::vector<WorldPick::Shape> shapes;
  std::vector<const char *> ways;
  for (int type : pickTypes) {
    std::vector<CThing *> region = GetRegionThings(type);
    CThing *hero = Game::Hero();
    if (type == 1 && hero && std::find(region.begin(), region.end(), hero) == region.end())
      region.push_back(hero);
    for (CThing *thing : region) {
      if (thing == HeroPreview::Thing())
        continue;
      CVector center;
      float size = 0.0f;
      const bool bounds = ThingTransform::Bounds(thing, center, size) && size > 0.0f;
      const CVector *feet = thing->GetPosition();
      if (type == 1 && feet) {
        if (!NearCreature(line, *feet))
          continue;
      } else if (bounds && !WorldPick::NearRay(line, center.X, center.Y, center.Z, size * rayMargin)) {
        continue;
      }
      // by its triangles a thing this small on the screen could not be caught
      const bool drawn = !bounds || WorldPick::ScreenRadius(camera, center.X, center.Y, center.Z, size) *
                                            ImGui::GetIO().DisplaySize.x / (2 * camera.halfWidth) >=
                                        smallestPick;
      float point[3];
      PickShape::Way way;
      const PickShape::Result result = PickShape::Test(thing, type, drawn, line.from, to, point, way);
      ++found.tested;
      WorldPick::Shape shape;
      if (result == PickShape::Result::Hit)
        shape = {{mouse.x, mouse.y}, {mouse.x, mouse.y}, 1.0f,
                 WorldPick::Depth(camera, point[0], point[1], point[2]), 0.0f};
      else if (result == PickShape::Result::Miss || !ShapeOf(camera, thing, type, shape))
        continue;
      else if (type != 1) {
        shape.radius = (std::min)(shape.radius, unknownReach);
        // its near side, so a weapon on a back is not lost behind the body
        shape.depth -= shape.size;
      }
      things.push_back(thing);
      types.push_back(type);
      shapes.push_back(shape);
      ways.push_back(result != PickShape::Result::Hit ? "rough shape"
                     : way == PickShape::Way::Drawn   ? "drawn triangles"
                                                      : "game's shape");
    }
  }
  const int index = WorldPick::Under(shapes, {mouse.x, mouse.y}, pickSlack);
  if (index < 0)
    return nullptr;
  type = types[index];
  found.way = ways[index];
  return things[index];
}

void Pick(const WorldPick::Camera &camera) {
  int type = 0;
  // the hero has its own tab, a creature card is not for him
  Found found;
  if (CThing *thing = UnderMouse(camera, type, found))
    Select(thing, type, thing != Game::Hero());
}

// the name of the hovered thing beside the cursor
void HoverName(CThing *thing, int type) {
  if (!thing)
    return;
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  const std::string name = ThingName(thing, type);
  ImDrawList *draw = ImGui::GetForegroundDrawList();
  draw->AddText({mouse.x + 17.0f, mouse.y + 17.0f}, IM_COL32(0, 0, 0, 255), name.c_str());
  draw->AddText({mouse.x + 16.0f, mouse.y + 16.0f}, IM_COL32(120, 255, 120, 255), name.c_str());
}

// going over every thing of the region, so only now and then
CThing *Hovered(const WorldPick::Camera &camera, int &type) {
  static double checked = -1;
  static CThing *thing = nullptr;
  static int thingType = 0;
  static double slowest = 0;
  if (ImGui::GetTime() - checked > 0.1) {
    checked = ImGui::GetTime();
    CThing *const before = thing;
    Found found;
    const auto started = std::chrono::steady_clock::now();
    thing = UnderMouse(camera, thingType, found);
    const double took =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    slowest = (std::max)(slowest, took);
    if (thing && thing != before) {
      LogDebug("Pick: %s by %s, %d tested in %.2f ms, slowest since the last line %.2f ms",
               ThingName(thing, thingType).c_str(), found.way, found.tested, took, slowest);
      slowest = 0;
    }
  }
  type = thingType;
  return thing;
}

struct Lit {
  CThing *thing = nullptr;
  int type = 0;
};
// under the cursor and the one whose card is open
Lit hoverLight, pickedLight;

void Light(Lit &light, CThing *thing, int type) {
  if (light.thing == thing)
    return;
  if (thing && !RegionThing(thing, type))
    thing = nullptr;
  // a thing that left the region took its light with it
  if (light.thing && RegionThing(light.thing, light.type))
    ThingGlow::Off(light.thing, &light);
  light = {thing, type};
  if (thing)
    ThingGlow::On(thing, &light);
}

void LightsOff() {
  Light(hoverLight, nullptr, 0);
  Light(pickedLight, nullptr, 0);
}

// in place of the arrow while the mouse looks for a place
void Crosshair(const ImVec2 &at) {
  ImGui::SetMouseCursor(ImGuiMouseCursor_None);
  ImDrawList *draw = ImGui::GetForegroundDrawList();
  const float gap = 4.0f, arm = 13.0f;
  for (const ImVec2 &way : {ImVec2(1, 0), ImVec2(-1, 0), ImVec2(0, 1), ImVec2(0, -1)}) {
    const ImVec2 from(at.x + way.x * gap, at.y + way.y * gap), to(at.x + way.x * arm, at.y + way.y * arm);
    draw->AddLine(from, to, IM_COL32(0, 0, 0, 200), 4.0f);
    draw->AddLine(from, to, IM_COL32(255, 255, 255, 255), 2.0f);
  }
}

// the crosshair and a mark on the ground under it; false with the mouse over
// the menu or away from the ground
bool PointAtGround(const WorldPick::Camera &camera, CVector &at) {
  const ImGuiIO &io = ImGui::GetIO();
  if (io.WantCaptureMouse)
    return false;
  Crosshair(io.MousePos);
  if (camera.halfWidth <= 0 || io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0)
    return false;
  // from the menu's display to the game's window
  const WorldPick::Point screen = {
      camera.centerX - camera.halfWidth + io.MousePos.x * 2 * camera.halfWidth / io.DisplaySize.x,
      camera.centerY - camera.halfHeight + io.MousePos.y * 2 * camera.halfHeight / io.DisplaySize.y};
  CWorldMap *map = CThing::GetWorldMap();
  WorldPick::Line line;
  if (!map || !WorldPick::Ray(camera, screen, line))
    return false;
  const auto ground = [map](float x, float y, float &z) {
    CVector at(x, y, 0.0f);
    if (!map->GetMapNumberAt(&at))
      return false;
    z = map->GetGroundZ(&at);
    return true;
  };
  float hit[3];
  if (!WorldPick::GroundHit(line, ground, 150.0f, hit))
    return false;
  ImDrawList *draw = ImGui::GetBackgroundDrawList();
  WorldPick::Point point;
  if (WorldPick::Project(camera, hit[0], hit[1], hit[2], point)) {
    point = WorldPick::ToDisplay(camera, point, io.DisplaySize.x, io.DisplaySize.y);
    draw->AddCircle({point.x, point.y}, 9.0f, IM_COL32(255, 210, 60, 255), 0, 2.0f);
    draw->AddCircleFilled({point.x, point.y}, 3.0f, IM_COL32(255, 210, 60, 255));
  }
  at = CVector(hit[0], hit[1], hit[2]);
  return true;
}

// marks the ground under the cursor and takes it on a click
void GroundUnderMouse(const WorldPick::Camera &camera) {
  if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
    groundWanted = nullptr;
    return;
  }
  CVector at;
  if (PointAtGround(camera, at) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    const auto take = std::move(groundWanted);
    groundWanted = nullptr;
    take(at);
  }
}

// what to do while the preview goes after the mouse, at the top right
void AimNote() {
  const std::string &text = NewMenuText("NewMenu", "make_aim");
  const std::string &cancel = NewMenuText("NewMenu", "make_aim_cancel");
  const char *const key = "Esc";
  const float font = ImGui::GetFontSize(), gap = font * 0.4f, pad = font * 0.8f;
  const ImVec2 textSize = ImGui::CalcTextSize(text.c_str()), keySize = ImGui::CalcTextSize(key),
               cancelSize = ImGui::CalcTextSize(cancel.c_str());
  const float width = textSize.x + gap + keySize.x + font * 0.7f + gap + cancelSize.x + pad * 2;
  const ImVec2 from(ImGui::GetIO().DisplaySize.x - width - font, font);
  const ImVec2 to(from.x + width, from.y + textSize.y + pad * 1.4f);

  ImDrawList *draw = ImGui::GetForegroundDrawList();
  draw->AddRectFilled(from, to, ImGui::GetColorU32(ThemeColor::panel), 8.0f);
  draw->AddRect(from, to, ImGui::GetColorU32(ThemeColor::line), 8.0f);
  const float y = from.y + pad * 0.7f;
  float x = from.x + pad;
  draw->AddText({x, y}, ImGui::GetColorU32(ThemeColor::text), text.c_str());
  x += textSize.x + gap;
  draw->AddRectFilled({x, y - 1.0f}, {x + keySize.x + font * 0.7f, y + keySize.y + 1.0f},
                      ImGui::GetColorU32(ThemeColor::raised), 4.0f);
  draw->AddText({x + font * 0.35f, y}, ImGui::GetColorU32(ThemeColor::text), key);
  x += keySize.x + font * 0.7f + gap;
  draw->AddText({x, y}, ImGui::GetColorU32(ThemeColor::text), cancel.c_str());
}

// the preview follows the mouse over the ground, a click leaves it there
void AimPreview(const WorldPick::Camera &camera) {
  if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
    BuildGhost::Cancel();
    return;
  }
  AimNote();
  CVector at;
  if (PointAtGround(camera, at))
    AimBuildGhost(at, ImGui::IsMouseClicked(ImGuiMouseButton_Left));
}

void Remember(const ThingTransform::State &state) {
  if (history.size() >= historyLimit)
    history.erase(history.begin());
  history.push_back({picked.thing, picked.type, state});
}

void UndoLast() {
  while (!history.empty()) {
    const Undo last = history.back();
    history.pop_back();
    // things that left the region are skipped
    if (RegionThing(last.thing, last.type)) {
      WorldActions::QueueOnThing(last.thing, [last](CWorld *, CThing *thing) {
        ThingTransform::Write(thing, last.state);
        Placement::Moved(thing, last.type);
      });
      return;
    }
  }
}

void DeletePicked() {
  if (!CanDelete(picked.thing))
    return;
  DeleteThing(picked.thing, picked.name);
  history.erase(std::remove_if(history.begin(), history.end(),
                               [](const Undo &undo) { return undo.thing == picked.thing; }),
                history.end());
  picked = {};
  drag.axis = -1;
}

// World axes, or the thing's own: right, forward, up
void Axes(const ThingTransform::State &state, Gizmo::Vec3 axes[3]) {
  if (!gizmo.local) {
    axes[0] = {1, 0, 0};
    axes[1] = {0, 1, 0};
    axes[2] = {0, 0, 1};
    return;
  }
  Gizmo::Vec3 forward = ToVec(state.orientation.Forward);
  Gizmo::Vec3 up = ToVec(state.orientation.Up);
  Gizmo::Orthonormalize(forward, up);
  axes[0] = Gizmo::Cross(forward, up);
  axes[1] = forward;
  axes[2] = up;
}

// The ring around the axis as screen points; points behind the camera are
// left out with their segments
std::vector<std::pair<bool, WorldPick::Point>> Ring(const Gizmo::View &view, Gizmo::Vec3 center,
                                                    Gizmo::Vec3 axis, float radius) {
  Gizmo::Vec3 u, v;
  Gizmo::Across(axis, u, v);
  std::vector<std::pair<bool, WorldPick::Point>> points(ringSegments + 1);
  for (int i = 0; i <= ringSegments; ++i) {
    const float angle = 6.2831853f * i / ringSegments;
    points[i].first = Gizmo::ToScreen(view, Gizmo::RingPoint(center, u, v, radius, angle), points[i].second);
  }
  return points;
}

float RingDistance(const std::vector<std::pair<bool, WorldPick::Point>> &ring, WorldPick::Point p) {
  float best = 1e9f;
  for (size_t i = 1; i < ring.size(); ++i)
    if (ring[i - 1].first && ring[i].first)
      best = (std::min)(best, Gizmo::SegmentDistance(p, ring[i - 1].second, ring[i].second));
  return best;
}

ImU32 AxisColour(int axis, bool active) {
  static const ImU32 colours[3] = {IM_COL32(230, 70, 70, 255), IM_COL32(90, 210, 90, 255),
                                   IM_COL32(80, 130, 240, 255)};
  return active ? IM_COL32(255, 230, 80, 255) : colours[axis];
}

void Apply(const ThingTransform::State &state) {
  if (!ThingTransform::Write(drag.thing, state))
    drag.axis = -1;
  else if (drag.thing == picked.thing)
    Placement::Moved(picked.thing, picked.type);
}

// A value typed into the transform window
void Enter(const ThingTransform::State &before, const ThingTransform::State &state) {
  if (!ThingTransform::Valid(state))
    return;
  Remember(before);
  if (ThingTransform::Write(picked.thing, state))
    Placement::Moved(picked.thing, picked.type);
}

void UpdateDrag(WorldPick::Point mouse) {
  ThingTransform::State state = drag.start;
  if (gizmo.mode == Mode::Move) {
    float amount = Gizmo::AlongAxis(drag.origin, drag.tip, drag.length, drag.from, mouse);
    if (gizmo.snap)
      amount = Gizmo::Snap(amount, gizmo.moveStep);
    state.position = ToCVector(ToVec(drag.start.position) + drag.direction * amount);
  } else {
    drag.turn += Gizmo::ScreenTurn(drag.origin, drag.previous, mouse);
    drag.previous = mouse;
    float angle = drag.ringDirection * drag.turn;
    if (gizmo.snap && gizmo.angleStep > 0)
      angle = Gizmo::Snap(angle * degrees, gizmo.angleStep) / degrees;
    Gizmo::Vec3 forward = Gizmo::Rotate(ToVec(drag.start.orientation.Forward), drag.direction, angle);
    Gizmo::Vec3 up = Gizmo::Rotate(ToVec(drag.start.orientation.Up), drag.direction, angle);
    Gizmo::Orthonormalize(forward, up);
    state.orientation.Forward = ToCVector(forward);
    state.orientation.Up = ToCVector(up);
  }
  Apply(state);
}

// A drag of the picked thing can be undone, a drag of the building preview
// makes it stay where it is put
void Grab(CThing *thing, const ThingTransform::State &state) {
  drag.thing = thing;
  if (thing == picked.thing)
    Remember(state);
  else
    HoldGhost();
}

// Arrows or rings on the thing; true while the mouse is on a handle
// or dragging one, so the click does not pick another thing
bool DrawGizmo(const Gizmo::View &view, CThing *thing) {
  if (drag.thing != thing)
    drag.axis = -1;
  ThingTransform::State state;
  if (!ThingTransform::CanWrite(thing) || !ThingTransform::Read(thing, state)) {
    drag.axis = -1;
    return false;
  }
  if (!ThingTransform::CanRotate(thing))
    gizmo.mode = Mode::Move;
  const Gizmo::Vec3 center = ToVec(state.position);
  WorldPick::Point origin;
  const float length = Gizmo::WorldLength(view, center, gizmoSize);
  if (length <= 0 || !Gizmo::ToScreen(view, center, origin)) {
    drag.axis = -1;
    return false;
  }

  ImGuiIO &io = ImGui::GetIO();
  const WorldPick::Point mouse = {io.MousePos.x, io.MousePos.y};
  if (drag.axis >= 0) {
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
      UpdateDrag(mouse);
    else
      drag.axis = -1;
  }

  Gizmo::Vec3 axes[3];
  Axes(drag.axis >= 0 ? drag.start : state, axes);
  const bool canGrab = drag.axis < 0 && !io.WantCaptureMouse;
  int hovered = -1;
  float hoveredDistance = grabRadius;

  ImDrawList *draw = ImGui::GetBackgroundDrawList();
  const ImVec2 o(origin.x, origin.y);
  if (gizmo.mode == Mode::Move) {
    WorldPick::Point tips[3];
    bool shown[3];
    for (int i = 0; i < 3; ++i) {
      shown[i] = Gizmo::ToScreen(view, center + axes[i] * length, tips[i]);
      // an arrow looking at the camera cannot be dragged
      const float dx = tips[i].x - origin.x, dy = tips[i].y - origin.y;
      shown[i] = shown[i] && dx * dx + dy * dy > 16.0f;
      if (shown[i] && canGrab) {
        const float distance = Gizmo::SegmentDistance(mouse, origin, tips[i]);
        if (distance < hoveredDistance) {
          hoveredDistance = distance;
          hovered = i;
        }
      }
    }
    for (int i = 0; i < 3; ++i) {
      if (!shown[i])
        continue;
      const ImU32 colour = AxisColour(i, i == hovered || i == drag.axis);
      const ImVec2 tip(tips[i].x, tips[i].y);
      draw->AddLine(o, tip, colour, 3.0f);
      const float dx = tip.x - o.x, dy = tip.y - o.y;
      const float size = 10.0f / std::sqrt(dx * dx + dy * dy);
      const ImVec2 back(tip.x - dx * size * 1.6f, tip.y - dy * size * 1.6f);
      draw->AddTriangleFilled(tip, ImVec2(back.x - dy * size * 0.6f, back.y + dx * size * 0.6f),
                              ImVec2(back.x + dy * size * 0.6f, back.y - dx * size * 0.6f), colour);
    }
    if (hovered >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      drag.axis = hovered;
      drag.start = state;
      drag.direction = axes[hovered];
      drag.from = mouse;
      drag.origin = origin;
      drag.tip = tips[hovered];
      drag.length = length;
      Grab(thing, state);
    }
  } else {
    std::vector<std::pair<bool, WorldPick::Point>> rings[3];
    for (int i = 0; i < 3; ++i) {
      rings[i] = Ring(view, center, axes[i], length);
      if (canGrab) {
        const float distance = RingDistance(rings[i], mouse);
        if (distance < hoveredDistance) {
          hoveredDistance = distance;
          hovered = i;
        }
      }
    }
    for (int i = 0; i < 3; ++i) {
      const ImU32 colour = AxisColour(i, i == hovered || i == drag.axis);
      for (size_t s = 1; s < rings[i].size(); ++s)
        if (rings[i][s - 1].first && rings[i][s].first)
          draw->AddLine(ImVec2(rings[i][s - 1].second.x, rings[i][s - 1].second.y),
                        ImVec2(rings[i][s].second.x, rings[i][s].second.y), colour, 2.5f);
    }
    if (hovered >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      Gizmo::Vec3 u, v;
      Gizmo::Across(axes[hovered], u, v);
      WorldPick::Point pu, pv;
      if (Gizmo::ToScreen(view, center + u * length, pu) && Gizmo::ToScreen(view, center + v * length, pv)) {
        drag.axis = hovered;
        drag.start = state;
        drag.direction = axes[hovered];
        drag.from = drag.previous = mouse;
        drag.origin = origin;
        drag.ringDirection = Gizmo::RingDirection(origin, pu, pv);
        drag.turn = 0;
        Grab(thing, state);
      }
    }
  }
  return hovered >= 0 || drag.axis >= 0;
}

void DrawGizmoWindow() {
  ImGui::SetNextWindowSize(ImVec2(320, 0), ImGuiCond_FirstUseEver);
  const std::string title = GetLang().ReadString("Gizmo", "title", "Transform") + "##gizmo";
  if (!ImGui::Begin(title.c_str(), nullptr, ImGuiWindowFlags_NoFocusOnAppearing)) {
    ImGui::End();
    return;
  }
  ImGui::TextUnformatted(picked.name.c_str());
  ImGui::BeginDisabled(!picked.deletable);
  const bool remove = ImGui::Button(GetLang().ReadString("Gizmo", "delete", "Delete (Del)").c_str());
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Gizmo", "delete_help",
      "Removes the selected thing; this cannot be undone. The hero and held items cannot be removed. Things of the map come back when you return to the region; removing quest characters or items may break quests.").c_str());
  if (remove) {
    DeletePicked();
    ImGui::End();
    return;
  }
  if (!ThingTransform::CanWrite(picked.thing)) {
    ImGui::TextWrapped("%s", GetLang().ReadString("Gizmo", "cannot_move", "This thing cannot be moved here.").c_str());
    ImGui::End();
    return;
  }
  DrawGizmoOptions(picked.thing);
  const bool turns = ThingTransform::CanRotate(picked.thing);

  ImGui::Separator();
  ThingTransform::State state;
  if (ThingTransform::Read(picked.thing, state)) {
    const ThingTransform::State before = state;
    if (ImGui::InputFloat3(GetLang().ReadString("Gizmo", "position", "Position").c_str(), &state.position.X, "%.2f",
                           ImGuiInputTextFlags_EnterReturnsTrue))
      Enter(before, state);
    float heading = state.orientation.Forward.Heading() * degrees;
    ImGui::BeginDisabled(!turns);
    if (ImGui::InputFloat(GetLang().ReadString("Gizmo", "heading", "Heading").c_str(), &heading, 0, 0, "%.1f",
                          ImGuiInputTextFlags_EnterReturnsTrue)) {
      const float turn = heading / degrees - state.orientation.Forward.Heading();
      Gizmo::Vec3 forward = Gizmo::Rotate(ToVec(state.orientation.Forward), {0, 0, 1}, turn);
      Gizmo::Vec3 up = Gizmo::Rotate(ToVec(state.orientation.Up), {0, 0, 1}, turn);
      Gizmo::Orthonormalize(forward, up);
      state.orientation.Forward = ToCVector(forward);
      state.orientation.Up = ToCVector(up);
      Enter(before, state);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Gizmo", "fields_help",
        "Type a value and press Enter. Heading turns the thing around the vertical axis.").c_str());
  }

  ImGui::BeginDisabled(history.empty());
  if (ImGui::Button(GetLang().ReadString("Gizmo", "undo", "Undo (Ctrl+Z)").c_str()))
    UndoLast();
  ImGui::EndDisabled();
  ImGui::End();
}

void ModeKeys() {
  if (ImGui::GetIO().WantTextInput || ImGui::GetIO().KeyCtrl || drag.axis >= 0)
    return;
  if (ImGui::IsKeyPressed(ImGuiKey_W, false))
    gizmo.mode = Mode::Move;
  else if (ImGui::IsKeyPressed(ImGuiKey_E, false))
    gizmo.mode = Mode::Rotate;
}

void HandleKeys() {
  const ImGuiIO &io = ImGui::GetIO();
  if (io.WantTextInput)
    return;
  if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
    drag.axis = -1;
    UndoLast();
    return;
  }
  if (io.KeyCtrl || drag.axis >= 0)
    return;
  if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
    DeletePicked();
    return;
  }
  ModeKeys();
}

} // namespace

int GizmoMode() { return (int)gizmo.mode; }

void SetGizmoMode(int mode) {
  if (mode != (int)gizmo.mode)
    drag.axis = -1;
  gizmo.mode = (Mode)mode;
}

bool &GizmoLocal() { return gizmo.local; }
bool &GizmoSnap() { return gizmo.snap; }
float &GizmoMoveStep() { return gizmo.moveStep; }
float &GizmoAngleStep() { return gizmo.angleStep; }
bool CanUndoMove() { return !history.empty(); }
void UndoMove() { UndoLast(); }

void DrawGizmoOptions(CThing *thing) {
  int mode = (int)gizmo.mode;
  ImGui::RadioButton(GetLang().ReadString("Gizmo", "move", "Move (W)").c_str(), &mode, (int)Mode::Move);
  ImGui::SameLine();
  const bool turns = ThingTransform::CanRotate(thing);
  ImGui::BeginDisabled(!turns);
  ImGui::RadioButton(GetLang().ReadString("Gizmo", "rotate", "Rotate (E)").c_str(), &mode, (int)Mode::Rotate);
  ImGui::EndDisabled();
  if (!turns)
    ImGui::TextWrapped("%s", GetLang().ReadString("Gizmo", "move_only", "This thing can be moved but not turned.").c_str());
  if (mode != (int)gizmo.mode)
    drag.axis = -1;
  gizmo.mode = (Mode)mode;
  int local = gizmo.local ? 1 : 0;
  ImGui::RadioButton(GetLang().ReadString("Gizmo", "world", "World").c_str(), &local, 0);
  ImGui::SameLine();
  ImGui::RadioButton(GetLang().ReadString("Gizmo", "local", "Local").c_str(), &local, 1);
  gizmo.local = local != 0;

  ImGui::Checkbox(GetLang().ReadString("Gizmo", "snap", "Snap").c_str(), &gizmo.snap);
  ImGui::PushItemWidth(120);
  ImGui::InputFloat(GetLang().ReadString("Gizmo", "move_step", "Move step").c_str(), &gizmo.moveStep, 0.1f, 1.0f, "%.2f");
  ImGui::InputFloat(GetLang().ReadString("Gizmo", "angle_step", "Angle step").c_str(), &gizmo.angleStep, 5.0f, 15.0f, "%.0f");
  ImGui::PopItemWidth();
  gizmo.moveStep = (std::max)(gizmo.moveStep, 0.01f);
  gizmo.angleStep = (std::max)(gizmo.angleStep, 1.0f);
}

void DeleteThing(CThing *thing, const std::string &thingName) {
  WorldActions::QueueOnThing(thing, [name = thingName](CWorld *, CThing *thing) {
    // someone may have taken it meanwhile
    if (!CanDelete(thing))
      return;
    LogInfo("Deleting %s", name.c_str());
    Placement::Deleted(thing);
    // not Kill(true), that one would record the thing as dead for good
    thing->Kill(false);
  });
}

// The hero and whatever someone holds or wears stay
bool CanDelete(CThing *thing) {
  CPlayer *plr = Game::MainPlayer();
  CThing *hero = plr ? plr->GetCharacterThing() : nullptr;
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs || thing == hero)
    return false;
  std::vector<CThing *> holders = GetRegionThings(1);
  if (hero)
    holders.push_back(hero);
  for (const char *slot : {"CARRY_SLOT_PRIMARY_SHEATHE", "CARRY_SLOT_SECONDARY_SHEATHE",
                           "CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND"}) {
    CCharString name((char *)slot);
    const int index = defs->GetDefGlobalIndexFromName(&name);
    if (index < 0)
      continue;
    for (CThing *holder : holders) {
      CTCCarrying *carrying = (CTCCarrying *)holder->GetTC(TCI_CARRYING);
      if (carrying && carrying->GetThingInCarrySlot(index) == thing)
        return false;
    }
  }
  return true;
}

void SelectThing(CThing *thing, int type) {
  // a building from the object list is in its own list
  for (int other : pickTypes)
    if (RegionThing(thing, other))
      type = other;
  Select(thing, type);
}

void CardFocused(CThing *thing, bool &wasFocused) {
  const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
  const bool got = focused && !wasFocused;
  wasFocused = focused;
  if (!got || !FreeCamera::EditorMode() || thing == picked.thing || thing == HeroPreview::Thing() ||
      BuildGhost::Thing() || drag.axis >= 0)
    return;
  for (int type : pickTypes) {
    if (RegionThing(thing, type)) {
      Select(thing, type, false);
      return;
    }
  }
}

// Editor camera only: a click in the world (not on a menu window) takes the
// thing nearest to the cursor and opens its card; arrows and rings on it
// move and turn it
void FableMenu::DrawWorldPick() {
  if (picked.thing && !RegionThing(picked.thing, picked.type))
    picked = {};
  if (!FreeCamera::EditorMode() || !m_bIsActive) {
    picked = {};
    drag.axis = -1;
    StopWorldPick();
    return;
  }
  DrawBuildWindow();
  // while something is being placed, the arrows are on its preview and
  // clicks do not take other things
  CThing *ghost = BuildGhost::Thing();
  if (ghost)
    picked = {};
  WorldPick::Camera camera;
  if (!WorldPick::ReadCamera(camera))
    return;
  // the click is taken for the point, not for a thing under it
  if (groundWanted) {
    LightsOff();
    picked = {};
    drag.axis = -1;
    GroundUnderMouse(camera);
    return;
  }
  if (BuildAiming()) {
    LightsOff();
    drag.axis = -1;
    AimPreview(camera);
    return;
  }
  if (ghost) {
    LightsOff();
    ModeKeys();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (DrawGizmo({camera, display.x, display.y}, ghost))
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return;
  }

  bool onGizmo = false;
  // Del may leave nothing picked
  if (picked.thing)
    HandleKeys();
  if (picked.thing) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    onGizmo = DrawGizmo({camera, display.x, display.y}, picked.thing);
  } else {
    drag.axis = -1;
  }

  CThing *hovered = nullptr;
  int hoveredType = 0;
  if (onGizmo) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  } else if (!ImGui::GetIO().WantCaptureMouse) {
    hovered = Hovered(camera, hoveredType);
    if (hovered)
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
      Pick(camera);
  }
  Light(pickedLight, picked.thing, picked.type);
  Light(hoverLight, hovered == picked.thing ? nullptr : hovered, hoveredType);
  HoverName(hovered, hoveredType);
  if (!picked.thing)
    return;

  WorldPick::Point point;
  const CVector *at = picked.thing->GetPosition();
  if (at && ToMenu(camera, *at, point)) {
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    draw->AddCircleFilled(ImVec2(point.x, point.y), 4.0f, IM_COL32(255, 210, 60, 255));
    const ImVec2 textAt(point.x + 8.0f, point.y - ImGui::GetTextLineHeight() * 0.5f);
    draw->AddText({textAt.x + 1, textAt.y + 1}, IM_COL32(0, 0, 0, 200), picked.name.c_str());
    draw->AddText(textAt, IM_COL32(255, 230, 120, 255), picked.name.c_str());
  }

  DrawGizmoWindow();
  if (!SettingsMgr->bOldMenu)
    return;
  const std::string title = picked.name + "##picked";
  if (picked.type == 1)
    DrawCreatureData(title.c_str(), pickedCreature);
  else if (pickedObject.isOpen)
    DrawObjectData(title.c_str(), picked.thing, pickedObject);
}

void PickGround(std::function<void(const CVector &)> take) {
  BuildGhost::Cancel();
  groundWanted = std::move(take);
}

bool PickingGround() { return (bool)groundWanted; }

void StopPickingGround() { groundWanted = nullptr; }

void StopWorldPick() {
  LightsOff();
  groundWanted = nullptr;
  // one not put anywhere yet goes away
  if (BuildAiming())
    BuildGhost::Cancel();
}
