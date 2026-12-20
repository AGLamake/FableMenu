#include "MenuCommon.h"
#include "ContainerParts.h"
#include "SearchList.h"
#include "ThingActions.h"
#include "../ui/CardRows.h"
#include "../ui/Strings.h"
#include "../ChestKeys.h"
#include "../ItemIcons.h"

namespace {

// every container kind sits under TCI_CONTAINER, only this one is a chest
const unsigned int chestVTable = 0x126957C;

ContainerList *Items(CThing *object) {
  auto *container = reinterpret_cast<unsigned char *>(object->GetTC(TCI_CONTAINER));
  return container ? reinterpret_cast<ContainerList *>(container + 0xc) : nullptr;
}

// shown name of an item definition
const std::string &ShownName(int def) {
  static std::map<int, std::string> names;
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    names.clear();
    generation = dictionaryGeneration;
  }
  auto found = names.find(def);
  if (found != names.end())
    return found->second;

  const std::string internal = ContainerActions::DefinitionName(def);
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
  bool crashes;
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
    const bool crashes = !isPairEmpty(translated) && translated.second.crash == "1";
    if (crashes)
      label = "(!) " + label;
    choices.push_back({label, item.name, ToLowerUTF8((label + " " + item.name).c_str()), def, crashes});
  }
  std::sort(choices.begin(), choices.end(), [](const Choice &a, const Choice &b) { return a.label < b.label; });
  return choices;
}

const std::string &CrashingItemText() {
  return GetLang().ReadString("Objects", "obj_crash_warning", "This object is known to crash the game!");
}

void DrawAddItem(CThing *object) {
  static std::vector<Choice> choices;
  static int generation = -1;
  static int selected = 0;
  static SearchFilter filter;
  static std::vector<int> shown;
  static std::string shownFilter;
  static bool shownHidden;
  const bool rebuilt = generation != dictionaryGeneration;
  if (rebuilt) {
    choices = MakeChoices();
    generation = dictionaryGeneration;
  }

  ImGui::TextUnformatted(GetLang().ReadString("ObjData", "od_item_search", "Search item").c_str());
  filter.Draw("##containersearch", -FLT_MIN);
  // filtered again only when the search or the names change
  if (rebuilt || shownFilter != filter.Text() || shownHidden != HideCrashing()) {
    shownFilter = filter.Text();
    shownHidden = HideCrashing();
    shown.clear();
    for (int i = 0; i < (int)choices.size(); ++i) {
      if (filter.Pass(choices[i].search) && !(choices[i].crashes && shownHidden))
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
  const char *add = GetLang().ReadString("ObjData", "od_item_add", "Add Item").c_str();
  bool crashes = false;
  for (const Choice &choice : choices)
    crashes = crashes || (choice.def == selected && choice.crashes);
  if (crashes ? ConfirmButton(add, CrashingItemText().c_str(), {-FLT_MIN, 0}, "crash")
              : ImGui::Button(add, {-FLT_MIN, 0}))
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

namespace ContainerActions {

ContainerList *List(CThing *object) { return object->HasTC(TCI_CONTAINER) ? Items(object) : nullptr; }

bool IsChest(CThing *object) {
  CTCBase *container = object->GetTC(TCI_CONTAINER);
  return container && *reinterpret_cast<unsigned int *>(container) == chestVTable;
}

std::string DefinitionName(int def) {
  if (!HasDefIndex(def))
    return std::string();
  CDefString defName;
  CGameDefinitionManager::GetDefinitionManager()->GetDefNameFromGlobalIndex(&defName, def);
  CCharString buffer;
  CDefString::GetString(&buffer, defName.tablePos);
  return buffer.unk ? buffer.GetStringData() : std::string();
}

std::string ItemName(int def) { return ShownName(def); }

bool CanHold(const std::string &definition) {
  for (const Choice &choice : MakeChoices()) {
    if (_stricmp(choice.name.c_str(), definition.c_str()) == 0)
      return !choice.crashes || !HideCrashing();
  }
  return false;
}

void Add(CThing *object, int def) { AddItem(object, def); }

void Remove(CThing *object, int index, int def) { RemoveItem(object, index, def); }

} // namespace ContainerActions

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

void DrawKeys(CThing *chest) {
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

// name on one line, cut with dots to fit the width, full name in the tooltip
void TextFitted(const std::string &text, float room) {
  std::string shown = text;
  if (ImGui::CalcTextSize(text.c_str()).x > room) {
    const float dots = ImGui::CalcTextSize("...").x;
    size_t end = text.size();
    while (end > 0 && ImGui::CalcTextSize(text.c_str(), text.c_str() + end).x + dots > room) {
      --end;
      while (end > 0 && (text[end] & 0xC0) == 0x80)
        --end;
    }
    shown = text.substr(0, end) + "...";
  }
  ImGui::TextUnformatted(shown.c_str());
  if (shown != text && ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", text.c_str());
}

const std::string &CardText(const char *key) { return NewMenuText("NewMenu", key); }

void CardGold(CThing *object) {
  auto *gold = object->HasTC(TCI_GOLD) ? reinterpret_cast<unsigned char *>(object->GetTC(TCI_GOLD)) : nullptr;
  if (!gold)
    return;
  int amount = CallMethodAndReturn<int, 0x7CBDC0, unsigned char *>(gold);
  const std::string &name = CardText("card_gold");
  CardRows::Row(name, ImGui::GetFontSize() * 7.0f);
  if (LimitedInt("##gold", &amount, 1, InputLimits::maxGold, 0))
    QueueOnTC<unsigned char>(object, TCI_GOLD, [amount](unsigned char *gold) {
      *reinterpret_cast<int *>(gold + 0xc) = amount;
    });
  CardRows::EndRow(name, CardText("card_gold_hint"));
}

// a click on a name puts the thing in at once, a crashing one after a question
void CardPicker(CThing *object) {
  static std::vector<Choice> choices;
  static int generation = -1;
  static SearchFilter filter;
  // chosen but not put in yet
  static int risky = 0;
  if (generation != dictionaryGeneration) {
    choices = MakeChoices();
    generation = dictionaryGeneration;
  }
  filter.Draw("##cardsearch", -FLT_MIN);
  static std::vector<int> shown;
  shown.clear();
  for (int i = 0; i < (int)choices.size(); ++i)
    if (filter.Pass(choices[i].search) && !(choices[i].crashes && HideCrashing()))
      shown.push_back(i);
  ImGui::BeginChild("##cardchoices", {0.0f, ImGui::GetFontSize() * 13.0f}, true);
  ImGuiListClipper clipper;
  clipper.Begin((int)shown.size());
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const auto &choice = choices[shown[row]];
      ImGui::PushID(choice.def);
      ItemIcon(choice.def);
      if (ImGui::Selectable(choice.label.c_str())) {
        if (choice.crashes && !AskSkipped("crash")) {
          risky = choice.def;
          CardRows::Ask("crash");
        } else {
          AddItem(object, choice.def);
        }
      }
      CardRows::Hint(choice.label, choice.name);
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  CardRows::Confirm("crash", CrashingItemText(), GetLang().ReadString("Confirm", "confirm_yes", "Yes"),
                    [object] { AddItem(object, risky); });
}

} // namespace

void ThingActions::DrawChestKeys(CThing *chest) { DrawKeys(chest); }

void DrawContainerCard(CThing *object, bool &picking) {
  ContainerList *list = Items(object);
  if (!list) {
    // a dropped money bag has gold but no list
    if (object->HasTC(TCI_GOLD))
      CardGold(object);
    else
      CardRows::Note(CardText("card_no_container"));
    return;
  }

  auto *container = object->GetTC(TCI_CONTAINER);
  if (*reinterpret_cast<unsigned int *>(container) == chestVTable) {
    const bool open = reinterpret_cast<CTCChest *>(container)->IsOpen();
    if (CardRows::Button(CardText(open ? "card_close_chest" : "card_open_chest"), ButtonLook::Plain,
                         CardText("card_open_chest_hint"))) {
      if (open)
        QueueOnTC<CTCChest>(object, TCI_CONTAINER, [](CTCChest *chest) { chest->Close(); });
      else
        QueueOnTC<CTCChest>(object, TCI_CONTAINER, [](CTCChest *chest) { chest->Open(); });
    }
    CardRows::NewLine();
    ThingActions::DrawChestKeys(object);
  }

  const int count = ContainerCount(*list);
  if (count < 0) {
    CardRows::Note(GetLang().ReadString("ObjData", "od_contents_unknown", "Cannot read the list."));
    return;
  }
  CardGold(object);
  if (!count)
    CardRows::Note(CardText("card_empty_list"));
  const std::string &remove = CardText("card_remove");
  for (int i = 0; i < count; ++i) {
    const int def = list->begin[i].def;
    const std::string &name = ShownName(def);
    ImGui::PushID(i);
    const float icon = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
    CardRows::Row("", ImGui::GetContentRegionAvail().x);
    ItemIcon(def);
    ImGui::AlignTextToFramePadding();
    const float width = ButtonWidth(remove.c_str(), ButtonLook::Small);
    const float room = ImGui::GetWindowContentRegionMax().x - width - ImGui::GetStyle().ItemSpacing.x - ImGui::GetCursorPosX();
    TextFitted(name, room);
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - width);
    if (StyledButton(remove.c_str(), ButtonLook::Small))
      RemoveItem(object, i, def);
    CardRows::EndRow(name, CardText("card_contents_hint"));
    ImGui::PopID();
  }
  if (CardRows::MoreButton(CardText("card_add_item"), picking, ButtonLook::Plain, CardText("card_contents_hint")))
    picking = !picking;
  CardRows::NewLine();
  if (picking)
    CardPicker(object);
}

void DrawContainer(CThing *object) {
  ContainerList *list = Items(object);
  if (!list) {
    DrawGold(object);
    return;
  }

  auto *container = object->GetTC(TCI_CONTAINER);
  if (*reinterpret_cast<unsigned int *>(container) == chestVTable) {
    ImGui::Separator();
    ImGui::Text("%s", GetLang().ReadString("ObjData", "od_chest", "Chest").c_str());
    ImGui::Separator();
    if (ImGui::Button(GetLang().ReadString("ObjData", "od_open", "Open").c_str(), {-FLT_MIN, 0}))
      QueueOnTC<CTCChest>(object, TCI_CONTAINER, [](CTCChest *chest) { chest->Open(); });
    if (ImGui::Button(GetLang().ReadString("ObjData", "od_close", "Close").c_str(), {-FLT_MIN, 0}))
      QueueOnTC<CTCChest>(object, TCI_CONTAINER, [](CTCChest *chest) { chest->Close(); });
    DrawKeys(object);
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
    ImGui::TextUnformatted(ShownName(def).c_str());
    ImGui::PopID();
  }
  DrawGold(object);
  DrawAddItem(object);
}
