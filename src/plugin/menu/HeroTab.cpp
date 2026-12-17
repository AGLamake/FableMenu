#include "MenuCommon.h"
#include "../ui/Widgets.h"
#include "DefNames.h"
#include "HeroParts.h"
#include "ItemParts.h"
#include "SearchList.h"
#include "../ui/Strings.h"
#include "../../fable/GameAccess.h"
#include "../HeroOutfit.h"
#include "../ModelCatalog.h"
#include "../NpcModels.h"
#include "../HeroPreview.h"
#include "../HeroTattoos.h"
#include "../HeroAbilities.h"
#include "../HeroProgress.h"
#include "../HeroHands.h"
#include "../HeroWeapons.h"
#include "../SpellEffects.h"
#include "../AbilityTuning.h"
#include "../GhostCreatures.h"
#include "../SwordBlast.h"
#include "../WeaponDamage.h"
#include "../HeroSize.h"
#include "../ClothingLock.h"
#include <unordered_map>
#include "../ui/CardRows.h"

static void DrawModelResult(CharacterAppearance::ModelResult status);

static std::string BodyModelName(unsigned int id, unsigned int own) {
  if (id == own)
    return GetLang().ReadString("Appearance", "ap_model_own", "The hero's own body");
  if (const auto *model = NpcModels::Find(id)) {
    auto name = ListName(crt_dir, model->definition);
    if (model->undressed)
      name += " " + GetLang().ReadString("Appearance", "ap_model_undressed", "(body without clothes)");
    return name + " (" + std::to_string(id) + ")";
  }
  return (id == FableBody::heroModels[0]
              ? GetLang().ReadString("Appearance", "ap_model_hero_adult", "Adult hero")
              : GetLang().ReadString("Appearance", "ap_model_hero_young", "Young hero")) +
      " (" + std::to_string(id) + ")";
}

// The hero's own body, the other age of it, and the bodies of the game's NPCs
static void DrawHeroBodies(CThing *hero, unsigned int own, FableBody::ModelGroup ages, const char *label) {
  const auto preview = CharacterAppearance::PreviewModel(hero);
  const unsigned int current = preview ? preview : own;
  ImGui::BeginDisabled(CharacterAppearance::RequestBusy());
  SearchPick pick;
  if (SearchCombo(label, BodyModelName(current, own), [own, ages](SearchRows &rows) {
        AddSearchRow(rows, (int)own, BodyModelName(own, own));
        for (auto id = ages.begin; id != ages.end; ++id) {
          if (*id != own)
            AddSearchRow(rows, (int)*id, BodyModelName(*id, own));
        }
        std::vector<std::pair<std::string, unsigned int>> named;
        for (const auto &model : NpcModels::models)
          named.push_back({BodyModelName(model.id, own), model.id});
        std::sort(named.begin(), named.end());
        for (const auto &entry : named)
          AddSearchRow(rows, (int)entry.second, entry.first);
      }, (int)current, pick))
    CharacterAppearance::RequestModel(hero, (unsigned int)pick.id == own ? 0 : pick.id, true);
  ImGui::EndDisabled();
}

void DrawCharacterModels(CThing *thing, bool hero, const char *ownLabel) {
  const auto source = CharacterAppearance::BodyModel(thing);
  const auto models = FableBody::CompatibleModels(hero, source);
  if (!models.begin) {
    if (!hero)
      return;
    ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", "ap_model_unavailable",
        "No compatible body models for this character. Eyes are separate.").c_str());
    return;
  }

  const auto preview = CharacterAppearance::PreviewModel(thing);
  const auto &label = GetLang().ReadString("Appearance", "ap_model", "Body ModelID");
  if (hero) {
    DrawHeroBodies(thing, source, models, ownLabel ? ownLabel : label.c_str());
  } else {
    ImGui::BeginDisabled(CharacterAppearance::RequestBusy());
    if (ImGui::BeginCombo(ownLabel ? ownLabel : label.c_str(), std::to_string(preview ? preview : source).c_str())) {
      for (auto model = models.begin; model != models.end; ++model) {
        const auto option = std::to_string(*model);
        if (ImGui::Selectable(option.c_str(), *model == (preview ? preview : source)))
          CharacterAppearance::RequestModel(thing, *model == source ? 0 : *model, hero);
      }
      ImGui::EndCombo();
    }
    ImGui::EndDisabled();
  }
  if (ownLabel) {
    if (hero)
      DrawModelResult(CharacterAppearance::LastModelResult(thing));
    return;
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_model_help",
      "Choose the hero's own body to get it back; loading a game does the same. With the body of an NPC the clothes, the hair and the look of the hero's growth are not shown, and come back with the own body. Some NPCs put their clothes on separately, so they have only the body. Eyes are chosen separately.").c_str());
  if (hero)
    DrawModelResult(CharacterAppearance::LastModelResult(thing));
}

// biped eye meshes from the game's mesh list
const EyeMesh eyeMeshes[] = {
    {120, "ap_eye_hero", "Hero"},
    {94, "ap_eye_brown", "Brown"},
    {8111, "ap_eye_brown_dark", "Dark brown"},
    {8112, "ap_eye_blue_dark", "Dark blue"},
    {8110, "ap_eye_green", "Green"},
    {8109, "ap_eye_grey", "Grey"},
    {8108, "ap_eye_grey_dark", "Dark grey"},
    {8107, "ap_eye_grey_dark2", "Dark grey 2"},
    {8106, "ap_eye_grey_old", "Grey, old"},
    {8105, "ap_eye_evil", "Evil"},
    {3908, "ap_eye_ghost", "Ghost"},
    {8104, "ap_eye_ghost2", "Ghost 2"},
    {7673, "ap_eye_jack", "Jack of Blades"},
};
const int numEyeMeshes = IM_ARRAYSIZE(eyeMeshes);

void DrawEyeModels(CThing *thing, bool hero, const char *ownLabel) {
  const auto current = CharacterAppearance::EyeModel(thing);
  const auto &own = GetLang().ReadString("Appearance", "ap_eyes_own", "Own eyes");
  const auto &none = GetLang().ReadString("Appearance", "ap_eyes_none", "No eyes");
  std::string shown = current == CharacterAppearance::noEyes ? none : own;
  for (const auto &eye : eyeMeshes) {
    if (eye.id == current)
      shown = GetLang().ReadString("Appearance", eye.key, eye.name);
  }

  ImGui::BeginDisabled(CharacterAppearance::RequestBusy());
  if (ImGui::BeginCombo(
          ownLabel ? ownLabel : GetLang().ReadString("Appearance", "ap_eyes", "Eyes (experimental)").c_str(),
          shown.c_str())) {
    if (ImGui::Selectable(own.c_str(), current == 0))
      CharacterAppearance::RequestEyes(thing, 0, hero);
    if (ImGui::Selectable(none.c_str(), current == CharacterAppearance::noEyes))
      CharacterAppearance::RequestEyes(thing, CharacterAppearance::noEyes, hero);
    for (const auto &eye : eyeMeshes) {
      if (ImGui::Selectable(GetLang().ReadString("Appearance", eye.key, eye.name).c_str(), eye.id == current))
        CharacterAppearance::RequestEyes(thing, eye.id, hero);
    }
    ImGui::EndCombo();
  }
  ImGui::EndDisabled();
  if (!ownLabel) {
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Appearance", "ap_eyes_help",
        "Replaces or hides the eye mesh the game attaches to the head. Not tested on every character; loading a save returns the creature's own eyes.").c_str());
  }

  const auto status = CharacterAppearance::LastModelResult(thing);
  if (status == CharacterAppearance::ModelResult::Missing ||
      status == CharacterAppearance::ModelResult::NotStatic ||
      status == CharacterAppearance::ModelResult::Unavailable)
    ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", "ap_eyes_failed",
        "These eyes could not be used for this character.").c_str());
}

// Picking a static model by name instead of typing its number
static void DrawModelCatalog(CThing *thing, int &model, bool busy) {
  if (!ImGui::TreeNode(GetLang().ReadString("Models", "title", "Choose a model from the list").c_str()))
    return;
  static int category = 0;
  static SearchFilter filter;
  const auto label = [](int index) {
    return GetLang().ReadString("Models", ModelCatalog::categories[index].key, ModelCatalog::categories[index].label);
  };
  ImGui::SetNextItemWidth(-FLT_MIN);
  if (ImGui::BeginCombo("##modelcategory", label(category).c_str())) {
    for (int i = 0; i < IM_ARRAYSIZE(ModelCatalog::categories); ++i) {
      if (ImGui::Selectable(label(i).c_str(), i == category))
        category = i;
    }
    ImGui::EndCombo();
  }
  ImGui::TextUnformatted(GetLang().ReadString("Models", "search", "Search models").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Models", "help",
      "A click on a name shows that model at once. Only the look changes, and only for objects that do not move on their own.").c_str());
  filter.Draw("##modelsearch", -FLT_MIN);

  // names of the whole catalog, rebuilt when the language changes
  static std::vector<std::string> names;
  static std::vector<std::string> searches;
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    generation = dictionaryGeneration;
    names.clear();
    searches.clear();
    for (const auto &entry : ModelCatalog::models) {
      auto found = findValue(object_dir, entry.object);
      if (isPairEmpty(found))
        found = findValue(building_dir, entry.object);
      names.push_back(isPairEmpty(found) ? entry.object : found.second.translate);
      searches.push_back(ToLowerUTF8((names.back() + "\n" + entry.object).c_str()));
    }
  }
  // filtered again only when the search, the category or the names change
  static std::vector<int> shown;
  static std::string shownFilter;
  static int shownCategory = -1;
  static int shownGeneration = -1;
  if (shownGeneration != generation || shownCategory != category || shownFilter != filter.Text()) {
    shownGeneration = generation;
    shownCategory = category;
    shownFilter = filter.Text();
    shown.clear();
    for (int i = 0; i < IM_ARRAYSIZE(ModelCatalog::models); ++i) {
      if (ModelCatalog::models[i].category == category && filter.Pass(searches[i]))
        shown.push_back(i);
    }
  }

  ImGui::BeginChild("##modellist", {0, 200}, true);
  ImGuiListClipper clipper;
  clipper.Begin((int)shown.size());
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const auto &entry = ModelCatalog::models[shown[row]];
      ImGui::PushID(shown[row]);
      if (ImGui::Selectable(names[shown[row]].c_str(), model == entry.id) && !busy) {
        model = entry.id;
        CharacterAppearance::RequestItemModel(thing, entry.id, true);
      }
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s (%u)", entry.object, entry.id);
      ImGui::PopID();
    }
  }
  ImGui::EndChild();
  ImGui::TreePop();
}

static void DrawModelResult(CharacterAppearance::ModelResult status);

void DrawCustomModel(CThing *thing, int &model, bool item) {
  const auto source = item ? CharacterAppearance::ItemModel(thing)
                           : CharacterAppearance::BodyModel(thing);
  if (!source) {
    if (item)
      ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", "ap_item_model_unavailable",
          "Model replacement is unavailable for this object's rendering mode.").c_str());
    else
      ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", "ap_custom_model_unavailable",
          "Body replacement is unavailable for this NPC's rendering mode.").c_str());
    return;
  }

  const auto preview = CharacterAppearance::PreviewModel(thing);
  const auto status = CharacterAppearance::LastModelResult(thing);
  const bool busy = CharacterAppearance::RequestBusy();
  ImGui::Text(GetLang().ReadString("Appearance", "ap_custom_model_ids",
      "Original ModelID: %u. Current: %u.").c_str(), source, preview ? preview : source);
  ImGui::TextUnformatted(GetLang().ReadString("Appearance", "ap_custom_model",
      "Custom ModelID").c_str());
  ImGui::SameLine();
  if (item)
    ShowHelpMarker(GetLang().ReadString("Appearance", "ap_item_model_help",
        "Enter a mesh ID of the same type from the loaded model bank: static for most objects, skinned with the same bones for animated ones. Only the look changes; collision and the item itself stay the same. Loading or restoring the original ends the preview.").c_str());
  else
    ShowHelpMarker(GetLang().ReadString("Appearance", "ap_custom_model_help",
        "Enter a skinned mesh ID from the loaded model bank. The game checks the main mesh's bones. Loading or restoring the original ends the preview.").c_str());
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputInt("##CustomModel", &model, 0);
  ImGui::BeginDisabled(model <= 0 || busy);
  if (ImGui::Button(GetLang().ReadString("Appearance", "ap_custom_model_apply",
          "Preview##NpcModel").c_str())) {
    if (item)
      CharacterAppearance::RequestItemModel(thing, static_cast<unsigned int>(model), true);
    else
      CharacterAppearance::RequestModel(thing, static_cast<unsigned int>(model), false, true);
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(!preview || busy);
  if (ImGui::Button(GetLang().ReadString("Appearance", "ap_custom_model_reset",
          "Restore original##NpcModel").c_str())) {
    if (item)
      CharacterAppearance::RequestItemModel(thing, 0);
    else
      CharacterAppearance::RequestModel(thing, 0, false);
  }
  ImGui::EndDisabled();
  if (item && ModelCatalog::Contains(source))
    DrawModelCatalog(thing, model, busy);
  DrawModelResult(status);
}

void DrawCardModel(CThing *thing, int &model, bool item) {
  const auto source = item ? CharacterAppearance::ItemModel(thing) : CharacterAppearance::BodyModel(thing);
  if (!source) {
    CardRows::Note(item ? GetLang().ReadString("Appearance", "ap_item_model_unavailable",
                              "Model replacement is unavailable for this object's rendering mode.")
                        : GetLang().ReadString("Appearance", "ap_custom_model_unavailable",
                              "Body replacement is unavailable for this NPC's rendering mode."));
    return;
  }
  const auto preview = CharacterAppearance::PreviewModel(thing);
  const bool busy = CharacterAppearance::RequestBusy();
  const std::string &name = NewMenuText("NewMenu", "card_model");
  // nothing typed yet shows the one in use
  int typed = model > 0 ? model : (int)(preview ? preview : source);
  CardRows::Row(name, ImGui::GetFontSize() * 6.0f);
  if (ImGui::InputInt("##model", &typed, 0))
    model = typed;
  CardRows::EndRow(name, NewMenuText("NewMenu", "card_model_hint"));
  ImGui::BeginDisabled(typed <= 0 || busy);
  if (CardRows::Button(NewMenuText("NewMenu", "card_model_show"), ButtonLook::Plain,
                       NewMenuText("NewMenu", "card_model_show_hint"))) {
    if (item)
      CharacterAppearance::RequestItemModel(thing, static_cast<unsigned int>(typed), true);
    else
      CharacterAppearance::RequestModel(thing, static_cast<unsigned int>(typed), false, true);
  }
  ImGui::EndDisabled();
  ImGui::BeginDisabled(!preview || busy);
  if (CardRows::Button(NewMenuText("NewMenu", "card_model_back"), ButtonLook::Plain,
                       NewMenuText("NewMenu", "card_model_back_hint"))) {
    model = 0;
    if (item)
      CharacterAppearance::RequestItemModel(thing, 0);
    else
      CharacterAppearance::RequestModel(thing, 0, false);
  }
  ImGui::EndDisabled();
  CardRows::NewLine();
  if (item && ModelCatalog::Contains(source))
    DrawModelCatalog(thing, model, busy);
  DrawModelResult(CharacterAppearance::LastModelResult(thing));
}

static void DrawModelResult(CharacterAppearance::ModelResult status) {
  using CharacterAppearance::ModelResult;
  const char *key = nullptr;
  const char *message = nullptr;
  switch (status) {
  case ModelResult::Pending:
    key = "ap_custom_model_pending";
    message = "Checking model compatibility...";
    break;
  case ModelResult::Missing:
    key = "ap_custom_model_missing";
    message = "This ModelID is missing from the loaded model bank.";
    break;
  case ModelResult::NotAnimated:
    key = "ap_custom_model_not_animated";
    message = "A skinned body mesh is required.";
    break;
  case ModelResult::NotStatic:
    key = "ap_item_model_not_static";
    message = "A static mesh of the same type is required.";
    break;
  case ModelResult::Incompatible:
    key = "ap_custom_model_incompatible";
    message = "Bone names or hierarchy differ from the original mesh.";
    break;
  case ModelResult::Unavailable:
    key = "ap_custom_model_failed";
    message = "The game could not load the mesh or the NPC is unavailable.";
    break;
  default:
    break;
  }
  if (message)
    ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", key, message).c_str());
}

std::string WeaponModelName(const FableItems::ItemModel &model) {
  auto translated = findValue(weapons_dir, model.object);
  if (isPairEmpty(translated))
    translated = findValue(object_dir, model.object);
  return isPairEmpty(translated) ? model.object : translated.second.translate;
}

bool FindWeaponLook(CThing *holder, bool hero, int slot, WeaponLook &look) {
  CTCCarrying *carrying = (CTCCarrying *)holder->GetTC(TCI_CARRYING);
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!carrying || !defs)
    return false;
  static const char *slotNames[] = {"CARRY_SLOT_PRIMARY_SHEATHE", "CARRY_SLOT_SECONDARY_SHEATHE",
                                    "CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND",
                                    "CARRY_SLOT_BOTH_HANDS"};
  static int slots[5] = {-1, -1, -1, -1, -1};
  static bool resolved = false;
  if (!resolved) {
    for (int i = 0; i < 5; ++i) {
      CCharString name((char *)slotNames[i]);
      slots[i] = defs->GetDefGlobalIndexFromName(&name);
    }
    resolved = true;
  }

  static DefNameCache names;
  look.weapon = slots[slot] >= 0 ? carrying->GetThingInCarrySlot(slots[slot]) : nullptr;
  bool animated = false;
  look.source = look.weapon ? CharacterAppearance::ItemModel(look.weapon, &animated) : 0;
  look.group = FableItems::WeaponModels(look.source);
  // a creature's weapon may be in none of the groups, the new model is checked when it is loaded
  look.ownName.clear();
  if (!hero && look.source && !look.group.begin && look.weapon->HasTC(TCI_WEAPON)) {
    const DefName &name = names.Get(look.weapon, weapons_dir);
    look.group = FableItems::ModelsForWeapon(name.internal.c_str(), animated);
    look.ownName = name.display;
  }
  return look.group.begin && look.group.animated == animated;
}

void DrawWeaponModels(CThing *holder, bool hero, int only, const char *ownLabel) {
  if (!holder->GetTC(TCI_CARRYING) || !CGameDefinitionManager::GetDefinitionManager())
    return;

  bool shown = false;
  const bool busy = CharacterAppearance::RequestBusy();
  for (int i = 0; i < (hero ? 4 : 5); ++i) {
    WeaponLook weaponLook;
    if (!FindWeaponLook(holder, hero, i, weaponLook))
      continue;
    CThing *weapon = weaponLook.weapon;
    const auto source = weaponLook.source;
    const auto group = weaponLook.group;
    const std::string &ownName = weaponLook.ownName;
    shown = true;
    const auto preview = CharacterAppearance::PreviewModel(weapon);
    const auto current = group.Find(preview ? preview : source);
    const bool melee = group.begin == FableItems::meleeModels;
    if (only >= 0 && only != (melee ? meleeOnly : rangedOnly))
      continue;
    const auto &label = (ownLabel ? std::string(ownLabel)
                                  : GetLang().ReadString("Appearance", melee ? "ap_weapon_melee" : "ap_weapon_ranged",
                                        melee ? "Melee weapon model" : "Ranged weapon model")) +
        "##WeaponModel" + std::to_string(i);
    ImGui::BeginDisabled(busy);
    SearchPick pick;
    if (SearchCombo(label.c_str(), current ? WeaponModelName(*current) : ownName, [&](SearchRows &rows) {
          if (!ownName.empty())
            AddSearchRow(rows, 0, ownName);
          for (auto model = group.begin; model != group.end; ++model)
            AddSearchRow(rows, (int)model->id, WeaponModelName(*model));
        }, current && (preview || ownName.empty()) ? (int)current->id : 0, pick)) {
      const auto model = (unsigned int)pick.id;
      CharacterAppearance::RequestItemModel(weapon, model == source ? 0 : model, model && !ownName.empty());
    }
    ImGui::EndDisabled();
    if (!hero)
      DrawModelResult(CharacterAppearance::LastModelResult(weapon));
  }
  if (ownLabel) {
    if (!shown)
      ImGui::TextDisabled("%s", GetLang().ReadString("Weapon", "weapon_so_selected_weapon", "No selected weapon").c_str());
    return;
  }
  if (!shown) {
    if (!hero)
      ImGui::TextDisabled("%s", GetLang().ReadString("Appearance", "ap_weapon_npc_none",
          "No weapon whose model can be changed.").c_str());
    return;
  }
  if (!hero) {
    ShowHelpMarker(GetLang().ReadString("Appearance", "ap_weapon_npc_help",
        "Changes only how the weapons in this one's hands and on its back look. Select the weapon's own model to restore it. If the game makes a new weapon for the creature, the model has to be chosen again.").c_str());
    return;
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_weapon_help",
      "Changes only how the equipped weapon looks: damage, augments and the item stay the same. Select the weapon's own model to restore it. The preview belongs to this weapon until you load a game and is not saved.").c_str());
}

static void DrawHeroSize() {
  if (!HeroSize::Available())
    return;
  const auto row = [](const char *id, const char *label, float size, void (*set)(float)) {
    ImGui::PushID(id);
    ImGui::PushItemWidth(120);
    if (LimitedFloat("##size", &size, HeroSize::minSize, HeroSize::maxSize))
      set(size);
    if (ImGui::IsItemDeactivatedAfterEdit())
      HeroSize::Save();
    ImGui::PopItemWidth();
    ImGui::SameLine();
    ImGui::BeginDisabled(size == 1.0f);
    if (ImGui::Button(GetLang().ReadString("Appearance", "ap_size_reset", "Reset").c_str())) {
      set(1.0f);
      HeroSize::Save();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    ImGui::PopID();
  };
  row("HeroSize", GetLang().ReadString("Appearance", "ap_size_hero", "Hero's size").c_str(), HeroSize::Hero(),
      HeroSize::SetHero);
  row("WeaponSize", GetLang().ReadString("Appearance", "ap_size_weapon", "Weapon size").c_str(), HeroSize::Weapon(),
      HeroSize::SetWeapon);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_size_help",
      "1 is the game's own size. The weapon size is for your melee and ranged weapons, in the hands and on the back. Changes only the looks: reach, damage and speed stay the same. Kept between launches.").c_str());
}

std::string SpecialWeaponName(int weapon) {
  const auto &entry = HeroWeapons::weapons[weapon];
  auto translated = findValue(object_dir, entry.object);
  return isPairEmpty(translated) ? entry.name : translated.second.translate;
}

void DrawSpecialWeapons(const char *ownLabel) {
  const int current = HeroWeapons::Requested();
  const auto &label = ownLabel ? std::string(ownLabel)
                               : GetLang().ReadString("Weapon", "weapon_special", "Equip NPC weapon (experimental)");
  SearchPick pick;
  if (SearchCombo(label.c_str(), current >= 0 ? SpecialWeaponName(current) : "", [](SearchRows &rows) {
        for (int i = 0; i < HeroWeapons::numWeapons; ++i)
          AddSearchRow(rows, i, SpecialWeaponName(i));
      }, current, pick))
    HeroWeapons::Request(pick.id);
  if (!ownLabel) {
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Weapon", "weapon_special_help",
        "Puts the weapon into the inventory if it is not there and makes it the active melee or ranged weapon, as the weapons screen does. The previous weapon stays in the inventory. Some of these weapons are hidden in the weapons screen: choose your weapon there to switch back.").c_str());
  }

  const char *key = nullptr;
  const char *message = nullptr;
  switch (HeroWeapons::GetStatus()) {
  case HeroWeapons::Status::Waiting:
    key = "weapon_special_waiting";
    message = "Equipping...";
    break;
  case HeroWeapons::Status::Equipped:
    key = "weapon_special_done";
    message = "Equipped.";
    break;
  case HeroWeapons::Status::Drawn:
    key = "weapon_special_drawn";
    message = "Put the weapon away first.";
    break;
  case HeroWeapons::Status::Failed:
    key = "weapon_special_failed";
    message = "The game could not equip this weapon.";
    break;
  case HeroWeapons::Status::Unavailable:
    key = "weapon_special_unavailable";
    message = "Not available in this version of the game.";
    break;
  default:
    break;
  }
  if (message)
    ImGui::TextWrapped("%s", GetLang().ReadString("Weapon", key, message).c_str());
}

std::string HandItemName(int item) {
  if (item < 0)
    return GetLang().ReadString("Appearance", "ap_hand_none", "None");
  auto translated = findValue(object_dir, HeroHands::items[item].object);
  return isPairEmpty(translated) ? HeroHands::items[item].name : translated.second.translate;
}

std::string ShieldName(const HeroHands::Look &shield) {
  return GetLang().ReadString("Appearance", shield.key, shield.name);
}

static std::string HandLookName(unsigned int mesh) {
  for (int i = 0; i < HeroHands::numShields; ++i) {
    if (HeroHands::shields[i].mesh == mesh)
      return ShieldName(HeroHands::shields[i]);
  }
  for (int i = 0; i < HeroHands::numProps; ++i) {
    if (HeroHands::props[i].mesh == mesh)
      return ShieldName(HeroHands::props[i]);
  }
  for (const auto &model : FableItems::meleeModels) {
    if (model.id == mesh)
      return WeaponModelName(model);
  }
  return std::to_string(mesh);
}

void DrawHeroHandItem(const char *ownLabel) {
  const int current = HeroHands::Requested();
  const unsigned int look = HeroHands::RequestedLook();
  const auto &label = GetLang().ReadString("Appearance", "ap_hand_item", "Item in left hand (experimental)");
  const auto preview = look ? HandLookName(look) : HandItemName(current);
  SearchPick pick;
  // looks go after the items, by their meshes
  const int firstLook = HeroHands::numItems;
  if (SearchCombo(ownLabel ? ownLabel : label.c_str(), preview, [firstLook](SearchRows &rows) {
        for (int i = -1; i < HeroHands::numItems; ++i)
          AddSearchRow(rows, i, HandItemName(i));
        for (int i = 0; i < HeroHands::numProps; ++i)
          AddSearchRow(rows, firstLook + HeroHands::props[i].mesh, ShieldName(HeroHands::props[i]));
        for (int i = 0; i < HeroHands::numShields; ++i)
          AddSearchRow(rows, firstLook + HeroHands::shields[i].mesh, ShieldName(HeroHands::shields[i]));
        for (const auto &model : FableItems::meleeModels)
          AddSearchRow(rows, firstLook + model.id, WeaponModelName(model));
      }, look ? firstLook + (int)look : current, pick)) {
    if (pick.id < firstLook)
      HeroHands::Request(pick.id);
    else
      HeroHands::RequestLook(pick.id - firstLook);
  }
  if (!ownLabel) {
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Appearance", "ap_hand_help",
        "Only for looks. The item leaves the hand when you draw a weapon, pick something up, save or change region, and comes back once the hands are free. It is not saved. Shields and weapons are drawn on a spade: the game sees a spade in the hand.").c_str());
  }

  const char *key = nullptr;
  const char *message = nullptr;
  switch (HeroHands::GetStatus()) {
  case HeroHands::Status::Waiting:
    key = "ap_hand_waiting";
    message = "Waiting for free hands.";
    break;
  case HeroHands::Status::Failed:
    key = "ap_hand_failed";
    message = "The game could not put this item in the hand.";
    break;
  case HeroHands::Status::Unavailable:
    key = "ap_hand_unavailable";
    message = "Not available in this version of the game.";
    break;
  default:
    break;
  }
  if (message)
    ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", key, message).c_str());
}

void DrawHeroHair(CThing *hero, const char *ownLabel) {
  if (!hero->GetTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS))
    return;
  const auto &label = GetLang().ReadString("Appearance", "ap_hair", "Change hairstyle");
  ImGui::BeginDisabled(CharacterAppearance::RequestBusy());
  SearchPick pick;
  if (SearchCombo(ownLabel ? ownLabel : label.c_str(), label, [](SearchRows &rows) {
        for (int i = 0; i < IM_ARRAYSIZE(giveStyleCards); ++i)
          if (giveStyleCards[i].hairKey)
            AddSearchRow(rows, i, GetLang().ReadString("Appearance", giveStyleCards[i].hairKey,
                                                       giveStyleCards[i].hairLabel));
      }, -1, pick, false, ImGuiComboFlags_NoPreview))
    CharacterAppearance::RequestHair(hero, giveStyleCards[pick.id].model);
  if (ownLabel) {
    ImGui::EndDisabled();
    return;
  }
  ImGui::SameLine();
  ImGui::EndDisabled();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_hair_help",
      "The haircut applies immediately and is kept when you save. Bald removes hair that the game adds as a hairstyle.").c_str());
}

// Sliders below keep their own value while dragged and hand it to the game
// once the edit is finished
static void DrawHeroAge(CTCHeroStats *stats, CTCHeroMorph *morph) {
  const auto &label = GetLang().ReadString("Data", "data_age", "Age");
  float minAge = 0.0f, maxAge = 0.0f;
  if (!HeroProgress::AgeRange(minAge, maxAge)) {
    ImGui::InputFloat(label.c_str(), &stats->m_fAge);
    return;
  }
  static float age = 0.0f;
  static bool editing = false;
  if (!editing)
    age = stats->m_fAge;
  ImGui::SliderFloat(label.c_str(), &age, minAge, maxAge, "%.0f");
  editing = ImGui::IsItemActive();
  if (ImGui::IsItemDeactivatedAfterEdit())
    HeroProgress::RequestAge(age);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Data", "data_age_help",
      "The game ages the hero: the face and hair change right away, and the age is kept when you save.").c_str());
  if (morph) {
    bool teenager = morph->m_bKid;
    if (ImGui::Checkbox(GetLang().ReadString("Data", "data_teenager", "Teenager").c_str(), &teenager))
      HeroProgress::RequestTeenager(teenager);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Data", "data_teenager_help",
        "The young hero's body, as before the Guild training ends. Uncheck to return to the adult hero.").c_str());
  }
}

static void DrawHeroMorality(CTCHeroStats *stats) {
  const auto &label = GetLang().ReadString("Data", "data_morality", "Morality");
  const int max = HeroProgress::MoralityMax();
  if (max <= 0) {
    ImGui::InputInt(label.c_str(), &stats->m_nMorality);
    return;
  }
  static int morality = 0;
  static bool editing = false;
  if (!editing)
    morality = stats->m_nMorality;
  ImGui::BeginDisabled(!stats->m_bMoralityChangeEnabled);
  ImGui::SliderInt(label.c_str(), &morality, -max, max);
  editing = ImGui::IsItemActive();
  if (ImGui::IsItemDeactivatedAfterEdit())
    HeroProgress::RequestMorality(morality);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Data", "data_morality_help",
      "Evil on the left, good on the right. The game shifts morality as after a deed: the morality bar appears and the hero's look follows. While a quest locks morality the slider is unavailable.").c_str());
}

static void DrawHeroRenown(CTCHeroStats *stats) {
  if (!HeroProgress::Available()) {
    ImGui::InputInt(GetLang().ReadString("Data", "data_renown", "Renown").c_str(),
                    &stats->m_nRenownTotal);
    if (ImGui::SliderInt(GetLang().ReadString("Data", "data_renown_level", "Renown Level").c_str(),
                         &stats->m_nRenownLevel, 1, stats->m_nRenownMaxLevel))
      stats->CheckForNewExpressions();
    ImGui::InputInt(GetLang().ReadString("Data", "data_renown_points", "Renown Points In Level").c_str(),
                    &stats->m_nRenownPointsInLevel);
    return;
  }

  ImGui::Text(GetLang().ReadString("Data", "data_renown_total", "Renown: %d").c_str(),
              stats->m_nRenownTotal);
  static int level = 0;
  static bool editing = false;
  if (!editing)
    level = stats->m_nRenownLevel;
  ImGui::SliderInt(GetLang().ReadString("Data", "data_renown_level", "Renown Level").c_str(),
                   &level, 1, stats->m_nRenownMaxLevel);
  editing = ImGui::IsItemActive();
  if (ImGui::IsItemDeactivatedAfterEdit())
    HeroProgress::RequestRenownLevel(level);

  static int points = 1000;
  ImGui::InputInt("##renownpoints", &points, 100, 1000);
  ImGui::SameLine();
  ImGui::BeginDisabled(HeroProgress::Busy());
  if (ImGui::Button(GetLang().ReadString("Data", "data_renown_give", "Give renown").c_str()))
    HeroProgress::RequestRenown(points);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Data", "data_renown_help",
      "Renown is given as for a quest: the level rises by itself when it fills, and new expressions open. Setting the level directly starts it from zero.").c_str());

  if (DeveloperMode()) {
    ImGui::InputInt(GetLang().ReadString("Data", "data_renown", "Renown").c_str(),
                    &stats->m_nRenownTotal);
    ImGui::InputInt(GetLang().ReadString("Data", "data_renown_points", "Renown Points In Level").c_str(),
                    &stats->m_nRenownPointsInLevel);
  }
}

std::string TattooName(int card) {
  const auto &tattoo = HeroTattoos::cards[card];
  auto id = object_original_to_id.find(tattoo.object);
  if (id != object_original_to_id.end()) {
    auto item = object_dir.find(id->second);
    if (item != object_dir.end() && item->second.translate != item->second.original)
      return item->second.translate;
  }
  return tattoo.name;
}

void DrawTattooPicker(const HeroTattoos::State &state, const char *ownLabel) {
  const auto &label = GetLang().ReadString("Appearance", "ap_tattoo", "Add tattoo");
  ImGui::BeginDisabled(state.busy);
  SearchPick pick;
  // the ones already on the hero are not there
  if (SearchCombo(ownLabel ? ownLabel : label.c_str(), label, [&state](SearchRows &rows) {
        for (int i = 0; i < HeroTattoos::numCards; ++i)
          if (std::find(state.worn.begin(), state.worn.end(), i) == state.worn.end())
            AddSearchRow(rows, i, TattooName(i));
      }, -1, pick, false, ImGuiComboFlags_NoPreview))
    HeroTattoos::RequestAdd(pick.id);
  ImGui::EndDisabled();
}

// removeAll is off where a row of its own does that
void DrawWornTattoos(const HeroTattoos::State &state, bool removeAll) {
  ImGui::BeginDisabled(state.busy);
  if (!state.worn.empty() || state.unknown) {
    ImGui::TextUnformatted(GetLang().ReadString("Appearance", "ap_tattoo_worn", "Tattoos on the hero:").c_str());
    const auto &remove = GetLang().ReadString("Appearance", "ap_tattoo_remove", "Remove");
    for (int card : state.worn) {
      ImGui::PushID(card);
      if (!state.unknown) {
        if (ImGui::SmallButton(remove.c_str()))
          HeroTattoos::RequestRemove(card);
        ImGui::SameLine();
      }
      ImGui::TextUnformatted(TattooName(card).c_str());
      ImGui::PopID();
    }
    if (state.unknown)
      ImGui::TextWrapped(GetLang().ReadString("Appearance", "ap_tattoo_unknown",
          "Tattoos not in this list: %d, so they can only be removed all at once.").c_str(),
          state.unknown);
    if (removeAll &&
        ImGui::Button(GetLang().ReadString("Appearance", "ap_tattoo_remove_all", "Remove all tattoos").c_str()))
      HeroTattoos::RequestRemoveAll();
  }
  ImGui::EndDisabled();
}

static void DrawHeroTattoos() {
  const auto state = HeroTattoos::GetState();
  if (!state.available)
    return;
  DrawTattooPicker(state, nullptr);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_tattoo_help",
      "Works like the game's tattoo cards: the tattoo applies immediately and is kept when you save. A new tattoo replaces the one on the same part of the body.").c_str());
  DrawWornTattoos(state, true);
}

std::vector<std::string> EntryNames(const HeroAbilities::Entry *entries, int count) {
  std::vector<std::string> names;
  for (int i = 0; i < count; ++i) {
    std::string name = entries[i].name;
    auto id = object_original_to_id.find(entries[i].object);
    if (id != object_original_to_id.end()) {
      auto item = object_dir.find(id->second);
      if (item != object_dir.end() && item->second.translate != item->second.original)
        name = item->second.translate;
    }
    names.push_back(name);
  }
  // the game gives several insults and waves one title, so number them
  std::vector<std::string> numbered = names;
  for (int i = 0; i < count; ++i) {
    int same = 0, number = 0;
    for (int j = 0; j < count; ++j) {
      if (names[j] != names[i])
        continue;
      ++same;
      if (j <= i)
        ++number;
    }
    if (same > 1)
      numbered[i] += " " + std::to_string(number);
  }
  return numbered;
}

void DrawAbilityChecks(const HeroAbilities::State &state) {
  const auto names = EntryNames(HeroAbilities::abilities, HeroAbilities::numAbilities);
  for (int i = 0; i < HeroAbilities::numAbilities; ++i) {
    bool learned = state.ability[i];
    ImGui::PushID(i);
    if (ImGui::Checkbox(names[i].c_str(), &learned))
      HeroAbilities::RequestAbility(i, learned);
    // levels are counted from zero by the game
    const int level = state.level[i], top = state.maxLevel[i];
    if (state.ability[i] && top > 0) {
      ImGui::SameLine(ImGui::GetFontSize() * 18.0f);
      ImGui::BeginDisabled(level <= 0);
      if (ImGui::SmallButton("-"))
        HeroAbilities::RequestLevel(i, level - 1);
      ImGui::EndDisabled();
      ImGui::SameLine();
      ImGui::Text("%d / %d", level + 1, top + 1);
      ImGui::SameLine();
      ImGui::BeginDisabled(level >= top);
      if (ImGui::SmallButton("+"))
        HeroAbilities::RequestLevel(i, level + 1);
      ImGui::EndDisabled();
    }
    ImGui::PopID();
  }
}

void DrawExpressionChecks(const HeroAbilities::State &state) {
  const auto names = EntryNames(HeroAbilities::expressions, HeroAbilities::numExpressions);
  for (int i = 0; i < HeroAbilities::numExpressions; ++i) {
    bool learned = state.expression[i];
    ImGui::PushID(i);
    ImGui::BeginDisabled(learned);
    if (ImGui::Checkbox(names[i].c_str(), &learned) && learned)
      HeroAbilities::RequestExpression(i);
    ImGui::EndDisabled();
    ImGui::PopID();
  }
}

static void DrawHeroAbilityLists() {
  const auto state = HeroAbilities::GetState();
  if (!state.available)
    return;
  ImGui::BeginDisabled(state.busy);
  if (ImGui::TreeNode(GetLang().ReadString("Exp", "exp_abilities", "Abilities").c_str())) {
    ImGui::TextWrapped("%s", GetLang().ReadString("Exp", "exp_abilities_help",
        "Checked abilities are learned. Unchecking removes the ability the way quests in the game take it away. - and + change the level without spending experience.").c_str());
    DrawAbilityChecks(state);
    ImGui::TreePop();
  }
  if (ImGui::TreeNode(GetLang().ReadString("Exp", "exp_expressions", "Expressions").c_str())) {
    ImGui::TextWrapped("%s", GetLang().ReadString("Exp", "exp_expressions_help",
        "Checked expressions are learned. The game can't forget an expression, so they can only be added.").c_str());
    DrawExpressionChecks(state);
    ImGui::TreePop();
  }
  ImGui::EndDisabled();
}

// emitter handle -> szParticleList index, looked up once the game has its effects
static const std::unordered_map<int, int> &ParticleHandles() {
  static std::unordered_map<int, int> handles;
  static bool filled = false;
  if (!filled) {
    CParticleEmitterDatabase *database = CParticleEmitterDatabase::Get();
    if (!database)
      return handles;
    filled = true;
    for (int i = 0; i < NUM_PARTICLES; ++i) {
      CCharString name(const_cast<char *>(szParticleList[i]));
      const int handle = database->GetEmitterTemplateHandleFromName(&name);
      if (handle > 0)
        handles.emplace(handle, i);
    }
  }
  return handles;
}

std::string EffectName(int handle) {
  const auto &handles = ParticleHandles();
  const auto found = handles.find(handle);
  if (found != handles.end())
    return szParticleList[found->second];
  return "#" + std::to_string(handle);
}

// an effect missing from the list keeps its number
static int EffectHandle(const std::string &name) {
  if (name.empty())
    return 0;
  if (name[0] == '#')
    return atoi(name.c_str() + 1);
  CParticleEmitterDatabase *database = CParticleEmitterDatabase::Get();
  CCharString text(const_cast<char *>(name.c_str()));
  return database ? database->GetEmitterTemplateHandleFromName(&text) : 0;
}

void SaveEffectSwaps() {
  CIniReader user((char *)MOD_USER_INI);
  int count = 0;
  for (int i = 0; i < SpellEffects::SwapSlots(); ++i) {
    int from = 0, to = 0;
    if (!SpellEffects::GetSwap(i, from, to))
      continue;
    const auto number = std::to_string(count++);
    const std::string source = EffectName(from), target = EffectName(to);
    user.WriteString((char *)"SpellEffects", (char *)("sFrom" + number).c_str(), (char *)source.c_str());
    user.WriteString((char *)"SpellEffects", (char *)("sTo" + number).c_str(), (char *)target.c_str());
  }
  user.WriteInteger((char *)"SpellEffects", (char *)"iCount", count);
}

void RestoreEffectSwaps() {
  static bool done = false;
  if (done || !CParticleEmitterDatabase::Get())
    return;
  done = true;
  CIniReader user((char *)MOD_USER_INI);
  const int count = user.ReadInteger((char *)"SpellEffects", (char *)"iCount", 0);
  if (count <= 0 || count > SpellEffects::SwapSlots() || !SpellEffects::Install())
    return;
  for (int i = 0; i < count; ++i) {
    const auto number = std::to_string(i);
    const int from = EffectHandle(user.ReadString("SpellEffects", ("sFrom" + number).c_str(), ""));
    const int to = EffectHandle(user.ReadString("SpellEffects", ("sTo" + number).c_str(), ""));
    if (from > 0 && to > 0)
      SpellEffects::Swap(from, to);
  }
}

// -1 until one is picked, 0 for the first line
int CreatureCombo(const char *label, int current, SearchList &list, const std::string &first,
                  const char *favorites, bool crashing) {
  std::string preview = first;
  if (current > 0) {
    const Translation *creature = getById(crt_dir, current);
    preview = creature ? creature->translate : std::to_string(current);
  }
  const SearchRows &rows = list.Get([&first, crashing](SearchRows &rows) {
    AddSearchRow(rows, 0, first);
    AddSearchRows(rows, crt_dir, crashing);
  });
  SearchPick pick;
  if (!SearchCombo(label, preview, rows, (std::max)(current, 0), pick, true, 0, favorites))
    return -1;
  // a typed one has to be a creature too
  const int def = pick.typed ? TypedDef(pick.value) : pick.id;
  return !def || (HasDefIndex(def) && getById(crt_dir, def)) ? def : -1;
}

static void DrawGhostCreatures() {
  static SearchList list;
  const int picked = CreatureCombo(GetLang().ReadString("Abilities", "summon", "Who to summon").c_str(),
      GhostCreatures::Chosen(), list, GetLang().ReadString("Abilities", "summon_swords", "Swords"));
  if (picked >= 0) {
    GhostCreatures::Choose(picked);
    GhostCreatures::Save();
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Abilities", "summon_help",
      "Comes instead of the swords, as many and for as long, and fights for the hero. Those who cannot fight only follow. Only when the hero casts the spell. Experimental: save before trying.").c_str());
}

static void DrawSummonCreature() {
  // -1 lets the game choose the first creature of the spell
  int &creature = *(int *)(0x138306C);
  static SearchList list;
  const int picked = CreatureCombo(GetLang().ReadString("Abilities", "summon", "Who to summon").c_str(),
      creature, list, GetLang().ReadString("Abilities", "summon_game", "The game's choice"));
  if (picked >= 0)
    creature = picked ? picked : -1;
  bool keep = keepSummonCreature;
  {
    PatchGuard guard(CodePatches::KeepSummon);
    if (ImGui::Checkbox(GetLang().ReadString("Spell", "spell_keep_summon", "Keep Summon Creature").c_str(), &keep)) {
      SetKeepSummonCreature(keep);
      RememberToggle(RT_KEEP_SUMMON_CREATURE, keepSummonCreature);
    }
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Spell", "spell_keep_summon_help",
      "Killing creatures no longer changes who the Summon spell calls: it stays as picked above. Turn off to let the game choose again.").c_str());
}

static void DrawRushTarget() {
  bool straight = rushNoTarget;
  {
    PatchGuard guard(CodePatches::RushNoTarget);
    if (ImGui::Checkbox(GetLang().ReadString("Abilities", "rush_no_target", "Do not aim at enemies").c_str(), &straight)) {
      SetRushNoTarget(straight);
      RememberToggle(RT_RUSH_NO_TARGET, rushNoTarget);
    }
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Abilities", "rush_no_target_help",
      "Always rushes straight ahead, even with an enemy nearby or locked on. Only for the hero.").c_str());
}

void DrawAbilityTable(int ability) {
  using namespace AbilityValues;
  if (ImGui::BeginTable("##abilitytuning", 1 + numLevels)) {
    ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthFixed);
    for (int level = 0; level < numLevels; ++level)
      ImGui::TableSetupColumn(std::to_string(level).c_str(), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableNextRow();
    for (int level = 0; level < numLevels; ++level) {
      ImGui::TableSetColumnIndex(1 + level);
      ImGui::Text("%s %d", GetLang().ReadString("Abilities", "level", "Level").c_str(), level + 1);
    }
    for (int param = 0; param < AbilityTuning::ParamCount(); ++param) {
      if (AbilityTuning::Ability(param) != ability || !AbilityTuning::Usable(param))
        continue;
      ImGui::TableNextRow();
      ImGui::TableSetColumnIndex(0);
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(GetLang().ReadString("Abilities", AbilityTuning::Key(param),
                                                  AbilityTuning::Name(param)).c_str());
      const char *format = AbilityTuning::Whole(param) ? "%.0f" : "%.2f";
      for (int level = 0; level < AbilityTuning::Levels(param); ++level) {
        ImGui::TableSetColumnIndex(1 + level);
        ImGui::PushID(param * numLevels + level);
        ImGui::SetNextItemWidth(-FLT_MIN);
        float value = AbilityTuning::Value(param, level);
        if (ImGui::SliderFloat("##value", &value, AbilityTuning::SliderMin(param),
                               AbilityTuning::SliderMax(param), format))
          AbilityTuning::Choose(param, level, value);
        if (ImGui::IsItemDeactivatedAfterEdit())
          AbilityTuning::Save(param, level);
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("%s: %g", GetLang().ReadString("Abilities", "original", "In the game").c_str(),
                            AbilityTuning::Original(param, level));
        ImGui::PopID();
      }
    }
    ImGui::EndTable();
  }
}

static void DrawAbilityTuning() {
  using namespace AbilityValues;
  ImGui::SeparatorText(GetLang().ReadString("Abilities", "title", "Ability strength").c_str());
  if (AbilityTuning::Failed()) {
    ImGui::TextDisabled("%s", GetLang().ReadString("Spell", "spell_fx_unavailable",
        "Not available in this version of the game.").c_str());
    DrawSummonCreature();
    return;
  }
  if (!AbilityTuning::Ready())
    return;
  ImGui::TextWrapped("%s", GetLang().ReadString("Abilities", "help",
      "Counts from the next use of the ability, for enemies who use it too. Remembered after a restart. Ctrl+click a slider to type any number: very large ones can hang or crash the game.").c_str());

  static int ability = 0;
  const auto names = EntryNames(HeroAbilities::abilities, HeroAbilities::numAbilities);
  // the changed ones are marked
  const auto title = [&names](int i) { return AbilityTuning::AnyChosen(i) ? names[i] + " *" : names[i]; };
  if (ImGui::BeginCombo(GetLang().ReadString("Abilities", "ability", "Ability").c_str(), title(ability).c_str(),
                        ImGuiComboFlags_HeightLarge)) {
    for (int i = 0; i < HeroAbilities::numAbilities; ++i) {
      const auto label = title(i) + "##ability" + std::to_string(i);
      if (ImGui::Selectable(label.c_str(), ability == i))
        ability = i;
    }
    ImGui::EndCombo();
  }

  DrawAbilityTable(ability);
  if (ability == HeroAbilities::summonSpell)
    DrawSummonCreature();
  if (ability == HeroAbilities::assassinRush)
    DrawRushTarget();
  if (ability == HeroAbilities::ghostSword && AbilityTuning::CanSummon())
    DrawGhostCreatures();
  ImGui::BeginDisabled(!AbilityTuning::AnyChosen(ability));
  if (ImGui::Button(GetLang().ReadString("Abilities", "reset", "Restore this ability").c_str()))
    AbilityTuning::Reset(ability);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(!AbilityTuning::AnyChosen(-1));
  if (ImGui::Button(GetLang().ReadString("Abilities", "reset_all", "Restore all abilities").c_str()))
    AbilityTuning::Reset(-1);
  ImGui::EndDisabled();
}

void DrawWeaponDamageRows(bool resetButtons) {
  static DefNameCache names;
  bool any = false;
  for (const bool ranged : {false, true}) {
    CThing *weapon = HeroWeapons::Active(Game::Hero(), ranged);
    if (!weapon)
      continue;
    any = true;
    ImGui::PushID(ranged ? "ranged" : "melee");
    float multiplier = WeaponDamage::Get(weapon);
    ImGui::PushItemWidth(120);
    if (LimitedFloat("##damage", &multiplier, 0.0f, WeaponDamage::maxMultiplier))
      WeaponDamage::Set(weapon, multiplier);
    if (ImGui::IsItemDeactivatedAfterEdit())
      WeaponDamage::Save(weapon);
    ImGui::PopItemWidth();
    if (resetButtons) {
      ImGui::SameLine();
      ImGui::BeginDisabled(multiplier == 1.0f);
      if (ImGui::Button(GetLang().ReadString("Weapon", "weapon_damage_reset", "Reset").c_str())) {
        WeaponDamage::Set(weapon, 1.0f);
        WeaponDamage::Save(weapon);
      }
      ImGui::EndDisabled();
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(names.Get(weapon, weapons_dir).display.c_str());
    ImGui::PopID();
  }
  if (!any)
    ImGui::TextUnformatted(GetLang().ReadString("Weapon", "weapon_so_selected_weapon", "No selected weapon").c_str());
}

static void DrawWeaponDamage() {
  ImGui::Separator();
  ImGui::Text("%s", GetLang().ReadString("Weapon", "weapon_damage", "Damage of your weapon").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("Weapon", "weapon_damage_help",
                                 "Multiplies the damage of your hits and arrows with this weapon, 1 is the game's own. The same "
                                 "weapon of other characters does not change. The game tells your weapons apart by their kind "
                                 "only: if you carry two of one kind, both change. Kept between launches. The number in the weapons "
                                 "screen stays the same; explosions are not affected.")
                     .c_str());
  ImGui::Separator();
  if (!WeaponDamage::Install()) {
    ImGui::TextWrapped("%s", GetLang().ReadString("Weapon", "weapon_special_unavailable",
                                                  "Not available in this version of the game.").c_str());
    return;
  }

  DrawWeaponDamageRows(true);
}

static void DrawSwordBlast() {
  ImGui::SeparatorText(GetLang().ReadString("Blast", "title", "Sword of Aeons blast (experimental)").c_str());
  if (!SwordBlast::Install()) {
    ImGui::TextDisabled("%s", GetLang().ReadString("Spell", "spell_fx_unavailable",
        "Not available in this version of the game.").c_str());
    return;
  }
  const auto &off = GetLang().ReadString("Blast", "off", "Off");
  const auto name = [](int i) {
    return GetLang().ReadString("Blast", SwordBlast::blasts[i].key, SwordBlast::blasts[i].name);
  };
  const int current = SwordBlast::Chosen();
  const auto &label = GetLang().ReadString("Blast", "kind", "Blast on hit");
  if (ImGui::BeginCombo(label.c_str(), current < 0 ? off.c_str() : name(current).c_str())) {
    if (ImGui::Selectable(off.c_str(), current < 0))
      SwordBlast::Choose(-1);
    for (int i = 0; i < SwordBlast::numBlasts; ++i) {
      if (ImGui::Selectable(name(i).c_str(), current == i))
        SwordBlast::Choose(i);
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Blast", "help",
      "While the hero holds the Sword of Aeons, every creature hit by it explodes. The blast hurts everyone around, the hero too. Save before trying. Off again after the game is restarted.").c_str());
}

// full is set while there is no room for another swap
void DrawSwapList(bool &full) {
  for (int i = 0; i < SpellEffects::SwapSlots(); ++i) {
    int from = 0, to = 0;
    if (!SpellEffects::GetSwap(i, from, to))
      continue;
    ImGui::BulletText("%s -> %s", EffectName(from).c_str(), EffectName(to).c_str());
    ImGui::SameLine();
    const auto restore = GetLang().ReadString("Spell", "spell_fx_restore", "Restore") + "##fxswap" + std::to_string(i);
    if (ImGui::SmallButton(restore.c_str())) {
      SpellEffects::Swap(from, from);
      SaveEffectSwaps();
      full = false;
    }
  }
  if (SpellEffects::SwapCount() &&
      ImGui::Button(GetLang().ReadString("Spell", "spell_fx_restore_all", "Restore all").c_str())) {
    SpellEffects::ClearSwaps();
    SaveEffectSwaps();
    full = false;
  }
}

static void DrawSpellEffects() {
  ImGui::SeparatorText(GetLang().ReadString("Spell", "spell_fx_text", "Ability effects (experimental)").c_str());
  if (!SpellEffects::Install()) {
    ImGui::TextDisabled("%s", GetLang().ReadString("Spell", "spell_fx_unavailable",
        "Not available in this version of the game.").c_str());
    return;
  }
  ImGui::TextWrapped("%s", GetLang().ReadString("Spell", "spell_fx_help",
      "Use an ability: its effects show up in the first list. Pick one and the effect to show instead. Only the look changes, damage stays the same. Swaps are remembered after a restart.").c_str());

  static int source = 0;
  const auto &none = GetLang().ReadString("Spell", "spell_fx_none", "Use an ability first");
  const auto &sourceLabel = GetLang().ReadString("Spell", "spell_fx_source", "Ability effect");
  if (ImGui::BeginCombo(sourceLabel.c_str(), source ? EffectName(source).c_str() : none.c_str())) {
    for (int i = 0; i < SpellEffects::RecentCount(); ++i) {
      const int effect = SpellEffects::Recent(i);
      if (!effect)
        continue;
      const auto name = EffectName(effect) + "##fxsrc" + std::to_string(i);
      if (ImGui::Selectable(name.c_str(), effect == source))
        source = effect;
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  if (ImGui::SmallButton(GetLang().ReadString("Spell", "spell_fx_clear_list", "Clear list").c_str()))
    SpellEffects::ClearRecent();

  static bool full = false;
  ImGui::BeginDisabled(!source);
  const auto &targetLabel = GetLang().ReadString("Spell", "spell_fx_target", "Show instead");
  static SearchList particles;
  SearchPick pick;
  if (SearchCombo(targetLabel.c_str(), "", particles.Get([](SearchRows &rows) {
        for (int i = 0; i < NUM_PARTICLES; ++i)
          AddSearchRow(rows, i, szParticleList[i], szParticleList[i]);
      }), -1, pick, true)) {
    if (CParticleEmitterDatabase *database = CParticleEmitterDatabase::Get()) {
      CCharString name((char *)pick.value.c_str());
      const int handle = database->GetEmitterTemplateHandleFromName(&name);
      full = handle > 0 && !SpellEffects::Swap(source, handle);
      SaveEffectSwaps();
    }
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Spell", "spell_fx_target_help",
      "Effects already on screen keep their look; the swap shows from the next cast. Some effects do not end by themselves and stay in place until you change region.").c_str());
  if (full)
    ImGui::TextWrapped("%s", GetLang().ReadString("Spell", "spell_fx_full",
        "Too many swaps: restore one first.").c_str());

  DrawSwapList(full);
}

int movementType = DEFAULT_MOVEMENT;

void SetMovementType(int type) {
  const struct {
    CodePatches::Id patch;
    int type;
  } patches[] = {{CodePatches::WalkMovement, WALK_MOVEMENT},
                 {CodePatches::JogMovement, JOG_MOVEMENT},
                 {CodePatches::RunMovement, RUN_MOVEMENT}};
  // the game's own code comes back first, it is what each patch looks for
  for (const auto &patch : patches)
    CodePatches::Set(patch.patch, false);
  for (const auto &patch : patches)
    if (patch.type == type)
      CodePatches::Set(patch.patch, true);
}

const int giveCategoryGroups[29] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,24,25,26,29,30,31,32};

const std::string *GiveCategoryNames() {
  static std::string categories[IM_ARRAYSIZE(giveCategoryGroups)];
  static int categoriesGeneration = -1;
  if (categoriesGeneration != dictionaryGeneration) {
    categoriesGeneration = dictionaryGeneration;
    const std::string names[] = {
        GetLang().ReadString("GiveAll", "category_food", "Food and potions"),
        GetLang().ReadString("GiveAll", "category_melee", "Melee weapons"),
        GetLang().ReadString("GiveAll", "category_ranged", "Ranged weapons"),
        GetLang().ReadString("GiveAll", "category_feet", "Footwear"),
        GetLang().ReadString("GiveAll", "category_hands", "Gloves"),
        GetLang().ReadString("GiveAll", "category_head", "Headwear"),
        GetLang().ReadString("GiveAll", "category_legs", "Legwear"),
        GetLang().ReadString("GiveAll", "category_body", "Torso clothing"),
        GetLang().ReadString("GiveAll", "category_tools", "Tools and gifts"),
        GetLang().ReadString("GiveAll", "category_designs", "Books and designs"),
        GetLang().ReadString("GiveAll", "category_rare_melee", "Rare melee weapons"),
        GetLang().ReadString("GiveAll", "category_rare_ranged", "Rare ranged weapons"),
        GetLang().ReadString("GiveAll", "category_rare_clothes", "Rare clothing"),
        GetLang().ReadString("GiveAll", "category_rare_designs", "Rare designs"),
        GetLang().ReadString("GiveAll", "category_extra_food", "Other food and potions"),
        GetLang().ReadString("GiveAll", "category_extra_ranged", "Repeating crossbows"),
        GetLang().ReadString("GiveAll", "category_hobbe_melee", "Hobbe melee weapons"),
        GetLang().ReadString("GiveAll", "category_hobbe_ranged", "Hobbe ranged weapons"),
        GetLang().ReadString("GiveAll", "category_other_tools", "Other items"),
        GetLang().ReadString("GiveAll", "category_other_books", "Other books"),
        GetLang().ReadString("GiveAll", "category_other_melee", "Other melee weapons"),
        GetLang().ReadString("GiveAll", "category_other_ranged", "Other ranged weapons"),

        GetLang().ReadString("GiveAll", "category_augments", "Augmentations"),
        GetLang().ReadString("GiveAll", "category_all", "All categories"),
        GetLang().ReadString("GiveAll", "category_extra_general", "Other food"),

        GetLang().ReadString("GiveAll", "category_no_inventory", "Hair and beard styles"),
        GetLang().ReadString("GiveAll", "category_abilities", "Abilities"),
        GetLang().ReadString("GiveAll", "category_expressions", "Expressions"),
        GetLang().ReadString("GiveAll", "category_suits", "Clothing sets")};
    static_assert(IM_ARRAYSIZE(names) == IM_ARRAYSIZE(giveCategoryGroups), "Give item groups must match labels");
    std::copy(names, names + IM_ARRAYSIZE(names), categories);
  }
  return categories;
}

std::string GiveSuitName(int suit) {
  return GetLang().ReadString("GiveAll", giveSuits[suit].key, giveSuits[suit].label);
}

// the items of a group never change
const std::vector<int> &GiveGroupRows(int group) {
  static std::map<int, std::vector<int>> groups;
  auto found = groups.find(group);
  if (found != groups.end())
    return found->second;
  std::vector<int> &rows = groups[group];
  for (int i = 0; i < IM_ARRAYSIZE(giveItems); ++i) {
    if (MatchesGiveGroup(i, group))
      rows.push_back(i);
  }
  return rows;
}

bool givePreview = false;
// the entry given alone last, its result stands in the list
static int givenAlone = -1;
int givePreviewItem = -1;

bool GivingNow() {
  const int state = givePotionState.load();
  return state == 1 || state == 2;
}

void StartGiving(CThing *hero, int group, int count) {
  if (!hero || GivingNow())
    return;
  for (auto &result : giveItemResults) result.store(0);
  givenAlone = -1;
  giveItemCancel.store(false);
  givePotionCount.store(count);
  givePotionHero.store(hero);
  givePotionGroups.store(group);
  givePotionState.store(1);
}

const char *GiveItemShownName(int index) {
  auto id = object_original_to_id.find(giveItems[index].name);
  auto item = id == object_original_to_id.end() ? object_dir.end() : object_dir.find(id->second);
  return item == object_dir.end() ? giveItems[index].name : item->second.translate.c_str();
}

// the count and the button at the right of a row
static void GiveOneControls(int index, int defId, float width) {
  static std::map<int, int> counts;
  int &count = counts.emplace(index, 1).first->second;
  ImGui::PushID(index);
  ImGui::SameLine();
  const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
  ImGui::SetCursorPosX(right - width);
  if (GiveCountable(index, defId)) {
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
    if (ImGui::InputInt("##count", &count))
      count = (std::max)(1, (std::min)(count, 999));
    ImGui::SameLine();
  }
  if (ClothingLock::Clothing(index)) {
    bool locked = ClothingLock::Locked(index);
    if (ImGui::Checkbox(NewMenuText("NewMenu", "unremovable").c_str(), &locked))
      ClothingLock::SetLocked(index, locked);
    ImGui::SameLine();
  }
  const std::string &give = NewMenuText("NewMenu", "give");
  ImGui::SetCursorPosX(right - ImGui::CalcTextSize(give.c_str()).x - ImGui::GetStyle().FramePadding.x * 2);
  ImGui::BeginDisabled(GivingNow());
  if (ImGui::Button(give.c_str())) {
    givenAlone = index;
    giveItemResults[index].store(0);
    const int amount = GiveCountable(index, defId) ? count : 1;
    WorldActions::Queue([index, amount](CWorld *) { GiveListedItem(Game::Hero(), index, amount); });
  }
  ImGui::EndDisabled();
  ImGui::PopID();
}

void DrawGiveItems(const std::vector<int> &rows, bool showResult, float height, bool canGive, bool favorites) {
  ImGui::BeginChild("##give_items", ImVec2(0, height), true);
  // definition index of each item, -2 until looked up
  static std::vector<int> itemDefs(IM_ARRAYSIZE(giveItems), -2);
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  const float iconSize = ImGui::GetFrameHeight();
  ImGuiListClipper clipper;
  clipper.Begin((int)rows.size());
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const int i = rows[row];
      const int result = showResult || i == givenAlone ? giveItemResults[i].load() : 0;
      if (itemDefs[i] == -2 && defs) {
        CCharString defName((char *)giveItems[i].name);
        itemDefs[i] = defs->GetDefGlobalIndexFromName(&defName);
      }
      if (favorites) {
        FavoriteStar("items", giveItems[i].name, iconSize);
        ImGui::SameLine();
      }
      ItemIcons::Icon icon;
      if (ItemIcons::Get(itemDefs[i], icon))
        ImGui::Image(icon.texture, {iconSize, iconSize}, {icon.u0, icon.v0},
                     {icon.u1, icon.v1});
      else
        ImGui::Dummy({iconSize, iconSize});
      ImGui::SameLine();
      ImGui::AlignTextToFramePadding();
      std::string line = GiveItemShownName(i);
      if (result) {
        const std::string status = result == 1
            ? GetLang().ReadString("GiveAll", "added", "Added")
            : result == 4 ? GetLang().ReadString("GiveAll", "existing", "Already present or limit reached")
            : result == 5 ? GetLang().ReadString("GiveAll", "special", "Not tested: special definition")
            : result == 6 ? GetLang().ReadString("GiveAll", "known_crash", "Not tested: known crash risk")
            : result == 7 ? GetLang().ReadString("GiveAll", "full", "No free slot or item limit reached")
            : result == 8 ? GetLang().ReadString("GiveAll", "learn_requested", "Learning requested")
            : result == 9 ? GetLang().ReadString("GiveAll", "style_available", "Style card available")
                          : GetLang().ReadString("GiveAll", "failed", "Not added");
        line += ": " + status;
      }
      // room for the count and the button
      const float controls = canGive ? ImGui::GetFontSize() * 6.0f + ImGui::GetStyle().ItemSpacing.x +
                                           ImGui::CalcTextSize(NewMenuText("NewMenu", "give").c_str()).x +
                                           ImGui::GetStyle().FramePadding.x * 2
                                     : 0.0f;
      // clothing has no count and a checkbox in its place
      const float lockWidth = canGive && ClothingLock::Clothing(i)
          ? (std::max)(0.0f, ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x +
                                 ImGui::CalcTextSize(NewMenuText("NewMenu", "unremovable").c_str()).x -
                                 ImGui::GetFontSize() * 6.0f)
          : 0.0f;
      const float rowControls = controls + lockWidth;
      if (givePreview) {
        ImGui::PushID(i);
        const float width = canGive ? (std::max)(1.0f, ImGui::GetContentRegionAvail().x - rowControls -
                                                           ImGui::GetStyle().ItemSpacing.x)
                                    : 0.0f;
        if (ImGui::Selectable(line.c_str(), givePreviewItem == i, ImGuiSelectableFlags_None, ImVec2(width, 0)))
          givePreviewItem = givePreviewItem == i ? -1 : i;
        ImGui::PopID();
      } else if (canGive) {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float width = (std::max)(1.0f, ImGui::GetContentRegionAvail().x - rowControls -
                                                 ImGui::GetStyle().ItemSpacing.x);
        ImGui::PushClipRect(at, ImVec2(at.x + width, at.y + ImGui::GetFrameHeight()), true);
        ImGui::TextUnformatted(line.c_str());
        ImGui::PopClipRect();
      } else ImGui::BulletText("%s", line.c_str());
      if (canGive)
        GiveOneControls(i, itemDefs[i], rowControls);
    }
  }
  ImGui::EndChild();
}

void DrawGiveSummary(int group, bool showResult) {
  const std::vector<int> &rows = GiveGroupRows(group);
  const int state = givePotionState.load();
  const int total = (int)rows.size();
  int added = 0, failed = 0, existing = 0, skipped = 0, learned = 0, styles = 0;
  for (size_t row = 0; showResult && row < rows.size(); ++row) {
    const int result = giveItemResults[rows[row]].load();
    if (result == 1) ++added;
    if (result == 2 || result == 7) ++failed;
    if (result == 4) ++existing;
    if (result == 5 || result == 6) ++skipped;
    if (result == 8) ++learned;
    if (result == 9) ++styles;
  }
  ImGui::Text("%s: %d / %d; %s: %d", GetLang().ReadString("GiveAll", "added", "Added").c_str(),
              added, total, GetLang().ReadString("GiveAll", "failed", "Not added").c_str(), failed);
  if (styles) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "style_available", "Style card available").c_str(), styles);
  if (learned) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "learn_requested", "Learning requested").c_str(), learned);
  if (existing) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "existing", "Already present or limit reached").c_str(), existing);
  if (skipped) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "skipped", "Not tested").c_str(), skipped);
  if (group >= giveSuitGroupBase && group < giveKindGroupBase && showResult && state == 3)
    ImGui::TextUnformatted(added + existing == total
        ? GetLang().ReadString("GiveAll", "suit_complete", "The whole set is in the inventory.").c_str()
        : GetLang().ReadString("GiveAll", "suit_incomplete", "Some parts of the set were not added.").c_str());
  if (state == 1 || state == 2) {
    ImGui::TextUnformatted(GetLang().ReadString("GiveAll", "in_progress", "Giving items...").c_str());
    if (ImGui::Button(GetLang().ReadString("GiveAll", "stop", "Stop").c_str())) giveItemCancel.store(true);
  }
}

void WearSuit(int suit) {
  const GiveSuitSpec &spec = giveSuits[suit];
  WorldActions::Queue([&spec](CWorld *) {
    CThing *hero = Game::Hero();
    if (hero)
      HeroOutfit::Wear(hero, spec.parts, IM_ARRAYSIZE(spec.parts));
  });
}

CThing *AugmentedWeapon(CThing *hero) {
  CTCCarrying *carrying = hero ? (CTCCarrying *)hero->GetTC(TCI_CARRYING) : nullptr;
  CThing *weapon = carrying ? carrying->GetThingInPrimarySlot() : nullptr;
  return weapon && weapon->HasTC(TCI_WEAPON) && weapon->GetTC(TCI_OBJECT_AUGMENTATIONS) ? weapon : nullptr;
}

// object_dir only changes when the dictionaries reload
const std::vector<std::pair<std::string, std::string>> &AugmentationList() {
  static std::vector<std::pair<std::string, std::string>> augList;
  static int augGeneration = -1;
  if (augGeneration != dictionaryGeneration) {
    augGeneration = dictionaryGeneration;
    augList.clear();
    for (const auto &pair : object_dir) {
      const std::string &key = pair.first;
      const Translation &trans = pair.second;

      if (key.find("AUGMENTATION") != std::string::npos ||
          trans.original.find("AUGMENTATION") != std::string::npos) {
        augList.push_back({key, trans.original});
      }
    }
  }
  return augList;
}

std::string SlotAugmentation(CTCObjectAugmentations *weapon, int slot) {
  CWideString name;
  weapon->GetAugmentationNameInSlot(&name, slot);

  // the game may leave the string without data
  wchar_t *wstr = name.unk ? name.GetWideStringData() : nullptr;
  return wstr ? GetUTF8String(wstr) : "";
}

void AttachAugmentation(CThing *weapon, const char *name, int slot) {
  const int augIndex = DefIndex(name);
  if (augIndex > 0)
    QueueOnTC<CTCObjectAugmentations>(weapon, TCI_OBJECT_AUGMENTATIONS,
                                      [augIndex, slot](CTCObjectAugmentations *augs) {
                                        if (slot < augs->GetNumberOfSlots())
                                          augs->AttachAugmentationToSlot(augIndex, slot);
                                      });
}

void RemoveAugmentation(CThing *weapon, int slot) {
  QueueOnTC<CTCObjectAugmentations>(weapon, TCI_OBJECT_AUGMENTATIONS, [slot](CTCObjectAugmentations *augs) {
    if (slot < augs->GetNumberOfSlots())
      augs->RemoveAugmentationFromSlot(slot);
  });
}

void FableMenu::DrawHeroTab() {
  CPlayer *plr = Game::MainPlayer();
  CThing *t = plr ? plr->GetCharacterThing() : nullptr;
  if (t) {
    CTCHeroStats *stats = (CTCHeroStats *)t->GetTC(TCI_HERO_STATS);
    CTCHeroMorph *morph = (CTCHeroMorph *)t->GetTC(TCI_APPEARANCE_MORPH);
    CTCHeroExperience *exp = (CTCHeroExperience *)t->GetTC(TCI_HERO_EXPERIENCE);
    CTCLook *look = (CTCLook *)t->GetTC(TCI_LOOK);
    CTCHero *hero = (CTCHero *)t->GetTC(TCI_HERO);
    CTCHaste *haste = (CTCHaste *)t->GetTC(TCI_HASTE);
    CTCPhysicsStandard *physics = (CTCPhysicsStandard *)t->GetTC(TCI_PHYSICS);
    CTCCarrying *carrying = (CTCCarrying *)t->GetTC(TCI_CARRYING);
    if (ImGui::CollapsingHeader(GetLang().ReadString("GiveAll", "title", "Give items").c_str())) {
      ImGui::TextWrapped("%s", GetLang().ReadString("GiveAll", "description",
          "Select a category or give everything. Inventory capacity is limited by the game.").c_str());
      const std::string *categories = GiveCategoryNames();
      static int selectedGroup = 0;
      static int selectedSuit = 0;
      int state = givePotionState.load();
      if (state == 1 || state == 2) ImGui::BeginDisabled();
      if (ImGui::BeginCombo("##give_category", categories[selectedGroup].c_str())) {
        for (int i = 0; i < IM_ARRAYSIZE(giveCategoryGroups); ++i) {
          if (ImGui::Selectable(categories[i].c_str(), i == selectedGroup)) selectedGroup = i;
        }
        ImGui::EndCombo();
      }
      const bool suitMode = giveCategoryGroups[selectedGroup] == 32;
      if (suitMode) {
        const std::string suitName = GiveSuitName(selectedSuit);
        SearchPick pick;
        if (SearchCombo("##give_suit", suitName, [](SearchRows &rows) {
              for (int i = 0; i < IM_ARRAYSIZE(giveSuits); ++i)
                AddSearchRow(rows, i, GiveSuitName(i));
            }, selectedSuit, pick))
          selectedSuit = pick.id;
      }
      if (state == 1 || state == 2) ImGui::EndDisabled();
      const int group = suitMode ? giveSuitGroupBase + selectedSuit : giveCategoryGroups[selectedGroup];
      const bool showResult = state != 0 && givePotionGroups.load() == group;
      const bool previewTicked =
          ImGui::Checkbox(GetLang().ReadString("Preview", "show", "Show the model").c_str(), &givePreview) && givePreview;
      ImGui::SameLine();
      ShowHelpMarker(GetLang().ReadString("Preview", "show_item_help",
          "Click an item in the list to see it in front of the camera. It is only a model: it is removed and not saved.").c_str());
      // giving ends the preview
      if (!givePreview || state == 1 || state == 2)
        givePreviewItem = -1;
      if (givePreviewItem >= 0 && MatchesGiveGroup(givePreviewItem, group))
        HeroPreview::Show(giveItems[givePreviewItem].name, false);
      const std::vector<int> &rows = GiveGroupRows(group);
      if (previewTicked && !rows.empty())
        givePreviewItem = rows.front();
      DrawGiveItems(rows, showResult, 220, false);
      DrawGiveSummary(group, showResult);
      if (state != 1 && state != 2) {
        if (ImGui::Button(suitMode ? GetLang().ReadString("GiveAll", "suit_button", "Give selected set").c_str()
                                   : GetLang().ReadString("GiveAll", "button", "Give selected category").c_str()))
          StartGiving(t, group);
        if (suitMode && HeroOutfit::Available()) {
          ImGui::SameLine();
          if (ImGui::Button(GetLang().ReadString("GiveAll", "suit_wear", "Wear the set").c_str()))
            WearSuit(selectedSuit);
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("GiveAll", "suit_wear_help",
              "Puts on the pieces of the set that are in the inventory, instead of the clothes worn now.").c_str());
        }
      }
      if (state == 4)
        ImGui::TextUnformatted(GetLang().ReadString("GiveAll", "unavailable",
            "Stopped: hero, inventory or world unavailable, or cancelled.").c_str());
    }
    if (stats) {
      if (ImGui::CollapsingHeader(
              GetLang().ReadString("Data", "data_text", "Data").c_str())) {
        LimitedFloat(
            GetLang().ReadString("Data", "data_health", "Health").c_str(),
            &t->m_fHealth, 1.0f, InputLimits::maxHealth);
        LimitedFloat(
            GetLang()
                .ReadString("Data", "data_max_health", "Max. Health")
                .c_str(),
            &t->m_fMaxHealth, 1.0f, InputLimits::maxHealth);
        LimitedInt(
            GetLang().ReadString("Data", "data_will", "Will").c_str(),
            &stats->m_nStamina, 0, InputLimits::maxWill, 0);
        LimitedInt(
            GetLang().ReadString("Data", "data_max_will", "Max. Will").c_str(),
            &stats->m_nMaxStamina, 0, InputLimits::maxWill, 0);
        LimitedInt(
            GetLang().ReadString("Data", "data_gold", "Gold").c_str(),
            &stats->m_nMoney, 0, InputLimits::maxGold);
        DrawHeroAge(stats, morph);
        if (hero) {
          ImGui::Checkbox(
              GetLang()
                  .ReadString("Data", "data_can_use_weapons", "Can Use Weapons")
                  .c_str(),
              &hero->m_bCanUseWeapons);
          ImGui::Checkbox(
              GetLang()
                  .ReadString("Data", "data_can_use_will", "Can Use Will")
                  .c_str(),
              &hero->m_bCanUseWill);

          ImGui::Separator();
          ImGui::Text("%s", GetLang()
                          .ReadString("Data", "data_renown_text", "Renown Data")
                          .c_str());
          ImGui::Separator();

          DrawHeroRenown(stats);
          DrawHeroMorality(stats);

          static int titleObjectID = 1220;
          const char *defPrefix = "OBJECT_HERO_TITLE";

          ImGui::Separator();
          ImGui::Text(
              "%s", GetLang().ReadString("Data", "data_title", "Title").c_str());
          ImGui::Separator();
          ImGui::PushItemWidth(-FLT_MIN);

          // CTCHero keeps the definition of the title at +0x14
          static const bool titleKnown = Memory::MemEquals(0x6CA43F, {0x89, 0x56, 0x10, 0x89, 0x5E, 0x14});
          const int heroTitle = titleKnown ? *reinterpret_cast<const int *>(reinterpret_cast<const char *>(hero) + 0x14) : 0;
          static int shownTitle = 0;
          CGameDefinitionManager *titleDefs = CGameDefinitionManager::GetDefinitionManager();
          // show the hero's own title, then leave the choice to the player
          if (heroTitle > 0 && heroTitle != shownTitle && titleDefs) {
            shownTitle = heroTitle;
            for (const auto &pair : object_dir) {
              if (pair.second.original.find(defPrefix) != 0)
                continue;
              CCharString name((char *)pair.second.original.c_str());
              if (titleDefs->GetDefGlobalIndexFromName(&name) == heroTitle) {
                EntryId(pair.first, titleObjectID);
                break;
              }
            }
          }

          std::string currentTitle = "Unknown";
          std::string translate = "Unknown";

          auto it = object_dir.find(std::to_string(titleObjectID));
          if (it != object_dir.end()) {
            currentTitle = it->second.original;
            translate = it->second.translate;
          }

          SearchPick pick;
          if (SearchCombo("##title", translate, [defPrefix](SearchRows &rows) {
                for (const auto &pair : object_dir) {
                  int id = 0;
                  if (pair.second.original.find(defPrefix) == 0 && EntryId(pair.first, id))
                    AddSearchRow(rows, id, pair.second.translate);
                }
              }, titleObjectID, pick))
            titleObjectID = pick.id;
          ImGui::PopItemWidth();

          if (ImGui::Button(
                  GetLang()
                      .ReadString("Data", "data_set_title", "Set Title")
                      .c_str(),
                  {-FLT_MIN, 0})) {
            Notifications->SetNotificationTime(2500);
            Notifications->PushNotification(
                "%s", (translate + " [" + currentTitle + "]").c_str());

            const int titleDefIndex = DefIndex(currentTitle.c_str());
            if (titleDefIndex > 0)
              QueueOnTC<CTCHero>(t, TCI_HERO,
                                 [titleDefIndex](CTCHero *hero) { hero->SetTitle(titleDefIndex); });
          }
        }
        if (exp) {
          ImGui::Separator();
          ImGui::Text(
              "%s", GetLang().ReadString("Exp", "exp_text", "Experience").c_str());
          ImGui::Separator();

          LimitedInt(
              GetLang().ReadString("Exp", "exp_general", "General").c_str(),
              &exp->m_nGeneralExperience, 0, InputLimits::maxExperience, 0);
          LimitedInt(
              GetLang().ReadString("Exp", "exp_strength", "Strength").c_str(),
              &exp->m_pExperience[EXPERIENCE_STRENGTH], 0, InputLimits::maxExperience, 0);
          LimitedInt(
              GetLang().ReadString("Exp", "exp_will", "Will").c_str(),
              &exp->m_pExperience[EXPERIENCE_WILL], 0, InputLimits::maxExperience, 0);
          LimitedInt(
              GetLang().ReadString("Exp", "exp_skill", "Skill").c_str(),
              &exp->m_pExperience[EXPERIENCE_SKILL], 0, InputLimits::maxExperience, 0);

          if (ImGui::Button(
                  GetLang()
                      .ReadString("Exp", "exp_learn_all", "Learn All Abilities")
                      .c_str())) {
            WorldActions::Queue([](CWorld *) {
              CThing *hero = Game::Hero();
              for (int i = 1; hero && i < MAX_NUMBER_OF_HERO_ABILITIES; i++)
                hero->LearnAbility((EHeroAbility)i, 1, -1, 1);
            });
          }
          ImGui::SameLine();
          if (ImGui::Button(GetLang()
                                .ReadString("Exp", "exp_abilities_to_max",
                                            "Abilities To Max Level")
                                .c_str())) {
            WorldActions::Queue([](CWorld *) {
              CThing *hero = Game::Hero();
              CTCInventoryAbilities *abilities =
                  hero ? (CTCInventoryAbilities *)hero->GetTC(TCI_HERO_ABILITIES) : nullptr;
              if (abilities)
                abilities->ForceAllAbilitesToMaxLevel();
            });
          }
          if (ImGui::Button(GetLang()
                                .ReadString("Exp", "exp_learn_all_expressions",
                                            "Learn All Expressions")
                                .c_str(),
                            {-FLT_MIN, 0})) {
            WorldActions::Queue([](CWorld *) {
              CThing *hero = Game::Hero();
              for (auto expression : expressionNames) {
                if (!hero)
                  break;
                CCharString expressionName((char *)expression);
                hero->LearnExpression(&expressionName, -1, 1);
              }
            });
          }
          DrawHeroAbilityLists();
        }
        if (stats) {
          ImGui::Separator();
          ImGui::Text(
              "%s", GetLang().ReadString("Stats", "stats_text", "Misc.").c_str());
          ImGui::Separator();

          ImGui::InputFloat(GetLang()
                                .ReadString("Stats", "stats_sound_radius_mult",
                                            "Sound Radius Multiplier")
                                .c_str(),
                            &stats->m_fSoundRadiusMultiplier);
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("Stats", "stats_sound_help",
              "Multiplies the hero's sound detection radius. Unusual values can affect how other characters notice the hero.").c_str());
          ImGui::InputFloat(GetLang()
                                .ReadString("Stats", "stats_visibility_mult",
                                            "Visibility Multiplier")
                                .c_str(),
                            &stats->m_fVisibilityMultiplier);
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("Stats", "stats_visibility_help",
              "Multiplies the hero's visibility to other characters. Unusual values can affect detection.").c_str());
          ImGui::InputFloat(GetLang()
                                .ReadString("Stats", "stats_chicken_throw",
                                            "Max Chicken Throw")
                                .c_str(),
                            &stats->m_fMaxChickenThrow);
          ImGui::Checkbox(GetLang()
                              .ReadString("Stats", "stats_has_scripted_sex",
                                          "Had Scripted Sex")
                              .c_str(),
                          &stats->m_bHadScriptedSex);
          ImGui::Checkbox(GetLang()
                              .ReadString("Stats", "stats_has_scripted_gay_sex",
                                          "Had Scripted Gay Sex")
                              .c_str(),
                          &stats->m_bHadScriptedGaySex);
        }
      }
    }
    if (ImGui::CollapsingHeader(
            GetLang().ReadString("Morph", "morph_text", "Morph").c_str())) {
      bool hide = hideSheathedWeapons.load(std::memory_order_relaxed);
      if (ImGui::Checkbox(GetLang().ReadString("Data", "data_hide_sheathed",
                                              "Hide sheathed weapons").c_str(),
                          &hide)) {
        ApplyToggle(RT_HIDE_SHEATHED, hide, nullptr);
        RememberToggle(RT_HIDE_SHEATHED, hideSheathedWeapons.load());
      }
      if (morph) {
        bool changed = ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_strength", "Strength").c_str(),
            &morph->m_fStrength, 0.00f, 1.0f);
        changed |= ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_berserk", "Berserk").c_str(),
            &morph->m_fBerserk, 0.00f, 1.0f);
        changed |= ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_will", "Will").c_str(),
            &morph->m_fWill, 0.00f, 1.0f);
        changed |= ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_skill", "Skill").c_str(),
            &morph->m_fSkill, 0.00f, 1.0f);
        changed |= ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_age", "Age").c_str(),
            &morph->m_fAge, 0.00f, 1.0f);
        changed |= ImGui::SliderFloat(
            GetLang()
                .ReadString("Morph", "morph_alignment", "Alignment")
                .c_str(),
            &morph->m_fAlign, 0.00f, 1.0f);
        changed |= ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_fatness", "Fatness").c_str(),
            &morph->m_fFat, 0.00f, 1.0f);

        changed |= ImGui::Checkbox(
            GetLang().ReadString("Morph", "morph_kid", "Kid").c_str(),
            &morph->m_bKid);
        // the model is rebuilt a few times a second while a slider moves
        static bool unapplied = false;
        static DWORD appliedAt = 0;
        unapplied = unapplied || changed;
        if (unapplied && GetTickCount() - appliedAt >= 200) {
          morph->m_bUpdate = true;
          unapplied = false;
          appliedAt = GetTickCount();
        }
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("Morph", "morph_help",
            "These values change the hero's appearance at once; extreme changes can look unexpected.").c_str());
      }
    }
    if (carrying) {
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Weapon", "weapon_text", "Weapon")
                  .c_str())) {
        if (DeveloperMode())
          DrawSpecialWeapons(nullptr);
        DrawWeaponDamage();
        CThing *thingPrimarySlot = carrying->GetThingInPrimarySlot();

        CTCObjectAugmentations *augObject =
            thingPrimarySlot && thingPrimarySlot->HasTC(TCI_WEAPON)
                ? (CTCObjectAugmentations *)thingPrimarySlot->GetTC(TCI_OBJECT_AUGMENTATIONS)
                : nullptr;

        if (augObject) {
          ImGui::Separator();
          ImGui::Text(
              "%s", GetLang()
                  .ReadString("Weapon", "weapon_augmentation", "Augmentations")
                  .c_str());
          ImGui::Separator();

          int numberOfSlots = augObject->GetNumberOfSlots();
          static int selectedAug = 0;

          const auto &augList = AugmentationList();

          if (selectedAug >= (int)augList.size()) selectedAug = 0;

          ImGui::Text(GetLang()
                          .ReadString("Weapon", "weapon_dmg_multi",
                                      "Damage Multiplier: %f")
                          .c_str(),
                      augObject->GetDamageMultiplier());
          ImGui::Text(GetLang()
                          .ReadString("Weapon", "weapon_exp_multi",
                                      "Expirience Multiplier: %f")
                          .c_str(),
                      augObject->GetExperienceMultiplier());

          ImGui::BeginChild(
              GetLang()
                  .ReadString("Weapon", "weapon_aug_slots", "Augmention Slots")
                  .c_str(),
              {0, -ImGui::GetFrameHeightWithSpacing() + 200}, true);
          if (numberOfSlots == 0) {
            ImGui::LabelText("", "%s", GetLang()
                                     .ReadString("Weapon", "weapon_no_slots",
                                                 "No Slots Available")
                                     .c_str());
          } else {
            for (int i = 0; i < numberOfSlots; i++) {
              const std::string augName = SlotAugmentation(augObject, i);

              std::string displayName = augName;

              auto it_id = object_original_to_id.find(augName);
              if (it_id != object_original_to_id.end()) {
                auto it_trans = object_dir.find(it_id->second);
                if (it_trans != object_dir.end())
                  displayName = it_trans->second.translate;
              }

              ImGui::LabelText("", "%s", displayName.c_str());

              ImGui::SameLine();
              ImGui::PushID(i);
              if (ImGui::Button(
                      GetLang()
                          .ReadString("Weapon", "weapon_btn_set", "Set")
                          .c_str())) {
                if (selectedAug < (int)augList.size())
                  AttachAugmentation(thingPrimarySlot, augList[selectedAug].second.c_str(), i);
              }
              ImGui::SameLine();
              if (ImGui::Button(
                      GetLang()
                          .ReadString("Weapon", "weapon_btn_clear", "Clear")
                          .c_str())) {
                RemoveAugmentation(thingPrimarySlot, i);
              }
              ImGui::PopID();
            }
          }
          ImGui::EndChild();

          ImGui::LabelText("", "%s", GetLang()
                                   .ReadString("Weapon", "weapon_aug_name",
                                               "Augmentation Name")
                                   .c_str());
          ImGui::PushItemWidth(-FLT_MIN);

          SearchPick pick;
          if (SearchCombo("##augmentation",
                          !augList.empty() ? object_dir[augList[selectedAug].first].translate : "No augmentations",
                          [&augList](SearchRows &rows) {
                            for (size_t i = 0; i < augList.size(); ++i)
                              AddSearchRow(rows, (int)i, object_dir[augList[i].first].translate);
                          }, selectedAug, pick))
            selectedAug = pick.id;

          ImGui::PopItemWidth();

          {
            PatchGuard guard(CodePatches::NoSlotsLimit);
            if (ImGui::Checkbox(GetLang()
                                    .ReadString("Weapon",
                                                "weapon_disable_slot_limit",
                                                "Disable Slots Limit")
                                    .c_str(),
                                &slotsLimit)) {
              SetSlotsLimitDisabled(slotsLimit);
              RememberToggle(RT_NO_SLOTS_LIMIT, slotsLimit);
            }
          }
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("Weapon", "weapon_slot_limit_help",
              "Removes the game's slot limit before adding augmentation slots. Extra slots can affect weapon behavior; save before experimenting.").c_str());

          if (ImGui::Button(GetLang()
                                .ReadString("Weapon", "weapon_add_new_slot",
                                            "Add New Slot")
                                .c_str(),
                            {-FLT_MIN, 0})) {
            QueueOnTC<CTCObjectAugmentations>(
                thingPrimarySlot, TCI_OBJECT_AUGMENTATIONS,
                [](CTCObjectAugmentations *weapon) { weapon->AddNewSlot(); });
          }
        } else {
          ImGui::Text("%s", GetLang()
                          .ReadString("Weapon", "weapon_so_selected_weapon",
                                      "No selected weapon")
                          .c_str());
        }
      }
    }
    if (haste) {
      if (ImGui::CollapsingHeader(
              GetLang().ReadString("Haste", "haste_text", "Haste").c_str())) {
        static float combatSpeed = 1;
        LimitedFloat(
            GetLang()
                .ReadString("Haste", "haste_adr_multi", "Adrenaline Multiplier")
                .c_str(),
            &combatSpeed, 0.1f, 10.0f);
        if (ImGui::Button(
                GetLang()
                    .ReadString("Haste", "haste_set_adr", "Set Adrenaline")
                    .c_str(),
                {-FLT_MIN, 0})) {
          WorldActions::QueueOnThing(t, [speed = combatSpeed](CWorld *, CThing *hero) {
            CTCHaste *haste = (CTCHaste *)hero->GetTC(TCI_HASTE);
            if (!haste)
              return;
            haste->UnsetActionSpeedMultiplier(hero);
            haste->SetActionSpeedMultiplier(hero, speed);
          });
        }
        ImGui::Separator();
        ImGui::Text("%s", GetLang()
                        .ReadString("Haste", "haste_movement", "Movement")
                        .c_str());
        ImGui::Separator();

        const std::string movementNames[] = {
            GetLang().ReadString("Movement", "mov_slow", "Slow Walk"),
            GetLang().ReadString("Movement", "mov_walk", "Walk"),
            GetLang().ReadString("Movement", "mov_jog", "Jog"),
            GetLang().ReadString("Movement", "mov_run", "Run"),
            GetLang().ReadString("Movement", "mov_roll", "Roll")};

        for (int i = 0; i < TOTAL_MOVEMENT_TYPES - 1; i++) {
          float &speed = *(float *)((int)t + 0x18C + (i * sizeof(int)));

          LimitedFloat(movementNames[i].c_str(), &speed, 0.0f, 100.0f);
        }

        ImGui::Separator();
        ImGui::Text("%s", GetLang()
                        .ReadString("Haste", "haste_move_type", "Movement Type")
                        .c_str());
        ImGui::Separator();

        bool changed = false;
        {
          PatchGuard guard(CodePatches::WalkMovement);
          changed |= ImGui::RadioButton(
              GetLang()
                  .ReadString("Haste", "haste_move_type_default", "Default")
                  .c_str(),
              &movementType, DEFAULT_MOVEMENT);
          ImGui::SameLine();
          changed |= ImGui::RadioButton(
              GetLang()
                  .ReadString("Haste", "haste_move_type_walk", "Walk Movement")
                  .c_str(),
              &movementType, WALK_MOVEMENT);
          ImGui::SameLine();
          changed |= ImGui::RadioButton(
              GetLang()
                  .ReadString("Haste", "haste_move_type_jog", "Jog Movement")
                  .c_str(),
              &movementType, JOG_MOVEMENT);
          ImGui::SameLine();
          changed |= ImGui::RadioButton(
              GetLang()
                  .ReadString("Haste", "haste_move_type_run", "Run Movement")
                  .c_str(),
              &movementType, RUN_MOVEMENT);
        }
        if (changed)
          SetMovementType(movementType);
      }
    }
    if (ImGui::CollapsingHeader(
            GetLang()
                .ReadString("Spell", "spell_text", "Spell Data")
                .c_str())) {
      DrawAbilityTuning();
      if (DeveloperMode()) {
        DrawSpellEffects();
        DrawSwordBlast();
      }
      ImGui::Separator();
    }
    if (ImGui::CollapsingHeader(
            GetLang().ReadString("Input", "input_text", "Input").c_str())) {
      ImGui::TextWrapped(
          "%s", GetLang().ReadString("Input", "input_help", "").c_str());
      if (ImGui::Button(
              GetLang().ReadString("Input", "input_disable", "Disable").c_str(),
              {-FLT_MIN, 0})) {
        WorldActions::Queue([](CWorld *) {
          if (CPlayer *plr = Game::MainPlayer())
            plr->DisableInput();
        });
      }
      if (ImGui::Button(
              GetLang().ReadString("Input", "input_enable", "Enable").c_str(),
              {-FLT_MIN, 0})) {
        WorldActions::Queue([](CWorld *) {
          if (CPlayer *plr = Game::MainPlayer())
            plr->EnableInput();
        });
      }
      ShowHelpMarker(GetLang().ReadString("Input", "input_toggle_help",
          "Disable blocks player input; use Enable to restore it. Keep the menu accessible before disabling input.").c_str());
    }
    if (ImGui::CollapsingHeader(
            GetLang()
                .ReadString("Appearance", "ap_text", "Appearance")
                .c_str())) {
      DrawCharacterModels(t, true);
      if (DeveloperMode())
        DrawEyeModels(t, true);
      DrawHeroHair(t, nullptr);
      DrawHeroTattoos();
      DrawWeaponModels(t, true);
      DrawHeroSize();
      if (DeveloperMode())
        DrawHeroHandItem(nullptr);
      DrawAppearanceCollapse(t);
    }
    if (physics) {
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Physics", "phys_text", "Physics")
                  .c_str())) {
        DrawPhysicsCollapse(t);
        bool isGravityEnabled = physics->IsGravityEnabled();
        if (ImGui::Checkbox(GetLang()
                                .ReadString("Physics", "phys_enable_gravity",
                                            "Enable Gravity")
                                .c_str(),
                            &isGravityEnabled))
          QueueOnTC<CTCPhysicsStandard>(t, TCI_PHYSICS, [isGravityEnabled](CTCPhysicsStandard *physics) {
            physics->EnableGravity(isGravityEnabled);
          });
        ImGui::Checkbox(GetLang()
                            .ReadString("Physics", "phys_enable_collision",
                                        "Enable Player Collision")
                            .c_str(),
                        &NGlobalConsole::EnableHeroThingCollision);
      }
    }
  }
}
