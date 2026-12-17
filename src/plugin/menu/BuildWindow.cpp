#include "MenuCommon.h"
#include "SearchList.h"
#include "MakeParts.h"
#include "../BuildGhost.h"
#include "../ui/Strings.h"
#include "../BuildList.h"
#include "../Placement.h"
#include "../PlacementList.h"

bool buildWindowOpen = false;

namespace {

constexpr float degrees = 57.2957795f;

struct Catalog {
  std::vector<BuildList::Item> items;
  std::vector<int> shown;
  std::string shownFilter;
  bool shownHidden = false;
  SearchFilter filter;
  int generation = -1;
};
Catalog objects, buildings, creatures;

std::string ghostName;
std::string ghostLabel;
// how the game turned the preview when it was created
RHSet ghostOrientation;
float distance = 6.0f;
float heading = 0.0f;
bool failed = false;
bool follow = true;
// the preview goes after the mouse until a click
bool aiming = false;
// chosen but not created yet, since it may crash the game
BuildList::Item risky;
bool riskyCreature = false;

// the preview at that place, turned as chosen
ThingTransform::State GhostAt(const CVector &position) {
  const CVector &f = ghostOrientation.Forward, &u = ghostOrientation.Up;
  const Gizmo::Vec3 turnedForward = Gizmo::Rotate({f.X, f.Y, f.Z}, {0, 0, 1}, heading / degrees);
  const Gizmo::Vec3 turnedUp = Gizmo::Rotate({u.X, u.Y, u.Z}, {0, 0, 1}, heading / degrees);

  ThingTransform::State state;
  state.position = position;
  state.orientation.Forward = CVector(turnedForward.x, turnedForward.y, turnedForward.z);
  state.orientation.Up = CVector(turnedUp.x, turnedUp.y, turnedUp.z);
  return state;
}

// in front of the camera
ThingTransform::State GhostState() {
  const CVector forward = TheCamera->GetMatrix().forward;
  const CVector camera = TheCamera->pos;
  const Gizmo::Vec3 at =
      BuildList::InFront({camera.X, camera.Y, camera.Z}, {forward.X, forward.Y, forward.Z}, distance);
  return GhostAt(CVector(at.x, at.y, at.z));
}

void Choose(const BuildList::Item &item, bool creature) {
  const CVector forward = TheCamera->GetMatrix().forward;
  const CVector camera = TheCamera->pos;
  const Gizmo::Vec3 at =
      BuildList::InFront({camera.X, camera.Y, camera.Z}, {forward.X, forward.Y, forward.Z}, distance);
  follow = true;
  aiming = false;
  failed = !BuildGhost::Start(item.name, creature, CVector(at.x, at.y, at.z));
  ghostName = item.name;
  ghostLabel = item.label;
  ThingTransform::State state;
  if (!failed && ThingTransform::Read(BuildGhost::Thing(), state))
    ghostOrientation = state.orientation;
  else {
    ghostOrientation.Forward = CVector(0, 1, 0);
    ghostOrientation.Up = CVector(0, 0, 1);
  }
}

void Place() {
  const bool creature = BuildGhost::IsCreature();
  ThingTransform::State state = GhostState();
  CThing *ghost = BuildGhost::Thing();
  if (ghost && !ThingTransform::CanWrite(ghost))
    ReadPosition(ghost, state.position);
  else if (ghost && !follow)
    ThingTransform::Read(ghost, state);
  WorldActions::Queue([state, creature](CWorld *) {
    // gone, or already placed by the press before this one
    if (!BuildGhost::Thing())
      return;
    if (CThing *thing = BuildGhost::Place(state)) {
      SelectThing(thing, creature ? 1 : 5);
      Placement::Placed(thing, creature ? 1 : 5);
    } else {
      failed = true;
    }
  });
}

void DrawLayout() {
  if (!ImGui::CollapsingHeader(GetLang().ReadString("Build", "layout", "Layout file").c_str()))
    return;
  static char name[fileNameSize] = {};
  static bool named = false;
  static int result = 0;
  if (!named && !Placement::Name().empty()) {
    strncpy_s(name, Placement::Name().c_str(), _TRUNCATE);
    named = true;
  }
  ImGui::PushItemWidth(180);
  ImGui::InputText(GetLang().ReadString("Build", "layout_name", "Name").c_str(), name, sizeof(name));
  ImGui::PopItemWidth();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Build", "layout_help",
      "Everything placed, moved and deleted with the editor is kept in FableMenu\\maps. Placed things are not written to the savegame: save the layout, or they are gone after a restart.").c_str());

  const bool valid = PlacementList::ValidName(name);
  ImGui::BeginDisabled(!valid);
  const std::string &save = GetLang().ReadString("Build", "save", "Save");
  // writing over another layout is asked about
  const bool other = Placement::Name() != name && Placement::Exists(name);
  if (other ? ConfirmButton(save.c_str(), GetLang().ReadString("Build", "overwrite",
                                                               "Replace the existing file?").c_str())
            : ImGui::Button(save.c_str()))
    result = Placement::Save(name) ? 1 : 2;
  ImGui::SameLine();
  const std::string &load = GetLang().ReadString("Build", "load", "Load");
  if (Placement::Unsaved() ? ConfirmButton(load.c_str(), GetLang().ReadString("Build", "discard",
                                               "Unsaved changes of the layout will be lost. Continue?").c_str())
                           : ImGui::Button(load.c_str()))
    result = Placement::Load(name) ? 3 : 4;
  ImGui::EndDisabled();

  if (ImGui::Checkbox(GetLang().ReadString("Build", "apply", "Apply when a region loads").c_str(),
                      &SettingsMgr->bApplyLayout))
    SettingsMgr->SaveLayout();
  ImGui::Text(GetLang().ReadString("Build", "entries", "Entries: %d").c_str(), Placement::Count());
  if (Placement::Unsaved()) {
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f), "%s", GetLang().ReadString("Build", "unsaved", "not saved").c_str());
  }
  if (result == 1)
    ImGui::TextUnformatted(GetLang().ReadString("Build", "saved", "Saved.").c_str());
  else if (result == 2)
    ImGui::TextUnformatted(GetLang().ReadString("Build", "save_failed", "Could not write the file.").c_str());
  else if (result == 3)
    ImGui::TextUnformatted(GetLang().ReadString("Build", "loaded", "Loaded.").c_str());
  else if (result == 4)
    ImGui::TextUnformatted(GetLang().ReadString("Build", "load_failed", "No such file.").c_str());
}

void DrawCatalog(Catalog &catalog, const std::map<std::string, Translation> &dir, bool creature) {
  const bool reload = catalog.generation != dictionaryGeneration;
  if (reload) {
    catalog.items = BuildList::Make(dir);
    for (BuildList::Item &item : catalog.items)
      item.search = ToLowerUTF8(item.search.c_str());
    catalog.generation = dictionaryGeneration;
  }
  ImGui::Text("%s", GetLang().ReadString("Build", "search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  catalog.filter.Draw("##buildsearch");
  ImGui::PopItemWidth();
  if (reload || catalog.shownFilter != catalog.filter.Text() || catalog.shownHidden != HideCrashing()) {
    catalog.shownFilter = catalog.filter.Text();
    catalog.shownHidden = HideCrashing();
    catalog.shown.clear();
    for (int i = 0; i < (int)catalog.items.size(); ++i)
      if (catalog.filter.Pass(catalog.items[i].search) && !(catalog.items[i].crashes && catalog.shownHidden))
        catalog.shown.push_back(i);
  }

  ImGui::BeginChild("##buildlist", {0, 240}, true);
  ImGuiListClipper clipper;
  clipper.Begin((int)catalog.shown.size());
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const BuildList::Item &item = catalog.items[catalog.shown[row]];
      ImGui::PushID(catalog.shown[row]);
      const bool selected = (BuildGhost::Thing() && ghostName == item.name) || risky.name == item.name;
      if (item.crashes)
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.45f, 0.45f, 1.f));
      if (ImGui::Selectable(item.label.c_str(), selected)) {
        risky = {};
        if (item.crashes && !AskSkipped("crash")) {
          BuildGhost::Cancel();
          risky = item;
          riskyCreature = creature;
        } else {
          Choose(item, creature);
        }
      }
      if (item.crashes)
        ImGui::PopStyleColor();
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s%s%s", item.name.c_str(), item.note.empty() ? "" : "\n", item.note.c_str());
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
}

void DrawGhostControls() {
  CThing *ghost = BuildGhost::Thing();
  if (!ghost && !risky.name.empty()) {
    ImGui::TextUnformatted(risky.label.c_str());
    ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f),
                       "%s", GetLang().ReadString("Build", "risky", "It is known to crash the game.").c_str());
    static bool never = false;
    NeverAskBox(never);
    if (ImGui::Button(GetLang().ReadString("Build", "risky_create", "Create anyway").c_str())) {
      LogWarning("Creating %s, marked as crashing the game", risky.name.c_str());
      if (never)
        SkipAsking("crash");
      never = false;
      Choose(risky, riskyCreature);
      risky = {};
    }
    return;
  }
  if (!ghost) {
    if (failed)
      ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f),
                         "%s", GetLang().ReadString("Build", "failed", "The game did not create it.").c_str());
    else
      ImGui::TextWrapped("%s", GetLang().ReadString("Build", "choose",
                                              "Choose from the list to see it in front of the camera.").c_str());
    return;
  }
  ImGui::TextUnformatted(ghostLabel.c_str());
  if (aiming) {
    ImGui::TextWrapped("%s", NewMenuText("NewMenu", "make_aim").c_str());
    if (ImGui::Button(GetLang().ReadString("Build", "cancel", "Cancel (Esc)").c_str()))
      BuildGhost::Cancel();
    return;
  }
  const bool moves = ThingTransform::CanWrite(ghost);
  ImGui::BeginDisabled(!moves);
  if (ImGui::Checkbox(GetLang().ReadString("Build", "follow", "Follow the camera").c_str(), &follow) && follow) {
    // keep the way it was turned with the rings
    ThingTransform::State state;
    if (ThingTransform::CanRotate(ghost) && ThingTransform::Read(ghost, state)) {
      ghostOrientation = state.orientation;
      heading = 0;
    }
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Build", "follow_help",
      "Drag an arrow or a ring on the preview and it stays there, so you can fly around and adjust it. Tick again to bring it back in front of the camera.").c_str());
  ImGui::BeginDisabled(!follow);
  ImGui::PushItemWidth(180);
  ImGui::SliderFloat(GetLang().ReadString("Build", "distance", "Distance").c_str(), &distance, 1.0f, 40.0f, "%.1f");
  ImGui::BeginDisabled(!ThingTransform::CanRotate(ghost));
  ImGui::SliderFloat(GetLang().ReadString("Build", "turn", "Turn").c_str(), &heading, -180.0f, 180.0f, "%.0f");
  ImGui::EndDisabled();
  ImGui::PopItemWidth();
  ImGui::EndDisabled();
  if (moves)
    DrawGizmoOptions(ghost);
  else
    ImGui::TextWrapped("%s", GetLang().ReadString("Build", "stays",
                                            "This one does not follow the camera, it appears where it was chosen.").c_str());

  const bool keys = !ImGui::GetIO().WantTextInput;
  if (ImGui::Button(GetLang().ReadString("Build", "place", "Place (Enter)").c_str()) ||
      (keys && ImGui::IsKeyPressed(ImGuiKey_Enter, false))) {
    Place();
    return;
  }
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("Build", "cancel", "Cancel (Esc)").c_str()) ||
      (keys && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
    BuildGhost::Cancel();
}

} // namespace

void HoldGhost() { follow = false; }

float &BuildDistance() { return distance; }
float &BuildHeading() { return heading; }
bool BuildFollows() { return follow; }

void SetBuildFollows(bool on) {
  // keep the way it was turned with the rings
  ThingTransform::State state;
  CThing *ghost = BuildGhost::Thing();
  if (on && !follow && ghost && ThingTransform::CanRotate(ghost) && ThingTransform::Read(ghost, state)) {
    ghostOrientation = state.orientation;
    heading = 0;
  }
  follow = on;
  if (on)
    aiming = false;
}

void PlaceByMouse(const BuildList::Item &item, bool creature) {
  if (!TheCamera)
    return;
  buildWindowOpen = true;
  risky = {};
  StopPickingGround();
  Choose(item, creature);
  follow = false;
  aiming = !failed;
}

bool BuildAiming() { return aiming && BuildGhost::Thing(); }

void AimBuildGhost(const CVector &at, bool settle) {
  CThing *ghost = BuildGhost::Thing();
  if (!ghost)
    return;
  if (ThingTransform::CanWrite(ghost))
    ThingTransform::Write(ghost, GhostAt(at));
  // one that cannot be moved is made again where it was clicked
  else if (settle)
    failed = !BuildGhost::Start(ghostName, BuildGhost::IsCreature(), at);
  if (settle)
    aiming = follow = false;
}

void DrawBuildWindow() {
  // without its window there is nothing to place the preview with
  if (!buildWindowOpen && BuildAiming())
    BuildGhost::Cancel();
  if (!buildWindowOpen || !TheCamera)
    return;
  CWorld *world = Game::World();
  if (!world || world->isLoadRegion() || world->isLoadSave())
    return;

  // the preview follows the camera even with the window folded
  CThing *ghost = BuildGhost::Thing();
  if (ghost && follow && ThingTransform::CanWrite(ghost))
    ThingTransform::Write(ghost, GhostState());

  ImGui::SetNextWindowSize(ImVec2(360, 0), ImGuiCond_FirstUseEver);
  const std::string title = GetLang().ReadString("Build", "title", "Building") + "##build";
  if (ImGui::Begin(title.c_str(), &buildWindowOpen)) {
    if (ImGui::BeginTabBar("##buildtabs")) {
      if (ImGui::BeginTabItem(GetLang().ReadString("Build", "objects", "Objects").c_str())) {
        DrawCatalog(objects, object_dir, false);
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem(GetLang().ReadString("Build", "buildings", "Buildings").c_str())) {
        DrawCatalog(buildings, building_dir, false);
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem(GetLang().ReadString("Build", "creatures", "Creatures").c_str())) {
        DrawCatalog(creatures, crt_dir, true);
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    ImGui::Separator();
    DrawGhostControls();
    ImGui::Separator();
    DrawLayout();
  }
  ImGui::End();
}
