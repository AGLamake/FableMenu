#include "MenuCommon.h"
#include "../ChestKeys.h"
#include "../ContainerList.h"
#include "../ItemIcons.h"

namespace {

// every container kind sits under TCI_CONTAINER, only this one is a chest
const unsigned int chestVTable = 0x126957C;

ContainerList *Items(CThing *object) {
  auto *container = reinterpret_cast<unsigned char *>(object->GetTC(TCI_CONTAINER));
  return container ? reinterpret_cast<ContainerList *>(container + 0xc) : nullptr;
}

// shown name of an item definition
const std::string &ItemName(int def) {
  static std::map<int, std::string> names;
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    names.clear();
    generation = dictionaryGeneration;
  }
  auto found = names.find(def);
  if (found != names.end())
    return found->second;

  std::string internal;
  if (HasDefIndex(def)) {
    CDefString defName;
    CGameDefinitionManager::GetDefinitionManager()->GetDefNameFromGlobalIndex(&defName, def);
    CCharString buffer;
    CDefString::GetString(&buffer, defName.tablePos);
    if (buffer.unk)
      internal = buffer.GetStringData();
  }
  std::string shown = internal.empty() ? std::to_string(def) : internal;
  auto translated = findValue(object_dir, internal);
  if (!isPairEmpty(translated))
    shown = translated.second.translate;
  return names.emplace(def, shown).first->second;
}

// only rows on screen load their picture
void ItemIcon(int def) {
  const ImVec2 size(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
  ItemIcons::Icon icon;
  if (ImGui::IsRectVisible(size) && ItemIcons::Get(def, icon))
    ImGui::Image(icon.texture, size, {icon.u0, icon.v0}, {icon.u1, icon.v1});
  else
    ImGui::Dummy(size);
  ImGui::SameLine();
}

bool StillThere(CThing *object) {
  return (RegionThing(object, 5) || RegionThing(object, 3)) && Items(object);
}

void AddItem(CThing *object, int def) {
  WorldActions::QueueOnThing(object, [def](CWorld *, CThing *object) {
    if (!StillThere(object))
      return;
    CCharString scriptName((char *)"");
    // CTCContainer::InsertItem
    CallMethod<0x8ED1F0, CTCBase *, int, CCharString *>(object->GetTC(TCI_CONTAINER), def, &scriptName);
  });
}

void RemoveItem(CThing *object, int index, int def) {
  WorldActions::QueueOnThing(object, [index, def](CWorld *, CThing *object) {
    if (!StillThere(object))
      return;
    ContainerList *list = Items(object);
    if (index >= ContainerCount(*list) || list->begin[index].def != def)
      return;
    // the game's own vector erase, it frees the script name
    CallMethod<0x74FB20, ContainerList *, ContainerEntry *, ContainerEntry *>(
        list, list->begin + index, list->begin + index + 1);
  });
}

struct Choice {
  std::string label;
  std::string name; // internal
  std::string search; // lower case
  int def;
};

// what the hero can get from a chest: the give list without cards and abilities
std::vector<Choice> MakeChoices() {
  std::vector<Choice> choices;
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return choices;
  for (const auto &item : giveItems) {
    if (item.group >= 29 && item.group <= 31)
      continue;
    auto translated = findValue(object_dir, item.name);
    CCharString name((char *)item.name);
    const int def = defs->GetDefGlobalIndexFromName(&name);
    if (def <= 0)
      continue;
    std::string label = isPairEmpty(translated) ? item.name : translated.second.translate;
    if (!isPairEmpty(translated) && translated.second.crash == "1")
      label = "(!) " + label;
    choices.push_back({label, item.name, ToLowerUTF8((label + " " + item.name).c_str()), def});
  }
  std::sort(choices.begin(), choices.end(), [](const Choice &a, const Choice &b) { return a.label < b.label; });
  return choices;
}

void DrawAddItem(CThing *object) {
  static std::vector<Choice> choices;
  static int generation = -1;
  static int selected = 0;
  static SearchFilter filter;
  static std::vector<int> shown;
  static std::string shownFilter;
  const bool rebuilt = generation != dictionaryGeneration;
  if (rebuilt) {
    choices = MakeChoices();
    generation = dictionaryGeneration;
  }

  ImGui::TextUnformatted(GetLang().ReadString("ObjData", "od_item_search", "Search item").c_str());
  filter.Draw("##containersearch", -FLT_MIN);
  // filtered again only when the search or the names change
  if (rebuilt || shownFilter != filter.Text()) {
    shownFilter = filter.Text();
    shown.clear();
    for (int i = 0; i < (int)choices.size(); ++i) {
      if (filter.Pass(choices[i].search))
        shown.push_back(i);
    }
  }
  ImGui::BeginChild("##containerchoices", {0, 160}, true);
  ImGuiListClipper clipper;
  clipper.Begin((int)shown.size());
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const auto &choice = choices[shown[row]];
      ImGui::PushID(choice.def);
      ItemIcon(choice.def);
      if (ImGui::Selectable(choice.label.c_str(), selected == choice.def))
        selected = choice.def;
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", choice.name.c_str());
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  ImGui::BeginDisabled(selected <= 0);
  if (ImGui::Button(GetLang().ReadString("ObjData", "od_item_add", "Add Item").c_str(), {-FLT_MIN, 0}))
    AddItem(object, selected);
  ImGui::EndDisabled();
}

void DrawGold(CThing *object) {
  auto *gold = object->HasTC(TCI_GOLD) ? reinterpret_cast<unsigned char *>(object->GetTC(TCI_GOLD)) : nullptr;
  if (!gold)
    return;
  // CTCGold::GetGold, it picks the amount from the definition the first time
  int amount = CallMethodAndReturn<int, 0x7CBDC0, unsigned char *>(gold);
  if (LimitedInt(GetLang().ReadString("ObjData", "od_gold", "Gold").c_str(), &amount, 1, InputLimits::maxGold))
    QueueOnTC<unsigned char>(object, TCI_GOLD, [amount](unsigned char *gold) {
      *reinterpret_cast<int *>(gold + 0xc) = amount;
    });
}

} // namespace

namespace {

// one number with its reset button
void KeyNumber(const std::string &label, const char *id, int shown, bool changed, CThing *chest,
               void (*set)(CThing *, int)) {
  ImGui::PushID(id);
  ImGui::PushItemWidth(ImGui::GetFontSize() * 7.0f);
  if (ImGui::InputInt(label.c_str(), &shown))
    set(chest, (std::max)(0, (std::min)(shown, 99)));
  ImGui::PopItemWidth();
  ImGui::SameLine();
  ImGui::BeginDisabled(!changed);
  if (ImGui::Button(GetLang().ReadString("ObjData", "od_keys_reset", "Reset").c_str()))
    set(chest, -1);
  ImGui::EndDisabled();
  ImGui::PopID();
}

void DrawChestKeys(CThing *chest) {
  const int original = ChestKeys::Original(chest);
  if (original <= 0)
    return;
  const int kind = ChestKeys::OfKind(chest), own = ChestKeys::Own(chest);
  const int ofKind = kind >= 0 ? kind : original;
  ImGui::Text(GetLang().ReadString("ObjData", "od_keys_needed", "Keys needed to open: %d").c_str(),
              own >= 0 ? own : ofKind);
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("ObjData", "od_keys_help",
                                 "The number for this chest wins over the number for its kind. Both are kept by "
                                 "the menu, also after the game is restarted. A chest already opened stays open.")
                     .c_str());
  KeyNumber(GetLang().ReadString("ObjData", "od_keys_own", "This chest only"), "own", own >= 0 ? own : ofKind,
            own >= 0, chest, ChestKeys::SetOwn);
  KeyNumber(GetLang().ReadString("ObjData", "od_keys_kind", "All chests of this kind"), "kind", ofKind,
            kind >= 0, chest, ChestKeys::SetKind);
}

} // namespace

void DrawContainer(CThing *object) {
  ContainerList *list = Items(object);
  if (!list)
    return;

  auto *container = object->GetTC(TCI_CONTAINER);
  if (*reinterpret_cast<unsigned int *>(container) == chestVTable) {
    ImGui::Separator();
    ImGui::Text("%s", GetLang().ReadString("ObjData", "od_chest", "Chest").c_str());
    ImGui::Separator();
    if (ImGui::Button(GetLang().ReadString("ObjData", "od_open", "Open").c_str(), {-FLT_MIN, 0}))
      QueueOnTC<CTCChest>(object, TCI_CONTAINER, [](CTCChest *chest) { chest->Open(); });
    if (ImGui::Button(GetLang().ReadString("ObjData", "od_close", "Close").c_str(), {-FLT_MIN, 0}))
      QueueOnTC<CTCChest>(object, TCI_CONTAINER, [](CTCChest *chest) { chest->Close(); });
    DrawChestKeys(object);
  }

  if (!ImGui::CollapsingHeader(GetLang().ReadString("ObjData", "od_contents", "Contents").c_str()))
    return;
  ImGui::TextUnformatted(GetLang().ReadString("ObjData", "od_items", "Items inside").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("ObjData", "od_contents_help",
                                 "The hero gets these when opening or searching the object; close an "
                                 "opened chest first. Changes to some objects are lost after leaving "
                                 "the area. Save before experimenting.")
                     .c_str());

  const int count = ContainerCount(*list);
  if (count < 0) {
    ImGui::TextUnformatted(GetLang().ReadString("ObjData", "od_contents_unknown", "Cannot read the list.").c_str());
    return;
  }
  if (!count)
    ImGui::TextWrapped("%s", GetLang()
                           .ReadString("ObjData", "od_contents_empty",
                                       "The list is empty. The game may give random loot instead.")
                           .c_str());
  for (int i = 0; i < count; ++i) {
    const int def = list->begin[i].def;
    ImGui::PushID(i);
    if (ImGui::SmallButton(GetLang().ReadString("ObjData", "od_item_remove", "Remove").c_str()))
      RemoveItem(object, i, def);
    ImGui::SameLine();
    ItemIcon(def);
    ImGui::TextUnformatted(ItemName(def).c_str());
    ImGui::PopID();
  }
  DrawGold(object);
  DrawAddItem(object);
}
