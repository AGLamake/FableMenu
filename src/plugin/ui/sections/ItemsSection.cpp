#include "Sections.h"
#include "../Widgets.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../../CodePatches.h"
#include "../../Favorites.h"
#include "../../HeroOutfit.h"
#include "../../HeroPreview.h"
#include "../../HeroWeapons.h"
#include "../../SwordBlast.h"
#include "../../WeaponDamage.h"
#include "../../menu/ItemParts.h"
#include "../../menu/DefNames.h"
#include <algorithm>
#include <map>

// Giving items, clothing sets and the weapon in the hands

namespace {

const unsigned flags = FnInGame | FnPinnable;

// the titles of GiveKind, in the NewMenu section of lang.ini
const char *const kindTitles[numGiveKinds] = {
    "give_melee", "give_ranged", "give_augment", "items_trophies",
    "give_potions", "give_gifts", "give_produce", "give_other", "give_books", "give_magic", "give_expressions",
    "give_head", "give_hands", "give_torso", "give_legs", "give_feet",
    "give_haircuts", "give_beards", "give_tattoos",
    "give_styles"};

// the group of every category at once
const int allGroup = 25;

// the group whose items are listed
int openGroup = -1;

std::string GroupName(int group) {
  if (group >= giveKindGroupBase)
    return GiveKindName(group - giveKindGroupBase);
  if (group >= giveSuitGroupBase)
    return GiveSuitName(group - giveSuitGroupBase);
  for (int i = 0; i < IM_ARRAYSIZE(giveCategoryGroups); i++)
    if (giveCategoryGroups[i] == group)
      return GiveCategoryNames()[i];
  return std::string();
}

// what the last giving did, or does now
void Result() {
  const int state = givePotionState.load();
  if (state == 0)
    return;
  const int group = givePotionGroups.load();
  ImGui::TextUnformatted(GroupName(group).c_str());
  DrawGiveSummary(group, true);
  if (state == 4)
    ImGui::TextWrapped("%s", GetLang().ReadString("GiveAll", "unavailable",
        "Stopped: hero, inventory or world unavailable, or cancelled.").c_str());
}

// A line of a list: the name opens the items, the buttons stand at its right
void GroupRow(int group, const std::string &name, bool canWear) {
  ImGui::PushID(group);
  const std::string &give = NewMenuText("NewMenu", "give");
  const std::string &wear = NewMenuText("NewMenu", "wear");
  const ImGuiStyle &style = ImGui::GetStyle();
  float buttons = ImGui::CalcTextSize(give.c_str()).x + style.FramePadding.x * 2;
  if (canWear)
    buttons += ImGui::CalcTextSize(wear.c_str()).x + style.FramePadding.x * 2 + style.ItemSpacing.x;
  const std::string count = std::to_string(GiveGroupRows(group).size());
  buttons += ImGui::CalcTextSize(count.c_str()).x + style.ItemSpacing.x;
  const float left = ImGui::GetCursorPosX();
  const float width = ImGui::GetContentRegionAvail().x;

  const bool open = openGroup == group;
  ImGui::AlignTextToFramePadding();
  if (ImGui::Selectable(name.c_str(), open, ImGuiSelectableFlags_None,
                        ImVec2((std::max)(1.0f, width - buttons - style.ItemSpacing.x * 2), 0))) {
    openGroup = open ? -1 : group;
    givePreviewItem = -1;
    if (!open && givePreview && !GiveGroupRows(group).empty())
      givePreviewItem = GiveGroupRows(group).front();
  }
  ImGui::SameLine();
  ImGui::SetCursorPosX(left + width - buttons);
  ImGui::TextDisabled("%s", count.c_str());
  ImGui::SameLine();
  ImGui::BeginDisabled(GivingNow());
  if (MenuButton(give.c_str()))
    StartGiving(Game::Hero(), group);
  ImGui::EndDisabled();
  if (canWear) {
    ImGui::SameLine();
    ImGui::BeginDisabled(GivingNow());
    if (MenuButton(wear.c_str()))
      WearSuit(group - giveSuitGroupBase);
    ImGui::EndDisabled();
  }

  if (openGroup == group) {
    const std::vector<int> &rows = GiveGroupRows(group);
    const float height = ListHeight((int)rows.size(), ImGui::GetFrameHeightWithSpacing(), 10);
    DrawGiveItems(rows, givePotionState.load() != 0 && givePotionGroups.load() == group, height, true);
    ListDone();
  }
  ImGui::PopID();
}

SearchFilter itemFind;

// the shown and the internal name of an entry, for searching
const std::string &FindName(int index) {
  static std::vector<std::string> names;
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    generation = dictionaryGeneration;
    names.clear();
    for (int i = 0; i < IM_ARRAYSIZE(giveItems); i++)
      names.push_back(ToLowerUTF8((std::string(GiveItemShownName(i)) + " " + giveItems[i].name).c_str()));
  }
  return names[index];
}

// every entry that has the typed text
std::vector<int> FoundItems() {
  std::vector<int> found;
  for (int i = 0; i < IM_ARRAYSIZE(giveItems); i++)
    if (itemFind.Pass(FindName(i)))
      found.push_back(i);
  return found;
}

// the item picked in the open list stands in front of the camera
void Preview() {
  if (!givePreview || GivingNow())
    givePreviewItem = -1;
  if (givePreviewItem >= 0 &&
      (*itemFind.Text() || (openGroup >= 0 && MatchesGiveGroup(givePreviewItem, openGroup))))
    HeroPreview::Show(giveItems[givePreviewItem].name, false);
}

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

// whether any entry of the category can be carried more than once
bool Stackable(int group) {
  static std::map<int, bool> known;
  const auto found = known.find(group);
  if (found != known.end())
    return found->second;
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return false;
  bool stacks = false;
  for (const int i : GiveGroupRows(group)) {
    CCharString name((char *)giveItems[i].name);
    stacks = stacks || GiveCountable(i, defs->GetDefGlobalIndexFromName(&name));
  }
  // the limits are read with the game running, so only a yes is kept
  if (stacks)
    known[group] = true;
  return stacks;
}

// A page or a block with the items of one inventory category
void Kind(const std::string &kind) {
  int at = 0;
  while (at < numGiveKinds && kind != giveKindIds[at])
    at++;
  if (at == numGiveKinds)
    return;
  const int group = giveKindGroupBase + at;
  const std::vector<int> &rows = GiveGroupRows(group);
  if (openGroup != group) {
    openGroup = group;
    givePreviewItem = givePreview && !rows.empty() ? rows.front() : -1;
  }
  Preview();

  ImGui::PushID(group);
  static int count = 1;
  const bool stacks = Stackable(group);
  ImGui::BeginDisabled(GivingNow());
  if (MenuButton(NewMenuText("NewMenu", "give_section").c_str()))
    StartGiving(Game::Hero(), group, stacks ? count : 1);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextDisabled("%d", (int)rows.size());
  if (stacks) {
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
    if (ImGui::InputInt("##count", &count))
      count = (std::max)(1, (std::min)(count, 999));
    ImGui::SameLine();
    ImGui::TextDisabled("%s", NewMenuText("NewMenu", "give_each").c_str());
  }

  // a long list can be searched
  static SearchFilter kindFind;
  static int searched = -1;
  if (searched != group) {
    searched = group;
    kindFind.Clear();
  }
  std::vector<int> shown = rows;
  if (rows.size() > 8) {
    ImGui::SetNextItemWidth(-FLT_MIN);
    kindFind.DrawHint("##kind_find", NewMenuText("NewMenu", "give_find").c_str());
    if (*kindFind.Text())
      shown.erase(std::remove_if(shown.begin(), shown.end(), [](int i) { return !kindFind.Pass(FindName(i)); }),
                  shown.end());
  }
  if (shown.empty() && !rows.empty()) {
    Note(NewMenuText("NewMenu", "give_none"));
  } else {
    const float height = ListHeight((int)shown.size(), ImGui::GetFrameHeightWithSpacing(), 14);
    Favorites::First("items", shown, [](int i) { return std::string(giveItems[i].name); });
    DrawGiveItems(shown, givePotionState.load() != 0 && givePotionGroups.load() == group, height, true, true);
    ListDone();
  }
  ImGui::PopID();
  Result();
  DrawFunction("givemodel");
}

// the inventory as a whole: search and everything at once
void Give(const std::string &) {
  Preview();
  Note(GetLang().ReadString("GiveAll", "description",
      "Select a category or give everything. Inventory capacity is limited by the game."));
  ImGui::SetNextItemWidth(-FLT_MIN);
  itemFind.DrawHint("##item_find", NewMenuText("NewMenu", "give_find").c_str());
  if (*itemFind.Text()) {
    const std::vector<int> found = FoundItems();
    if (found.empty()) {
      Note(NewMenuText("NewMenu", "give_none"));
    } else {
      const float height = ListHeight((int)found.size(), ImGui::GetFrameHeightWithSpacing(), 12);
      std::vector<int> marked = found;
      Favorites::First("items", marked, [](int i) { return std::string(giveItems[i].name); });
      DrawGiveItems(marked, false, height, true, true);
      ListDone();
    }
    DrawFunction("givemodel");
    return;
  }
  Result();

  ImGui::BeginDisabled(GivingNow());
  if (MenuButton(NewMenuText("NewMenu", "give_all").c_str()))
    StartGiving(Game::Hero(), allGroup);
  ImGui::EndDisabled();
  DrawFunction("givemodel");
}

void Suits(const std::string &) {
  Preview();
  if (HeroOutfit::Available())
    Note(GetLang().ReadString("GiveAll", "suit_wear_help",
        "Puts on the pieces of the set that are in the inventory, instead of the clothes worn now."));
  for (int i = 0; i < IM_ARRAYSIZE(giveSuits); i++)
    GroupRow(giveSuitGroupBase + i, GiveSuitName(i), HeroOutfit::Available());
  Result();
  DrawFunction("givemodel");
}

void Augmentations(const std::string &) {
  CThing *weapon = AugmentedWeapon(Game::Hero());
  if (!weapon) {
    ImGui::TextDisabled("%s", GetLang().ReadString("Weapon", "weapon_so_selected_weapon", "No selected weapon").c_str());
    return;
  }
  static DefNameCache names;
  CTCObjectAugmentations *augs = (CTCObjectAugmentations *)weapon->GetTC(TCI_OBJECT_AUGMENTATIONS);
  ImGui::TextUnformatted(names.Get(weapon, weapons_dir).display.c_str());
  ImGui::TextDisabled(GetLang().ReadString("Weapon", "weapon_dmg_multi", "Damage Multiplier: %f").c_str(),
                      augs->GetDamageMultiplier());
  ImGui::TextDisabled(GetLang().ReadString("Weapon", "weapon_exp_multi", "Expirience Multiplier: %f").c_str(),
                      augs->GetExperienceMultiplier());
  DrawFunction("augname");
}

// the translated name of an augmentation, its internal name if unknown
std::string AugmentationText(const std::string &internal) {
  const auto id = object_original_to_id.find(internal);
  if (id != object_original_to_id.end()) {
    const auto entry = object_dir.find(id->second);
    if (entry != object_dir.end())
      return entry->second.translate;
  }
  return internal;
}

// every slot with what is in it, a change is made at once
void Slots(const std::string &) {
  CThing *weapon = AugmentedWeapon(Game::Hero());
  if (!weapon)
    return;
  CTCObjectAugmentations *augs = (CTCObjectAugmentations *)weapon->GetTC(TCI_OBJECT_AUGMENTATIONS);
  const int slots = augs->GetNumberOfSlots();
  if (!slots)
    ImGui::TextDisabled("%s", GetLang().ReadString("Weapon", "weapon_no_slots", "No Slots Available").c_str());
  const std::string &empty = NewMenuText("NewMenu", "aug_empty");
  for (int i = 0; i < slots; i++) {
    ImGui::PushID(i);
    ImGui::AlignTextToFramePadding();
    ImGui::Text(NewMenuText("NewMenu", "aug_slot").c_str(), i + 1);
    ImGui::SameLine(ImGui::GetFontSize() * 6.0f);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
    const std::string current = SlotAugmentation(augs, i);
    if (ImGui::BeginCombo("##aug", current.empty() ? empty.c_str() : AugmentationText(current).c_str())) {
      if (ImGui::Selectable(empty.c_str(), current.empty()))
        RemoveAugmentation(weapon, i);
      for (const auto &augmentation : AugmentationList()) {
        const auto entry = object_dir.find(augmentation.first);
        if (entry == object_dir.end())
          continue;
        ImGui::PushID(augmentation.first.c_str());
        if (ImGui::Selectable(entry->second.translate.c_str(), augmentation.second == current))
          AttachAugmentation(weapon, augmentation.second.c_str(), i);
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    ImGui::PopID();
  }
}

bool DamageChanged() {
  if (!WeaponDamage::Install())
    return false;
  for (const bool ranged : {false, true}) {
    CThing *weapon = HeroWeapons::Active(Game::Hero(), ranged);
    if (weapon && WeaponDamage::Get(weapon) != 1.0f)
      return true;
  }
  return false;
}

void ResetDamage() {
  for (const bool ranged : {false, true}) {
    if (CThing *weapon = HeroWeapons::Active(Game::Hero(), ranged)) {
      WeaponDamage::Set(weapon, 1.0f);
      WeaponDamage::Save(weapon);
    }
  }
}

std::vector<std::string> Blasts() {
  std::vector<std::string> names{GetLang().ReadString("Blast", "off", "Off")};
  for (int i = 0; i < SwordBlast::numBlasts; ++i)
    names.push_back(GetLang().ReadString("Blast", SwordBlast::blasts[i].key, SwordBlast::blasts[i].name));
  return names;
}

} // namespace

// the kinds as the pages of the layout name them, in the order of GiveKind
const char *const giveKindIds[numGiveKinds] = {
    "melee", "ranged", "augment", "trophies",
    "potions", "gifts", "produce", "other", "books", "magic", "expressions",
    "head", "hands", "torso", "legs", "feet",
    "haircuts", "beards", "tattoos",
    "styles"};

std::string GiveKindName(int kind) { return NewMenuText("NewMenu", kindTitles[kind]); }

void RegisterItemsSection() {
  RegisterFunctions({
      FnBlock("~give", FnInGame, Give),
      FnToggle("givemodel", flags, [] { return givePreview; },
               [](bool on) {
                 givePreview = on;
                 if (on && openGroup >= 0 && !GiveGroupRows(openGroup).empty())
                   givePreviewItem = GiveGroupRows(openGroup).front();
               }),
      FnBlock("~kind", FnInGame, Kind),
      FnBlock("~suits", FnInGame, Suits),

      FnBlock("~augs", FnInGame, Augmentations),
      FnBlock("augname", FnInGame, Slots),
      When([] { return CodePatches::Available(CodePatches::NoSlotsLimit); },
           FnToggle("auglimit", flags, [] { return slotsLimit; },
                    [](bool on) {
                      slotsLimit = on;
                      SetSlotsLimitDisabled(on);
                      RememberToggle(RT_NO_SLOTS_LIMIT, slotsLimit);
                    })),
      When([] { return AugmentedWeapon(Game::Hero()) != nullptr; },
           FnButton("augslot", flags,
                    [] {
                      QueueOnTC<CTCObjectAugmentations>(
                          AugmentedWeapon(Game::Hero()), TCI_OBJECT_AUGMENTATIONS,
                          [](CTCObjectAugmentations *weapon) { weapon->AddNewSlot(); });
                    })),

      When([] { return WeaponDamage::Install(); },
           Picker("wdmg", flags, [] { DrawWeaponDamageRows(false); })),
      When(DamageChanged, FnButton("wdmgreset", flags, ResetDamage)),

      When([] { return SwordBlast::Install(); },
           FnChoice("blast", flags | FnDev, Blasts, [] { return SwordBlast::Chosen() + 1; },
                    [](int index) { SwordBlast::Choose(index - 1); })),

      Picker("npcweapon", FnInGame | FnDev, [] { DrawSpecialWeapons("##v"); }),
  });
}
