#include "Sections.h"
#include "HeroCommon.h"
#include "../Cards.h"
#include "../NameHint.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "../../../fable/ThingComponents/Enemy.h"
#include "../../DoorLocks.h"
#include "../../WorldActions.h"
#include "../../menu/DefNames.h"
#include "../../menu/NearParts.h"
#include "../../../gui/imgui/imgui_internal.h"

// The creatures and objects of the location

namespace {

// -1 all, see PassesFilter
int filter = -1;
char creatureFind[64] = "";
DefNameCache buildingNames;
DefNameCache creatureNames;
DefNameCache objectNames;

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

std::string Question(const char *id, const char *english) {
  return GetLang().ReadString("Confirm", id, english);
}

const std::string &Name(CThing *creature) { return creatureNames.Get(creature, crt_dir, "Unknown").display; }

// the living and the bodies, the game may delete one at any moment
void Creatures(std::vector<CThing *> &creatures, std::vector<CThing *> &bodies) {
  creatures.clear();
  bodies.clear();
  CWorld *world = Game::World();
  if (!world)
    return;
  GetRegionThings(1, creatures);
  GetRegionDeadCreatures(world->GetThingSearchTools(), bodies);
  std::vector<CThing *> sorted = creatures;
  std::sort(sorted.begin(), sorted.end());
  for (CThing *body : bodies)
    if (!std::binary_search(sorted.begin(), sorted.end(), body))
      creatures.push_back(body);
}

// those the filter and the search leave in the list
void Shown(const std::vector<CThing *> &creatures, std::vector<CThing *> &shown) {
  const std::string lowered = ToLowerUTF8(creatureFind);
  shown.clear();
  for (CThing *creature : creatures) {
    if (filter != -1 && (IsDeadOrBody(creature) || !PassesFilter(creature, filter)))
      continue;
    if (!lowered.empty() && creatureNames.Get(creature, crt_dir, "Unknown").search.find(lowered) == std::string::npos)
      continue;
    shown.push_back(creature);
  }
}

void Living(std::vector<CThing *> &shown) {
  std::vector<CThing *> creatures, bodies;
  Creatures(creatures, bodies);
  Shown(creatures, shown);
  shown.erase(std::remove_if(shown.begin(), shown.end(), [](CThing *c) { return IsDeadOrBody(c); }), shown.end());
}

void KillShown() {
  std::vector<CThing *> shown;
  Living(shown);
  for (CThing *creature : shown) {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
      if (!IsDeadOrBody(creature))
        creature->Kill(true);
    });
  }
}

void CallShown() {
  std::vector<CThing *> shown;
  Living(shown);
  CVector position;
  if (!ReadPosition(Game::Hero(), position))
    return;
  for (CThing *creature : shown)
    if (ThingTransform::CanWrite(creature))
      QueueMove(creature, position);
}

// the filters as chips, one of them chosen
void Filters() {
  const MenuFunction *fn = FindFunction("cfilter");
  if (!fn)
    return;
  const std::vector<std::string> names = fn->choices();
  const int current = fn->getChoice();
  ImGui::PushID("cfilter");
  ImGui::BeginGroup();
  for (int i = 0; i < (int)names.size(); i++) {
    if (i)
      FlowNext(ButtonWidth(names[i].c_str(), ButtonLook::Plain));
    ImGui::PushID(i);
    if (Chip(names[i].c_str(), i == current))
      fn->setChoice(i);
    ImGui::PopID();
  }
  ImGui::EndGroup();
  if (ImGui::IsItemHovered())
    NewMenu::SetHint(NewMenuText("Functions", "cfilter"), NewMenuText("Functions", "cfilter_hint"));
  NewMenu::MarkRow("cfilter");
  ImGui::PopID();
}

// the health bar and the number to the left of it; the row leaves this much room at its right
float BarWidth() {
  return ImGui::GetFontSize() * 5.5f;
}

float StateWidth() {
  return BarWidth() + ImGui::GetFontSize() * 3.2f;
}

// whether the creature is the hero's enemy and how hurt it is, at the right of its row
void State(CThing *creature) {
  const float font = ImGui::GetFontSize();
  const ImVec2 from = ImGui::GetItemRectMin();
  // the row rect sticks out of the list by half a spacing, the bar follows the work area instead
  const ImVec2 to = {ImGui::GetCurrentWindow()->WorkRect.Max.x, ImGui::GetItemRectMax().y};
  const ImVec2 size = {BarWidth(), font * 0.32f};
  const float top = (from.y + to.y - size.y) / 2;
  ImDrawList *list = ImGui::GetWindowDrawList();
  const float max = creature->m_fMaxHealth;
  float part = max > 0.0f ? creature->m_fHealth / max : 0.0f;
  part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
  const ImVec2 bar = {to.x - size.x, top};
  list->AddRectFilled(bar, {to.x, top + size.y}, ImGui::GetColorU32(ThemeColor::track), size.y / 2);
  if (part > 0.0f)
    list->AddRectFilled(bar, {bar.x + size.x * part, top + size.y}, IM_COL32(124, 196, 127, 255), size.y / 2);
  char count[16];
  snprintf(count, sizeof(count), "%.0f", creature->m_fHealth > 0.0f ? creature->m_fHealth : 0.0f);
  const ImVec2 text = ImGui::CalcTextSize(count);
  list->AddText({bar.x - font * 0.5f - text.x, (from.y + to.y - text.y) / 2}, ImGui::GetColorU32(ThemeColor::muted), count);

  // red for an enemy, green for a friend, grey for the rest
  ImU32 color = IM_COL32(136, 149, 142, 255);
  const char *stance = "near_neutral";
  CThing *hero = Game::Hero();
  if (hero && creature != hero && creature->HasTC(TCI_ENEMY) && hero->HasTC(TCI_ENEMY)) {
    if (((CTCEnemy *)creature->GetTC(TCI_ENEMY))->IsEnemyOf(hero))
      color = IM_COL32(224, 112, 92, 255), stance = "near_enemy";
    else if (CTCEnemy::AreThingsAllies(creature, hero))
      color = IM_COL32(124, 196, 127, 255), stance = "near_ally";
  }
  // the row begins a little left of the list, the dot stands clear of its edge
  const float left = from.x + ImGui::GetStyle().ItemSpacing.x / 2;
  list->AddCircleFilled({left + font * 0.35f, (from.y + to.y) / 2}, font * 0.28f, color);

  if (!ImGui::IsWindowHovered())
    return;
  if (ImGui::IsMouseHoveringRect(from, {left + font, to.y}))
    ImGui::SetTooltip("%s", NewMenuText("NewMenu", stance).c_str());
  else if (ImGui::IsMouseHoveringRect({bar.x, from.y}, to))
    ImGui::SetTooltip("%s: %.0f / %.0f", NewMenuText("NewMenu", "near_health").c_str(), creature->m_fHealth, max);
}

// the name of a list row; true when clicked
bool Row(const std::string &label, bool open, float right) {
  const float width = ImGui::GetContentRegionAvail().x - right;
  return ImGui::Selectable(label.c_str(), open, ImGuiSelectableFlags_None, ImVec2((std::max)(1.0f, width), 0));
}

void ReplaceButton(CThing *body) {
  const DefName &name = creatureNames.Get(body, crt_dir, "Unknown");
  std::string question = Question("confirm_replace_dead",
      "The body is removed and a new creature of the same kind appears. Its quests, home and marriage do not come back. Continue?");
  if (name.crashes)
    question = GetLang().ReadString("Creatures", "creature_crash_warning",
                                    "This creature is known to cause crashes when spawned!") + "\n" + question;
  if (ConfirmButton(GetLang().ReadString("CreatureFilter", "filter_replace_dead", "Replace With Living").c_str(),
                    question.c_str(), ImVec2(0.0f, 0.0f), name.crashes ? "crash" : "replace"))
    ReplaceDeadCreature(body);
}

void CreatureList() {
  static std::vector<CThing *> creatures, bodies, shown;
  Creatures(creatures, bodies);

  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputTextWithHint("##find", NewMenuText("NewMenu", "near_find").c_str(), creatureFind,
                           IM_ARRAYSIZE(creatureFind));
  Filters();
  Shown(creatures, shown);
  Note(GetLang().ReadString("CreatureFilter", "filter_scope_help",
      "Filters the current location's creature list. Kill All and Teleport All use the displayed list; with All selected they affect all living creatures in that list. Important characters may be included."));

  if (shown.empty()) {
    Note(GetLang().ReadString("CreatureFilter", "filter_no_creatures", "No creatures to display"));
  } else {
    const std::string dead = GetLang().ReadString("CreatureFilter", "filter_dead", "Dead");
    ImGui::BeginChild("##creatures", {0.0f, ListHeight((int)shown.size(), ImGui::GetFrameHeightWithSpacing())});
    ImGuiListClipper clipper;
    clipper.Begin((int)shown.size(), ImGui::GetFrameHeightWithSpacing());
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        CThing *creature = shown[i];
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        if (!IsDeadOrBody(creature)) {
          // room for the dot
          if (Row("     " + Name(creature), false, StateWidth() + ImGui::GetStyle().ItemSpacing.x))
            Cards::Open(creature, 1);
          NameHint::Show(NameHint::Quoted(creatureNames.Get(creature, crt_dir, "Unknown").internal), Name(creature));
          State(creature);
        } else {
          ImGui::TextUnformatted((Name(creature) + " (" + dead + ")").c_str());
          if (std::find(bodies.begin(), bodies.end(), creature) != bodies.end()) {
            ImGui::SameLine();
            ReplaceButton(creature);
          }
        }
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
    ListDone();
  }
  DrawButtons({"killall", "tpall"});
}

void ObjectList() {
  static char find[64] = "";
  static std::vector<CThing *> objects, shown;
  GetRegionThings(5, objects);

  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputTextWithHint("##find", NewMenuText("NewMenu", "near_find").c_str(), find, IM_ARRAYSIZE(find));
  const std::string lowered = ToLowerUTF8(find);
  shown.clear();
  for (CThing *object : objects)
    if (lowered.empty() || objectNames.Get(object, object_dir).search.find(lowered) != std::string::npos)
      shown.push_back(object);

  if (shown.empty()) {
    Note(NewMenuText("NewMenu", "nothing_found"));
  } else {
    ImGui::BeginChild("##objects", {0.0f, ListHeight((int)shown.size(), ImGui::GetFrameHeightWithSpacing())});
    ImGuiListClipper clipper;
    clipper.Begin((int)shown.size(), ImGui::GetFrameHeightWithSpacing());
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        if (Row(objectNames.Get(shown[i], object_dir).display, false, 0.0f))
          Cards::Open(shown[i], 5);
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
    ListDone();
  }
}

// acts on the buildings of the location that have this component
template <typename T> void OnBuildings(ETCInterfaceType type, void (*change)(T *)) {
  for (CThing *building : GetRegionThings(3))
    if (building->HasTC(type))
      QueueOnTC<T>(building, type, change);
}

void OpenDoors() {
  // the ones the menu may lock go through their lock, so the card agrees with the door
  for (CThing *building : GetRegionThings(3))
    WorldActions::QueueOnThing(building, [](CWorld *, CThing *building) { DoorLocks::Set(building, false); });
  for (CThing *object : GetRegionThings(5))
    if (object->HasTC(TCI_DOOR) && object->HasTC(TCI_ANIMATION))
      QueueOnTC<CTCDoor>(object, TCI_DOOR, [](CTCDoor *door) { door->Open(true); });
}

void BuildingList() {
  static std::vector<CThing *> buildings;
  GetRegionThings(3, buildings);

  // making and keeping what was placed is the developer's
  if (DeveloperMode()) {
    if (MenuButton(NewMenuText("NewMenu", "near_build").c_str()))
      NewMenu::OpenPage("make", "make_building");
    ImGui::SameLine();
    if (MenuButton(NewMenuText("NewMenu", "near_keep").c_str()))
      NewMenu::OpenPage("make", "make_layout");
  }
  DrawButtons({"doors", "ownall", "evict"});

  int shops = 0;
  for (CThing *building : buildings)
    if (building->HasTC(TCI_SHOP))
      ++shops;
  ImGui::Text(GetLang().ReadString("Objects", "obj_shops_in_region", "Shops In Region: %d").c_str(), shops);

  if (!buildings.empty()) {
    ImGui::BeginChild("##buildings", {0.0f, ListHeight((int)buildings.size(), ImGui::GetFrameHeightWithSpacing())});
    ImGuiListClipper clipper;
    clipper.Begin((int)buildings.size(), ImGui::GetFrameHeightWithSpacing());
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        if (Row(buildingNames.Get(buildings[i], building_dir).display, false, 0.0f))
          Cards::Open(buildings[i], 3);
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
    ListDone();
  }
}

void Near(const std::string &arg) {
  if (arg == "crt")
    CreatureList();
  else if (arg == "bld")
    BuildingList();
  else
    ObjectList();
  Note(NewMenuText("NewMenu", "near_world"));
}

std::vector<std::string> FilterNames() {
  return {GetLang().ReadString("CreatureFilter", "filter_all", "All"),
          GetLang().ReadString("CreatureFilter", "filter_not_humans", "Not Humans"),
          GetLang().ReadString("CreatureFilter", "filter_children", "Children"),
          GetLang().ReadString("CreatureFilter", "filter_adults", "Adults"),
          GetLang().ReadString("CreatureFilter", "filter_elderly", "Elderly"),
          GetLang().ReadString("CreatureFilter", "filter_bandits", "Bandits"),
          GetLang().ReadString("CreatureFilter", "filter_guards", "Guards"),
          GetLang().ReadString("CreatureFilter", "filter_traders", "Traders"),
          GetLang().ReadString("CreatureFilter", "filter_heroes", "Heroes")};
}

} // namespace

void RegisterNearSection() {
  RegisterFunctions({
      FnBlock("~near", FnInGame, Near),
      FnChoice("cfilter", FnInGame, FilterNames, [] { return filter + 1; }, [](int choice) { filter = choice - 1; }),
      FnButton("killall", FnInGame | FnConfirm | FnPinnable, KillShown),
      FnButton("tpall", FnInGame | FnPinnable, CallShown),
      FnButton("doors", FnInGame | FnPinnable, OpenDoors),
      FnButton("ownall", FnInGame | FnConfirm | FnPinnable,
               [] {
                 OnBuildings<CTCBuyableHouse>(TCI_BUYABLE_HOUSE,
                                              [](CTCBuyableHouse *house) { house->SetOwnedByPlayer(true); });
               }),
      FnButton("evict", FnInGame | FnConfirm | FnPinnable,
               [] {
                 OnBuildings<CTCBuyableHouse>(TCI_BUYABLE_HOUSE, [](CTCBuyableHouse *house) { house->Evict(); });
               }),
  });
}
