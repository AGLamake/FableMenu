#include "MenuCommon.h"
#include "../WorldPick.h"

namespace {

// creatures, buildings, other objects
constexpr int pickTypes[] = {1, 3, 5};
// how far from the cursor a click still takes a thing, in pixels
constexpr float pickRadius = 40.0f;

struct Picked {
  CThing *thing = nullptr;
  int type = 0;
  std::string name;
};

Picked picked;
FableMenu::CreatureDataWindow pickedCreature;
bool pickedObjectOpen = false;

std::string ThingName(CThing *thing, int type) {
  const CDefString defName = thing->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, defName.tablePos);
  const char *name = buffer.GetStringData();
  if (!name)
    return "?";
  auto result = findValue(type == 1 ? crt_dir : object_dir, name);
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

void Pick(const WorldPick::Camera &camera) {
  std::vector<CThing *> things;
  std::vector<int> types;
  std::vector<WorldPick::Point> points;
  for (int type : pickTypes) {
    for (CThing *thing : GetRegionThings(type)) {
      WorldPick::Point point;
      if (!ToMenu(camera, thing, point))
        continue;
      things.push_back(thing);
      types.push_back(type);
      points.push_back(point);
    }
  }
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  const int index = WorldPick::Nearest(points, {mouse.x, mouse.y}, pickRadius);
  if (index < 0)
    return;
  picked.thing = things[index];
  picked.type = types[index];
  picked.name = ThingName(picked.thing, picked.type);
  pickedCreature = {};
  pickedCreature.creature = picked.type == 1 ? picked.thing : nullptr;
  pickedCreature.isOpen = picked.type == 1;
  pickedObjectOpen = picked.type != 1;
}

} // namespace

// Editor camera only: a click in the world (not on a menu window) takes the
// thing nearest to the cursor and opens its card
void FableMenu::DrawWorldPick() {
  if (picked.thing && !RegionThing(picked.thing, picked.type))
    picked = {};
  if (!FreeCamera::EditorMode() || !m_bIsActive) {
    picked = {};
    return;
  }
  WorldPick::Camera camera;
  if (!WorldPick::ReadCamera(camera))
    return;

  if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::GetIO().WantCaptureMouse)
    Pick(camera);
  if (!picked.thing)
    return;

  WorldPick::Point point;
  if (ToMenu(camera, picked.thing, point)) {
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    const ImVec2 at(point.x, point.y);
    draw->AddCircleFilled(at, 4.0f, IM_COL32(255, 210, 60, 255));
    const ImVec2 textAt(at.x + 8.0f, at.y - ImGui::GetTextLineHeight() * 0.5f);
    draw->AddText({textAt.x + 1, textAt.y + 1}, IM_COL32(0, 0, 0, 200), picked.name.c_str());
    draw->AddText(textAt, IM_COL32(255, 230, 120, 255), picked.name.c_str());
  }

  const std::string title = picked.name + "##picked";
  if (picked.type == 1)
    DrawCreatureData(title.c_str(), pickedCreature);
  else if (pickedObjectOpen)
    DrawObjectData(title.c_str(), picked.thing, &pickedObjectOpen);
}
