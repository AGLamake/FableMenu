#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Widgets.h"
#include "../../Bodyguards.h"
#include "../../BuildGhost.h"
#include "../../Favorites.h"
#include "../../FreeCamera.h"
#include "../../HeroPreview.h"
#include "../../Placement.h"
#include "../../PlacementList.h"
#include "../../menu/MakeParts.h"
#include "../../menu/SearchList.h"

// Making creatures, objects, buildings, effects and experience orbs, and the
// file and the mouse tools of what was placed

namespace {

const unsigned flags = FnInGame | FnPinnable;
const unsigned editorFlags = FnInGame;

enum Kind { CREATURE, OBJECT, BUILDING, EFFECT, KINDS };

// what is chosen of each kind, by its internal name
std::string chosen[KINDS];
int creatureId, objectId;
int creatureCount = 1;
bool advanced, follower, faded;
CVector place = {}, effectPlace = {};
int effectAttach = -1;
int orbExperience = 100;
char layoutName[fileNameSize] = {};
int layoutResult;

bool Editor() { return FreeCamera::EditorMode(); }

// where the thing goes: the typed place, or where the hero stands
CVector PlaceOrHero(const CVector &typed) {
  CVector at = typed;
  if (at.X == 0.0f && at.Y == 0.0f && at.Z == 0.0f)
    ReadPosition(Game::Hero(), at);
  return at;
}

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

void Warning(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f), "%s", text.c_str());
  ImGui::PopTextWrapPos();
}

struct Catalog {
  std::vector<BuildList::Item> items;
  int generation = -1;
  char find[64] = "";
};
Catalog catalogs[KINDS];

const std::vector<BuildList::Item> &Items(int kind) {
  Catalog &catalog = catalogs[kind];
  if (catalog.generation == dictionaryGeneration)
    return catalog.items;
  catalog.generation = dictionaryGeneration;
  if (kind == EFFECT) {
    catalog.items.clear();
    for (const char *name : szParticleList)
      catalog.items.push_back({name, name, "", name, false});
  } else {
    catalog.items = BuildList::Make(kind == CREATURE ? crt_dir : kind == OBJECT ? object_dir : building_dir);
  }
  for (BuildList::Item &item : catalog.items)
    item.search = ToLowerUTF8(item.search.c_str());
  return catalog.items;
}

const BuildList::Item *Chosen(int kind) {
  for (const BuildList::Item &item : Items(kind))
    if (item.name == chosen[kind])
      return &item;
  return nullptr;
}

// picking a creature or an object sets its id too
void Choose(int kind, const std::string &name) {
  chosen[kind] = name;
  if (kind == CREATURE)
    creatureId = DefIndex(name.c_str());
  else if (kind == OBJECT)
    objectId = DefIndex(name.c_str());
}

const char *const favoriteGroups[KINDS] = {"creatures", "objects", "buildings", "effects"};

void List(int kind) {
  Catalog &catalog = catalogs[kind];
  const std::vector<BuildList::Item> &items = Items(kind);
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputTextWithHint("##find", NewMenuText("NewMenu", "make_find").c_str(), catalog.find,
                           IM_ARRAYSIZE(catalog.find));
  const std::string lowered = ToLowerUTF8(catalog.find);
  std::vector<int> shown;
  for (int i = 0; i < (int)items.size(); ++i)
    if (items[i].search.find(lowered) != std::string::npos && !(items[i].crashes && HideCrashing()))
      shown.push_back(i);
  const char *const group = favoriteGroups[kind];
  Favorites::First(group, shown, [&items](int i) { return items[i].name; });
  if (shown.empty()) {
    Note(NewMenuText("NewMenu", "nothing_found"));
    return;
  }
  ImGui::BeginChild("##list", {0.0f, ListHeight((int)shown.size(), ImGui::GetTextLineHeightWithSpacing())});
  ImGuiListClipper clipper;
  clipper.Begin((int)shown.size());
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const BuildList::Item &item = items[shown[row]];
      ImGui::PushID(shown[row]);
      FavoriteStar(group, item.name, ImGui::GetTextLineHeight());
      ImGui::SameLine();
      if (item.crashes)
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.45f, 0.45f, 1.f));
      if (ImGui::Selectable(item.label.c_str(), item.name == chosen[kind]))
        Choose(kind, item.name);
      if (item.crashes)
        ImGui::PopStyleColor();
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s%s%s", item.name.c_str(), item.note.empty() ? "" : "\n", item.note.c_str());
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  ListDone();
}

// the building window holds the preview, it needs the editor camera
void MouseButton(int kind) {
  if (!DeveloperMode())
    return;
  const BuildList::Item *item = Chosen(kind);
  const std::string id = "mouse" + std::to_string(kind);
  ImGui::BeginDisabled(!Editor() || !item);
  // beside the button that creates in front of the hero
  if (kind == CREATURE || kind == OBJECT)
    FlowNext(ButtonWidth(NewMenuText("NewMenu", "make_mouse").c_str(), ButtonLook::Plain));
  if (MenuButton(NewMenuText("NewMenu", "make_mouse").c_str())) {
    if (item->crashes)
      AskConfirm(id);
    else
      PlaceByMouse(*item, kind == CREATURE);
  }
  ImGui::EndDisabled();
  if (item)
    DrawConfirm(id.c_str(), GetLang().ReadString("Build", "risky", "It is known to crash the game.").c_str(),
                [item = *item, kind] { PlaceByMouse(item, kind == CREATURE); });
  if (!Editor())
    Note(NewMenuText("NewMenu", "make_need_editor"));
}

bool MoreRows(int kind) {
  static bool open[KINDS];
  if (FoldHeader(NewMenuText("NewMenu", "make_more").c_str(), open[kind]))
    open[kind] = !open[kind];
  return open[kind];
}

void Rows(std::initializer_list<const char *> ids) {
  for (const char *id : ids)
    DrawFunction(id);
}

// the rows of one matter under its name
void Group(const char *title, std::initializer_list<const char *> ids) {
  Panel frame;
  ImGui::TextDisabled("%s", NewMenuText("NewMenu", title).c_str());
  Rows(ids);
}

void CreaturePreview() {
  const BuildList::Item *item = Chosen(CREATURE);
  // hidden after a creation until another one is chosen
  if (previewCreatures && item && !faded)
    HeroPreview::Show(item->name, true);
}

void Make(const std::string &arg) {
  const int kind = arg == "crt" ? CREATURE : arg == "obj" ? OBJECT : arg == "bld" ? BUILDING : EFFECT;
  if (kind == BUILDING && !DeveloperMode()) {
    Note(NewMenuText("NewMenu", "make_need_editor"));
    return;
  }
  static std::string last;
  if (kind == CREATURE && last != chosen[CREATURE]) {
    last = chosen[CREATURE];
    faded = false;
  }
  List(kind);

  if (kind == CREATURE) {
    CreaturePreview();
    const BuildList::Item *item = Chosen(CREATURE);
    if (item && item->crashes)
      Warning(GetLang().ReadString("Creatures", "creature_crash_warning",
                                   "This creature is known to cause crashes when spawned!"));
    Rows({"ccount", "cfollow", "cmodel", "cspawn"});
    MouseButton(CREATURE);
    if (MoreRows(CREATURE)) {
      Group("make_what", {"cname", "cid"});
      Group("make_how", {"cadv", "cfac"});
      Group("make_where", {"cpos", "getpos", "bfollow", "bdist", "bturn"});
    }
  } else if (kind == OBJECT) {
    const BuildList::Item *item = Chosen(OBJECT);
    if (item && item->crashes)
      Warning(GetLang().ReadString("Objects", "obj_crash_warning", "This object is known to crash the game!"));
    DrawFunction("ospawn");
    MouseButton(OBJECT);
    if (MoreRows(OBJECT)) {
      Group("make_what", {"oname", "oid"});
      Group("make_where", {"cpos", "getpos", "bfollow", "bdist", "bturn"});
    }
  } else if (kind == BUILDING) {
    MouseButton(BUILDING);
    if (MoreRows(BUILDING))
      Group("make_where", {"cpos", "getpos", "bfollow", "bdist", "bturn"});
  } else {
    Rows({"partname", "partat", "partgo", "partdet", "partkill"});
    if (MoreRows(EFFECT))
      Group("make_where", {"partpos", "getpos"});
  }
}

int OrbAmount() { return (std::max)(1, (std::min)(orbExperience, 1000000)); }

void CreateOrbAt(const CVector &position) {
  const int amount = OrbAmount();
  WorldActions::Queue([position, amount](CWorld *wrld) {
    if (CGameScriptInterface *script = wrld->GetScriptInterface())
      script->CreateExperienceOrb(position, amount);
  });
}

void CreateOrb() {
  CVector position;
  if (Game::World() && ReadPosition(Game::Hero(), position))
    CreateOrbAt(position);
}

void MakeOrb(const std::string &) {
  Rows({"orbval"});
  const struct {
    int value;
    const char *label;
  } amounts[] = {{100, "100"}, {1000, "1 000"}, {10000, "10 000"}, {100000, "100 000"}};
  for (const auto &amount : amounts) {
    if (amount.value != amounts[0].value)
      ImGui::SameLine();
    if (Chip(amount.label, orbExperience == amount.value))
      orbExperience = amount.value;
  }
  DrawFunction("orbmake");
  if (!DeveloperMode())
    return;
  const std::string &label = NewMenuText("NewMenu", PickingGround() ? "make_mouse_stop" : "make_mouse");
  FlowNext(ButtonWidth(label.c_str(), ButtonLook::Plain));
  ImGui::BeginDisabled(!Editor());
  if (MenuButton(label.c_str())) {
    if (PickingGround())
      StopPickingGround();
    else
      PickGround(CreateOrbAt);
  }
  ImGui::EndDisabled();
  if (!Editor())
    Note(NewMenuText("NewMenu", "make_need_editor"));
  else if (PickingGround())
    Note(NewMenuText("NewMenu", "make_orb_click"));
}

// what the file of the placed things holds now
void LayoutState(const std::string &) {
  ImGui::Text(GetLang().ReadString("Build", "entries", "Entries: %d").c_str(), Placement::Count());
  if (Placement::Unsaved()) {
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f), "%s",
                       GetLang().ReadString("Build", "unsaved", "not saved").c_str());
  }
  if (layoutResult == 1)
    Note(GetLang().ReadString("Build", "saved", "Saved."));
  else if (layoutResult == 2)
    Note(GetLang().ReadString("Build", "save_failed", "Could not write the file."));
  else if (layoutResult == 3)
    Note(GetLang().ReadString("Build", "loaded", "Loaded."));
  else if (layoutResult == 4)
    Note(GetLang().ReadString("Build", "load_failed", "No such file."));
  // writing over another layout is asked about
  DrawConfirm("lsaveover", GetLang().ReadString("Build", "overwrite", "Replace the existing file?").c_str(),
              [] { layoutResult = Placement::Save(layoutName) ? 1 : 2; });
}

// the name typed, or the one saved or loaded last
const char *LayoutName() {
  if (!layoutName[0] && !Placement::Name().empty())
    strncpy_s(layoutName, Placement::Name().c_str(), _TRUNCATE);
  return layoutName;
}

bool NameValid() { return PlacementList::ValidName(LayoutName()); }

void SaveLayout() {
  if (Placement::Name() != layoutName && Placement::Exists(layoutName))
    AskConfirm("lsaveover");
  else
    layoutResult = Placement::Save(layoutName) ? 1 : 2;
}

bool HasCreature() { return creatureId > 0 && HasDefIndex(creatureId); }
bool HasObject() { return objectId > 0 && HasDefIndex(objectId); }

void SpawnCreature() {
  const Translation *creature = getById(crt_dir, creatureId);
  LogDebug("Spawning creature %d x%d", creatureId, creatureCount);
  if (creature && creature->crash == "1")
    LogWarning("Creature %d is marked as crashing the game", creatureId);
  faded = true;
  QueueSpawn({creatureId, creatureCount, PlaceOrHero(place), advanced, follower,
              advanced ? GetMenu().szFactionName : ""});
}

// asked before the button creates something known to crash the game
MenuFunction Risky(MenuFunction fn, std::function<std::string()> warning) {
  fn.warning = std::move(warning);
  return fn;
}

std::string CreatureRisk() {
  const Translation *creature = getById(crt_dir, creatureId);
  return creature && creature->crash == "1"
             ? GetLang().ReadString("Creatures", "creature_crash_warning",
                                    "This creature is known to cause crashes when spawned!")
             : std::string();
}

std::string ObjectRisk() {
  const Translation *object = getById(object_dir, objectId);
  return object && object->crash == "1"
             ? GetLang().ReadString("Objects", "obj_crash_warning", "This object is known to crash the game!")
             : std::string();
}

void SpawnObject() {
  const Translation *object = getById(object_dir, objectId);
  LogDebug("Creating object %d", objectId);
  if (object && object->crash == "1")
    LogWarning("Object %d is marked as crashing the game", objectId);
  QueueObject(objectId, PlaceOrHero(place));
}

// the particle's row, with the internal name of the list or typed
void PickParticle() {
  SearchPick pick;
  if (SearchCombo("##partname", chosen[EFFECT], [](SearchRows &rows) {
        for (int i = 0; i < NUM_PARTICLES; ++i)
          AddSearchRow(rows, i, szParticleList[i], szParticleList[i]);
      }, -1, pick, true, 0, "effects"))
    chosen[EFFECT] = pick.value;
}

void PickDef(const char *id, const std::map<std::string, Translation> &dir, int &def, int kind) {
  static SearchList lists[KINDS];
  const Translation *named = getById(dir, def);
  SearchPick pick;
  if (!SearchCombo(id, named ? named->translate : def > 0 ? std::to_string(def) : "",
                   lists[kind].Get([&dir](SearchRows &rows) { AddSearchRows(rows, dir); }), def, pick, true, 0,
                   favoriteGroups[kind]))
    return;
  def = pick.typed ? TypedDef(pick.value) : DefIndex(pick.value.c_str());
  chosen[kind] = pick.value;
}

std::function<void(float *)> Get(const CVector *value) {
  return [value](float *at) { memcpy(at, &value->X, 3 * sizeof(float)); };
}

std::function<void(const float *)> Set(CVector *value) {
  return [value](const float *at) { memcpy(&value->X, at, 3 * sizeof(float)); };
}

std::function<float()> Whole(const int *value) {
  return [value] { return (float)*value; };
}

std::function<void(float)> Store(int *value) {
  return [value](float number) { *value = (int)number; };
}

} // namespace

void RegisterMakeSection() {
  RegisterFunctions({
      FnBlock("~make", FnInGame, Make),

      FnVector("cpos", FnInGame, Get(&place), Set(&place)),
      FnButton("getpos", FnInGame, [] {
        ReadPosition(Game::Hero(), place);
        ReadPosition(Game::Hero(), effectPlace);
      }),
      Option("cadv", FnInGame, &advanced),
      Picker("cfac", FnInGame,
             [] {
               static SearchList factions;
               SearchPick faction;
               if (SearchCombo("##faclist", ListName(factions_dir, GetMenu().szFactionName),
                               factions.Get([](SearchRows &rows) { AddSearchRows(rows, factions_dir); }), -1,
                               faction)) {
                 strcpy_s(GetMenu().szFactionName, faction.value.c_str());
                 advanced = true;
               }
             }),
      Option("cfollow", FnInGame, &follower),
      Picker("cname", FnInGame, [] { PickDef("##cname", crt_dir, creatureId, CREATURE); }),
      FnNumber("cid", FnInGame, 0.0f, 100000.0f, 1.0f, Whole(&creatureId), Store(&creatureId)),
      FnNumber("ccount", FnInGame, 1.0f, (float)InputLimits::maxSpawned, 1.0f, Whole(&creatureCount),
               Store(&creatureCount)),
      Option("cmodel", FnInGame, &previewCreatures),
      When(HasCreature, Risky(FnButton("cspawn", flags, SpawnCreature), CreatureRisk)),
      FnToggle("bfollow", editorFlags, BuildFollows, SetBuildFollows),
      FnSlider("bdist", editorFlags, 1.0f, 40.0f, 0.1f, [] { return BuildDistance(); },
               [](float value) { BuildDistance() = value; }),
      FnSlider("bturn", editorFlags, -180.0f, 180.0f, 1.0f, [] { return BuildHeading(); },
               [](float value) { BuildHeading() = value; }),

      Picker("oname", FnInGame, [] { PickDef("##oname", object_dir, objectId, OBJECT); }),
      FnNumber("oid", FnInGame, 0.0f, 100000.0f, 1.0f, Whole(&objectId), Store(&objectId)),
      When(HasObject, Risky(FnButton("ospawn", flags, SpawnObject), ObjectRisk)),

      Picker("partname", FnInGame, PickParticle),
      FnVector("partpos", FnInGame, Get(&effectPlace), Set(&effectPlace)),
      FnChoice("partat", FnInGame,
               [] {
                 return std::vector<std::string>{
                     GetLang().ReadString("World", "world_attach_default", "Default"),
                     GetLang().ReadString("World", "world_attach_camera", "Attach To Camera"),
                     GetLang().ReadString("World", "world_attach_body", "Attach To Body")};
               },
               [] { return effectAttach + 1; }, [](int choice) { effectAttach = choice - 1; }),
      When([] { return !FableMenu::ms_bDisableCreateParticle && !chosen[EFFECT].empty(); },
           FnButton("partgo", flags,
                    [] {
                      if (QueueParticle(chosen[EFFECT], PlaceOrHero(effectPlace), effectAttach))
                        return;
                      Notifications->SetNotificationTime(2500);
                      Notifications->PushNotification(
                          "%s", GetLang()
                                    .ReadString("World", "world_particle_error", "Error: Undefined particle name")
                                    .c_str());
                    })),
      FnButton("partdet", flags, QueueClearAttachments),
      FnButton("partkill", flags, QueueDestroyParticles),

      FnBlock("~make_orb", FnInGame, MakeOrb),
      FnNumber("orbval", FnInGame, 1.0f, 1000000.0f, 100.0f, Whole(&orbExperience), Store(&orbExperience)),
      FnButton("orbmake", flags, CreateOrb),

      FnText("lname", editorFlags, [] { return std::string(LayoutName()); },
             [](const std::string &name) { strncpy_s(layoutName, name.c_str(), _TRUNCATE); }),
      When(NameValid, FnButton("lsave", editorFlags, SaveLayout)),
      When(NameValid, FnButton("lload", editorFlags | FnConfirm,
                               [] { layoutResult = Placement::Load(layoutName) ? 3 : 4; })),
      FnToggle("lauto", editorFlags, [] { return SettingsMgr->bApplyLayout; },
               [](bool on) {
                 SettingsMgr->bApplyLayout = on;
                 SettingsMgr->SaveLayout();
               }),
      FnBlock("~layoutstate", editorFlags, LayoutState),

      FnChoice("gmode", editorFlags,
               [] {
                 return std::vector<std::string>{GetLang().ReadString("Gizmo", "move", "Move (W)"),
                                                 GetLang().ReadString("Gizmo", "rotate", "Rotate (E)")};
               },
               GizmoMode, SetGizmoMode),
      FnChoice("gspace", editorFlags,
               [] {
                 return std::vector<std::string>{GetLang().ReadString("Gizmo", "world", "World"),
                                                 GetLang().ReadString("Gizmo", "local", "Local")};
               },
               [] { return GizmoLocal() ? 1 : 0; }, [](int local) { GizmoLocal() = local != 0; }),
      FnToggle("gsnap", editorFlags, [] { return GizmoSnap(); }, [](bool on) { GizmoSnap() = on; }),
      FnNumber("gstep", editorFlags, 0.01f, 100.0f, 0.1f, [] { return GizmoMoveStep(); },
               [](float step) { GizmoMoveStep() = step; }),
      FnNumber("gang", editorFlags, 1.0f, 180.0f, 1.0f, [] { return GizmoAngleStep(); },
               [](float step) { GizmoAngleStep() = step; }),
      When(CanUndoMove, FnButton("gundo", editorFlags, UndoMove)),
  });
}
