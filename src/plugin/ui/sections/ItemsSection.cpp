#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../../CodePatches.h"
#include "../../HeroOutfit.h"
#include "../../HeroPreview.h"
#include "../../HeroWeapons.h"
#include "../../SwordBlast.h"
#include "../../WeaponDamage.h"
#include "../../menu/ItemParts.h"
#include "../../menu/DefNames.h"

// Giving items, clothing sets and the weapon in the hands

namespace {

const unsigned flags = FnInGame | FnPinnable;

// Categories of one kind, by their place in giveCategoryGroups
struct Kind {
  const char *title;
  std::vector<int> categories;
};

const Kind kinds[] = {
    {"give_food", {0, 14, 24}},
    {"give_weapons", {1, 10, 20, 16, 2, 11, 21, 15, 17, 22}},
    {"give_clothes", {5, 7, 4, 6, 3, 12, 25}},
    {"give_books", {9, 13, 19}},
    {"give_other", {8, 18}},
    {"give_skills", {26, 27}},
};

// the group of every category at once
const int allGroup = 25;

int kind = 0;
// the group whose items are listed
int openGroup = -1;

std::string GroupName(int group) {
  if (group >= giveSuitGroupBase)
    return GiveSuitName(group - giveSuitGroupBase);
  for (int i = 0; i < IM_ARRAYSIZE(giveCategoryGroups); i++)
    if (giveCategoryGroups[i] == group)
      return GiveCategoryNames()[i];
  return std::string();
}

void Question(const std::string &id, int group) {
  DrawConfirm(id.c_str(), GiveQuestion().c_str(), [group] { StartGiving(Game::Hero(), group); });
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
  const std::string &give = NewMenuText("NewMenu", giveCheckOnly ? "check" : "give");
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
  const std::string id = "give" + std::to_string(group);
  ImGui::BeginDisabled(GivingNow());
  if (ImGui::Button(give.c_str()))
    AskConfirm(id);
  ImGui::EndDisabled();
  if (canWear) {
    ImGui::SameLine();
    ImGui::BeginDisabled(GivingNow());
    if (ImGui::Button(wear.c_str()))
      WearSuit(group - giveSuitGroupBase);
    ImGui::EndDisabled();
  }
  Question(id, group);

  if (openGroup == group) {
    const std::vector<int> &rows = GiveGroupRows(group);
    const float height = (std::min)((int)rows.size(), 10) * ImGui::GetFrameHeightWithSpacing() +
                         style.WindowPadding.y * 2;
    DrawGiveItems(rows, givePotionState.load() != 0 && givePotionGroups.load() == group, height);
  }
  ImGui::PopID();
}

// the item picked in the open list stands in front of the camera
void Preview() {
  if (!givePreview || GivingNow())
    givePreviewItem = -1;
  if (givePreviewItem >= 0 && openGroup >= 0 && MatchesGiveGroup(givePreviewItem, openGroup))
    HeroPreview::Show(giveItems[givePreviewItem].name, false);
}

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

void Give(const std::string &) {
  Preview();
  Note(GetLang().ReadString("GiveAll", "description",
      "Select a category or give everything. Inventory capacity is limited by the game."));
  for (int i = 0; i < IM_ARRAYSIZE(kinds); i++) {
    const std::string &title = NewMenuText("NewMenu", kinds[i].title);
    if (i && ImGui::GetItemRectMax().x + ImGui::CalcTextSize(title.c_str()).x + ImGui::GetStyle().FramePadding.x * 4 <
                 ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x)
      ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button,
                          ImGui::GetStyleColorVec4(kind == i ? ImGuiCol_ButtonActive : ImGuiCol_Button));
    if (ImGui::Button(title.c_str()))
      kind = i;
    ImGui::PopStyleColor();
  }
  for (int category : kinds[kind].categories)
    GroupRow(giveCategoryGroups[category], GiveCategoryNames()[category], false);
  Result();
  DrawFunction("givecheck");
  DrawFunction("givemodel");

  ImGui::BeginDisabled(GivingNow());
  if (ImGui::Button(NewMenuText("NewMenu", "give_all").c_str()))
    AskConfirm("giveall");
  ImGui::EndDisabled();
  Question("giveall", allGroup);
}

void Suits(const std::string &) {
  Preview();
  if (HeroOutfit::Available())
    Note(GetLang().ReadString("GiveAll", "suit_wear_help",
        "Puts on the pieces of the set that are in the inventory, instead of the clothes worn now."));
  Result();
  for (int i = 0; i < IM_ARRAYSIZE(giveSuits); i++)
    GroupRow(giveSuitGroupBase + i, GiveSuitName(i), HeroOutfit::Available());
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

void RegisterItemsSection() {
  RegisterFunctions({
      FnBlock("~give", FnInGame, Give),
      FnToggle("givecheck", flags, [] { return giveCheckOnly; },
               [](bool on) {
                 if (!GivingNow())
                   giveCheckOnly = on;
               }),
      FnToggle("givemodel", flags, [] { return givePreview; },
               [](bool on) {
                 givePreview = on;
                 if (on && openGroup >= 0 && !GiveGroupRows(openGroup).empty())
                   givePreviewItem = GiveGroupRows(openGroup).front();
               }),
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
