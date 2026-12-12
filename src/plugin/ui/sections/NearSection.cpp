#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../../WorldActions.h"
#include "../../menu/DefNames.h"
#include "../../menu/NearParts.h"
#include "../../menu/ThingCards.h"

// The creatures and objects of the location

namespace {

// -1 all, see PassesFilter
int filter = -1;
char creatureFind[64] = "";
ThingCards<FableMenu::CreatureDataWindow> creatureCards;
ThingCards<FableMenu::ObjectDataWindow> objectCards;
ThingCards<FableMenu::ObjectDataWindow> buildingCards;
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
                    question.c_str()))
    ReplaceDeadCreature(body);
}

void CreatureList() {
  static std::vector<CThing *> creatures, bodies, shown;
  Creatures(creatures, bodies);
  creatureCards.Keep(creatures);

  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputTextWithHint("##find", NewMenuText("NewMenu", "near_find").c_str(), creatureFind,
                           IM_ARRAYSIZE(creatureFind));
  DrawFunction("cfilter");
  Shown(creatures, shown);
  Note(GetLang().ReadString("CreatureFilter", "filter_scope_help",
      "Filters the current location's creature list. Kill All and Teleport All use the displayed list; with All selected they affect all living creatures in that list. Important characters may be included."));

  if (shown.empty()) {
    Note(GetLang().ReadString("CreatureFilter", "filter_no_creatures", "No creatures to display"));
  } else {
    const std::string dead = GetLang().ReadString("CreatureFilter", "filter_dead", "Dead");
    const float height = (std::min)((int)shown.size(), 10) * ImGui::GetFrameHeightWithSpacing() +
                         ImGui::GetStyle().WindowPadding.y * 2;
    ImGui::BeginChild("##creatures", {0.0f, height}, true);
    ImGuiListClipper clipper;
    clipper.Begin((int)shown.size(), ImGui::GetFrameHeightWithSpacing());
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        CThing *creature = shown[i];
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        if (!IsDeadOrBody(creature)) {
          if (Row(Name(creature), false, 0.0f))
            creatureCards.Toggle(creature, {creature, true});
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
  }
  DrawFunction("killall");
  DrawFunction("tpall");

  creatureCards.ForEach<CThing>([](CThing *creature, auto &card) {
    if (IsDeadOrBody(creature))
      return false;
    const std::string title = CardTitle(Name(creature), "creature", card.number);
    GetMenu().DrawCreatureData(title.c_str(), card.window);
    return card.window.isOpen;
  });
}

void ObjectList() {
  static char find[64] = "";
  static std::vector<CThing *> objects, shown;
  GetRegionThings(5, objects);
  objectCards.Keep(objects);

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
    const float height = (std::min)((int)shown.size(), 10) * ImGui::GetFrameHeightWithSpacing() +
                         ImGui::GetStyle().WindowPadding.y * 2;
    ImGui::BeginChild("##objects", {0.0f, height}, true);
    ImGuiListClipper clipper;
    clipper.Begin((int)shown.size(), ImGui::GetFrameHeightWithSpacing());
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        if (Row(objectNames.Get(shown[i], object_dir).display, false, 0.0f))
          objectCards.Toggle(shown[i], {true});
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
  }

  objectCards.ForEach<CThing>([](CThing *object, auto &card) {
    const std::string title = CardTitle(objectNames.Get(object, object_dir).display, "object", card.number);
    GetMenu().DrawObjectData(title.c_str(), object, card.window);
    return card.window.isOpen;
  });
}

// acts on the buildings of the location that have this component
template <typename T> void OnBuildings(ETCInterfaceType type, void (*change)(T *)) {
  for (CThing *building : GetRegionThings(3))
    if (building->HasTC(type))
      QueueOnTC<T>(building, type, change);
}

void OpenDoors() {
  for (CThing *object : GetRegionThings(5))
    if (object->HasTC(TCI_DOOR) && object->HasTC(TCI_ANIMATION))
      QueueOnTC<CTCDoor>(object, TCI_DOOR, [](CTCDoor *door) { door->Open(true); });
}

void BuildingList() {
  static std::vector<CThing *> buildings;
  GetRegionThings(3, buildings);
  buildingCards.Keep(buildings);

  // making and keeping what was placed is the developer's
  if (DeveloperMode()) {
    if (ImGui::Button(NewMenuText("NewMenu", "near_build").c_str()))
      NewMenu::Open("make", 2);
    ImGui::SameLine();
    if (ImGui::Button(NewMenuText("NewMenu", "near_keep").c_str()))
      NewMenu::Open("make", 5);
  }
  DrawFunction("doors");
  DrawFunction("ownall");
  DrawFunction("evict");

  int shops = 0;
  for (CThing *building : buildings)
    if (building->HasTC(TCI_SHOP))
      ++shops;
  ImGui::Text(GetLang().ReadString("Objects", "obj_shops_in_region", "Shops In Region: %d").c_str(), shops);

  if (!buildings.empty()) {
    const float height = (std::min)((int)buildings.size(), 10) * ImGui::GetFrameHeightWithSpacing() +
                         ImGui::GetStyle().WindowPadding.y * 2;
    ImGui::BeginChild("##buildings", {0.0f, height}, true);
    ImGuiListClipper clipper;
    clipper.Begin((int)buildings.size(), ImGui::GetFrameHeightWithSpacing());
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        if (Row(buildingNames.Get(buildings[i], building_dir).display, false, 0.0f))
          buildingCards.Toggle(buildings[i], {true});
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
  }

  buildingCards.ForEach<CThing>([](CThing *building, auto &card) {
    const std::string title = CardTitle(buildingNames.Get(building, building_dir).display, "building", card.number);
    GetMenu().DrawObjectData(title.c_str(), building, card.window);
    return card.window.isOpen;
  });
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
