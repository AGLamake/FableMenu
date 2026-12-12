#include "MenuCommon.h"
#include "MakeParts.h"
#include "../../fable/GameAccess.h"
#include "../BuildGhost.h"
#include "../Gizmo.h"
#include "../HeroPreview.h"
#include "../Placement.h"
#include "../ui/Cards.h"
#include "../ThingTransform.h"
#include "../WorldPick.h"

namespace {

// creatures, buildings, other objects
constexpr int pickTypes[] = {1, 3, 5};
// how far from the cursor a click still takes a thing, in pixels
constexpr float pickRadius = 40.0f;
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

bool ToMenu(const WorldPick::Camera &camera, CThing *thing, WorldPick::Point &out) {
  const CVector *pos = thing->GetPosition();
  WorldPick::Point screen;
  if (!pos || !WorldPick::Project(camera, pos->X, pos->Y, pos->Z, screen))
    return false;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  out = WorldPick::ToDisplay(camera, screen, display.x, display.y);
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

void Pick(const WorldPick::Camera &camera) {
  std::vector<CThing *> things;
  std::vector<int> types;
  std::vector<WorldPick::Point> points;
  for (int type : pickTypes) {
    for (CThing *thing : GetRegionThings(type)) {
      WorldPick::Point point;
      if (thing == HeroPreview::Thing() || !ToMenu(camera, thing, point))
        continue;
      things.push_back(thing);
      types.push_back(type);
      points.push_back(point);
    }
  }
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  const int index = WorldPick::Nearest(points, {mouse.x, mouse.y}, pickRadius);
  if (index >= 0)
    Select(things[index], types[index]);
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
  WorldActions::QueueOnThing(picked.thing, [name = picked.name](CWorld *, CThing *thing) {
    // someone may have taken it meanwhile
    if (!CanDelete(thing))
      return;
    LogInfo("Deleting %s", name.c_str());
    Placement::Deleted(thing);
    // not Kill(true), that one would record the thing as dead for good
    thing->Kill(false);
  });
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
  if (ghost) {
    ModeKeys();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    DrawGizmo({camera, display.x, display.y}, ghost);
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

  if (!onGizmo && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::GetIO().WantCaptureMouse)
    Pick(camera);
  if (!picked.thing)
    return;

  WorldPick::Point point;
  if (ToMenu(camera, picked.thing, point)) {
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
