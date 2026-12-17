#include "ApiCommon.h"
#include "../LuaThing.h"
#include "../../BodyModels.h"
#include "../../NpcModels.h"
#include "../../CharacterAppearance.h"
#include "../../CodePatches.h"
#include "../../GiveAllItems.h"
#include "../../HeroHands.h"
#include "../../HeroProgress.h"
#include "../../HeroWeapons.h"
#include "../../ItemModels.h"
#include "../../WeaponDamage.h"
#include "../../WorldActions.h"
#include "../../menu/HeroParts.h"
#include "../../menu/ItemParts.h"
#include <cstring>

// The look of the hero, his weapons, what he carries and what he does

namespace Api {

namespace {

// a change of the look the game is still busy with: a task waits for it
#define ASK(request, action)                                                                                          \
  if (!(request))                                                                                                      \
    return Busy(L, action);                                                                                            \
  return 0

std::string HairId(const char *model) { return IdOf(model, "OBJECT_HERO_"); }

// the haircuts the menu offers
std::vector<const GiveStyleCard *> Haircuts() {
  std::vector<const GiveStyleCard *> list;
  for (const GiveStyleCard &style : giveStyleCards) {
    if (style.hairKey)
      list.push_back(&style);
  }
  return list;
}

// the game has no getter, so the one the script chose is answered
int hair = -1;

int Hair(lua_State *L) {
  const std::vector<const GiveStyleCard *> list = Haircuts();
  if (hair < 0)
    lua_pushstring(L, "");
  else
    lua_pushstring(L, HairId(list[hair]->model).c_str());
  return 1;
}

int SetHair(lua_State *L) {
  const int chosen = ItemArg(L, 2, "hair");
  CThing *hero = Hero(L);
  if (!hero->GetTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS))
    Unavailable(L);
  if (!CharacterAppearance::RequestHair(hero, Haircuts()[chosen]->model))
    return Busy(L, SetHair);
  hair = chosen;
  return 0;
}

std::string EyeId(int i) {
  return i == 0 ? "own" : i == 1 ? "none" : IdOf(eyeMeshes[i - 2].name, "");
}

int Eyes(lua_State *L) {
  lua_pushstring(L, EyesId(CharacterAppearance::EyeModel(Hero(L))).c_str());
  return 1;
}

int SetEyes(lua_State *L) {
  const unsigned int mesh = EyesMesh(ItemArg(L, 2, "eyes"));
  ASK(CharacterAppearance::RequestEyes(Hero(L), mesh, true), SetEyes);
}

FableBody::ModelGroup BodyModels(lua_State *L, CThing *hero) {
  const auto models = FableBody::CompatibleModels(true, CharacterAppearance::BodyModel(hero));
  if (!models.begin)
    Unavailable(L);
  return models;
}

// by the number of the model in the game
int HeroModel(lua_State *L) {
  CThing *hero = Hero(L);
  const unsigned int preview = CharacterAppearance::PreviewModel(hero);
  lua_pushinteger(L, preview ? preview : CharacterAppearance::BodyModel(hero));
  return 1;
}

int SetModel(lua_State *L) {
  CThing *hero = Hero(L);
  const FableBody::ModelGroup models = BodyModels(L, hero);
  const unsigned int own = CharacterAppearance::BodyModel(hero);
  const unsigned int wanted = lua_isnoneornil(L, 2) ? own : static_cast<unsigned int>(Integer(L, 2, "model"));
  if (wanted != own && !models.Contains(wanted) && !NpcModels::Find(wanted))
    Unknown(L, std::to_string(wanted));
  ASK(CharacterAppearance::RequestModel(hero, wanted == own ? 0 : wanted, true), SetModel);
}

bool FindWeapon(bool melee, WeaponLook &look) {
  CThing *hero = Game::Hero();
  for (int slot = 0; hero && slot < 4; slot++) {
    if (FindWeaponLook(hero, true, slot, look) && (look.group.begin == FableItems::meleeModels) == melee)
      return true;
  }
  return false;
}

WeaponLook Weapon(lua_State *L, bool melee) {
  WeaponLook look;
  if (!FindWeapon(melee, look))
    Fail(L, "unavailable", "api_no_weapon", "the hero has no such weapon");
  return look;
}

int HasMelee(lua_State *L) {
  WeaponLook look;
  lua_pushboolean(L, FindWeapon(true, look));
  return 1;
}

int HasRanged(lua_State *L) {
  WeaponLook look;
  lua_pushboolean(L, FindWeapon(false, look));
  return 1;
}

// the models the weapon the hero carries now can take
std::vector<FableItems::ItemModel> Looks(bool melee) {
  WeaponLook look;
  std::vector<FableItems::ItemModel> list;
  if (FindWeapon(melee, look))
    list.assign(look.group.begin, look.group.end);
  return list;
}

std::string WeaponId(const FableItems::ItemModel &model) { return IdOf(model.object, "OBJECT_"); }

int PushLook(lua_State *L, bool melee) {
  const WeaponLook look = Weapon(L, melee);
  const unsigned int preview = CharacterAppearance::PreviewModel(look.weapon);
  const unsigned int current = preview ? preview : look.source;
  for (const FableItems::ItemModel &model : Looks(melee)) {
    if (model.id == current) {
      lua_pushstring(L, WeaponId(model).c_str());
      return 1;
    }
  }
  lua_pushstring(L, "");
  return 1;
}

int SetLook(lua_State *L, bool melee, lua_CFunction again) {
  const WeaponLook look = Weapon(L, melee);
  const int chosen = ItemArg(L, 2, melee ? "melee_looks" : "ranged_looks");
  const unsigned int model = Looks(melee)[chosen].id;
  // the weapon's own model takes the preview off
  if (!CharacterAppearance::RequestItemModel(look.weapon, model == look.source ? 0 : model, false))
    return Busy(L, again);
  return 0;
}

int MeleeLook(lua_State *L) { return PushLook(L, true); }
int SetMeleeLook(lua_State *L) { return SetLook(L, true, SetMeleeLook); }
int RangedLook(lua_State *L) { return PushLook(L, false); }
int SetRangedLook(lua_State *L) { return SetLook(L, false, SetRangedLook); }

CThing *Damaging(lua_State *L, bool melee) {
  if (!WeaponDamage::Install())
    Unavailable(L);
  return Weapon(L, melee).weapon;
}

int Damage(lua_State *L, bool melee) {
  lua_pushnumber(L, WeaponDamage::Get(Damaging(L, melee)));
  return 1;
}

int SetDamage(lua_State *L, bool melee) {
  CThing *weapon = Damaging(L, melee);
  const float value = static_cast<float>(Number(L, 2, "damage"));
  if (value < 0 || value > WeaponDamage::maxMultiplier)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "damage");
  WeaponDamage::Set(weapon, value);
  WeaponDamage::Save(weapon);
  return 0;
}

int MeleeDamage(lua_State *L) { return Damage(L, true); }
int SetMeleeDamage(lua_State *L) { return SetDamage(L, true); }
int RangedDamage(lua_State *L) { return Damage(L, false); }
int SetRangedDamage(lua_State *L) { return SetDamage(L, false); }

std::string HandId(int i) {
  if (i == 0)
    return "none";
  i--;
  if (i < HeroHands::numItems)
    return IdOf(HeroHands::items[i].object, "OBJECT_");
  i -= HeroHands::numItems;
  if (i < HeroHands::numProps)
    return IdOf(HeroHands::props[i].name, "");
  i -= HeroHands::numProps;
  if (i < HeroHands::numShields)
    return IdOf(HeroHands::shields[i].name, "");
  return WeaponId(FableItems::meleeModels[i - HeroHands::numShields]);
}

int HandCount() {
  return 1 + HeroHands::numItems + HeroHands::numProps + HeroHands::numShields +
         static_cast<int>(IM_ARRAYSIZE(FableItems::meleeModels));
}

int LeftHand(lua_State *L) {
  int chosen = 0;
  if (HeroHands::Requested() >= 0) {
    chosen = 1 + HeroHands::Requested();
  } else if (const unsigned int mesh = HeroHands::RequestedLook()) {
    int at = 1 + HeroHands::numItems;
    for (int i = 0; i < HeroHands::numProps; i++, at++)
      chosen = HeroHands::props[i].mesh == mesh ? at : chosen;
    for (int i = 0; i < HeroHands::numShields; i++, at++)
      chosen = HeroHands::shields[i].mesh == mesh ? at : chosen;
    for (const FableItems::ItemModel &model : FableItems::meleeModels) {
      chosen = model.id == mesh ? at : chosen;
      at++;
    }
  }
  lua_pushstring(L, HandId(chosen).c_str());
  return 1;
}

int SetLeftHand(lua_State *L) {
  int chosen = ItemArg(L, 2, "hand_items");
  Hero(L);
  if (chosen <= HeroHands::numItems) {
    HeroHands::Request(chosen - 1);
    return 0;
  }
  chosen -= 1 + HeroHands::numItems;
  if (chosen < HeroHands::numProps)
    HeroHands::RequestLook(HeroHands::props[chosen].mesh);
  else if (chosen - HeroHands::numProps < HeroHands::numShields)
    HeroHands::RequestLook(HeroHands::shields[chosen - HeroHands::numProps].mesh);
  else
    HeroHands::RequestLook(FableItems::meleeModels[chosen - HeroHands::numProps - HeroHands::numShields].id);
  return 0;
}

std::string NpcId(int i) { return IdOf(HeroWeapons::weapons[i].object, "OBJECT_"); }

int EquipNpc(lua_State *L) {
  const int weapon = ItemArg(L, 2, "npc_weapons");
  Hero(L);
  HeroWeapons::Request(weapon);
  return 0;
}

// what the game does with the weapons and the things of the hero
#define SCRIPT_ACTION(name, method)                                                                                   \
  int name(lua_State *L) {                                                                                             \
    CGameScriptInterface *script = Script(L);                                                                          \
    Hero(L);                                                                                                           \
    Guarded(L, #method, [&] { script->method(); });                                                                    \
    return 0;                                                                                                          \
  }
SCRIPT_ACTION(Sheathe, SheatheHeroWeapons)
SCRIPT_ACTION(RemoveWeapons, RemoveAllHeroWeapons)
SCRIPT_ACTION(ConfiscateWeapons, ConfiscateAllHeroWeapons)
SCRIPT_ACTION(ReturnItems, ReturnAllConfiscatedItemsToHero)
#undef SCRIPT_ACTION

int Confiscate(lua_State *L) {
  CGameScriptInterface *script = Script(L);
  Hero(L);
  if (lua_isnoneornil(L, 2)) {
    Guarded(L, "confiscate", [&] { script->ConfiscateAllHeroItems(); });
    return 0;
  }
  const std::string text = GameText(L, 2, "item");
  CCharString name(const_cast<char *>(text.c_str()));
  Guarded(L, "confiscate", [&] { script->ConfiscateItemsOfTypeFromHero(&name); });
  return 0;
}

int Augments(lua_State *L) {
  CThing *weapon = AugmentedWeapon(Hero(L));
  std::string text;
  CTCObjectAugmentations *slots =
      weapon ? (CTCObjectAugmentations *)weapon->GetTC(TCI_OBJECT_AUGMENTATIONS) : nullptr;
  // the slots are asked until there is no name, the game keeps a handful
  for (int i = 0; slots && i < 16; i++) {
    const std::string name = SlotAugmentation(slots, i);
    if (name.empty())
      continue;
    text += (text.empty() ? "" : ", ") + name;
  }
  lua_pushstring(L, text.c_str());
  return 1;
}

int Give(lua_State *L) {
  const std::string name = String(L, 2, "item");
  const int count = lua_isnoneornil(L, 3) ? 1 : Integer(L, 3, "count");
  CThing *hero = Hero(L);
  if (!object_original_to_id.count(name))
    Unknown(L, name);
  const int added = GiveItemByName(hero, name.c_str(), count < 1 ? 1 : count > 100 ? 100 : count);
  if (added < 0)
    Fail(L, "unavailable", "api_cant_give", "'%1' can't be put into the inventory", name);
  lua_pushinteger(L, added);
  return 1;
}

int AddRenown(lua_State *L) {
  const int points = Integer(L, 2, "points");
  if (points < 0 || points > 1000000)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "points");
  Hero(L);
  if (!HeroProgress::Available())
    Unavailable(L);
  ASK(HeroProgress::RequestRenown(points), AddRenown);
}

// the game has no getter of the input, what was set is answered
bool input = true;

int Input(lua_State *L) {
  lua_pushboolean(L, input);
  return 1;
}

int SetInput(lua_State *L) {
  const bool on = Boolean(L, 2, "input_enabled");
  if (!Game::MainPlayer())
    Refused(L);
  input = on;
  WorldActions::Queue([on](CWorld *) {
    if (CPlayer *player = Game::MainPlayer())
      on ? player->EnableInput() : player->DisableInput();
  });
  return 0;
}

// the title of the hero, its definition is at +0x14 of CTCHero
int Title(lua_State *L) {
  static const bool known = Memory::MemEquals(0x6CA43F, {0x89, 0x56, 0x10, 0x89, 0x5E, 0x14});
  CTCHero *hero = (CTCHero *)Hero(L)->GetTC(TCI_HERO);
  const int def = known && hero ? *reinterpret_cast<const int *>(reinterpret_cast<const char *>(hero) + 0x14) : 0;
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  for (const auto &pair : object_dir) {
    if (def <= 0 || !defs || pair.second.original.find("OBJECT_HERO_TITLE") != 0)
      continue;
    CCharString name(const_cast<char *>(pair.second.original.c_str()));
    if (defs->GetDefGlobalIndexFromName(&name) == def) {
      lua_pushstring(L, pair.second.original.c_str());
      return 1;
    }
  }
  lua_pushstring(L, "");
  return 1;
}

int SetTitle(lua_State *L) {
  const std::string name = String(L, 2, "title");
  if (name.compare(0, 17, "OBJECT_HERO_TITLE"))
    Unknown(L, name);
  const int def = DefIndex(name.c_str());
  if (def <= 0)
    Unknown(L, name);
  CTCHero *hero = (CTCHero *)Hero(L)->GetTC(TCI_HERO);
  if (!hero)
    Refused(L);
  hero->SetTitle(def);
  return 0;
}

// hero:respawn(definition [, {pos=, recreate=}])
int Respawn(lua_State *L) {
  const std::string name = String(L, 2, "definition");
  const char *definition = nullptr;
  for (const char *each : heroDefinitions) {
    if (name == each)
      definition = each;
  }
  if (!definition || DefIndex(definition) <= 0)
    Unknown(L, name);
  Hero(L);
  if (!CodePatches::Available(CodePatches::ReinitCharacter))
    Unavailable(L);
  if (Option(L, 3, "pos")) {
    float at[3];
    Vector(L, -1, "pos", at);
    lua_pop(L, 1);
    CVector *position = FGlobals::GOverridePlayerStartPos;
    position->X = at[0];
    position->Y = at[1];
    position->Z = at[2];
  }
  RespawnHero(definition, Flag(L, 3, "recreate", true));
  return 0;
}

// hero:animate(name [, {loop=, physics=, movement=, look=, freeze=, wait=, priority=, repeats=}])
int Animate(lua_State *L) {
  const std::string name = String(L, 2, "name");
  if (!TranslationOf(creature_animations_dir, name))
    Unknown(L, name);
  CThing *creature = LuaThing::Check(L, 1);
  if (!creature->HasTC(TCI_SCRIPTED_CONTROL))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  AnimationOptions options = {name};
  options.looping = Flag(L, 3, "loop", false);
  options.usePhysics = Flag(L, 3, "physics", false);
  options.useMovement = Flag(L, 3, "movement", false);
  options.allowLooking = Flag(L, 3, "look", false);
  options.stayOnLastFrame = Flag(L, 3, "freeze", false);
  options.wait = Flag(L, 3, "wait", false);
  options.priority = static_cast<int>(Field(L, 3, "priority", 0));
  options.loops = static_cast<int>(Field(L, 3, "repeats", 0));
  PlayAnimation(creature, options);
  return 0;
}

int DropWeapon(lua_State *L) {
  const bool destroy = !lua_isnoneornil(L, 2) && Boolean(L, 2, "destroy");
  CThing *hero = Hero(L);
  if (!CodePatches::Available(CodePatches::DropSheathed))
    Unavailable(L);
  DropCarried(hero, destroy);
  return 0;
}

void RegisterSources() {
  Items hairs;
  hairs.count = [](int) { return static_cast<int>(Haircuts().size()); };
  hairs.id = [](int, int i) { return HairId(Haircuts()[i]->model); };
  hairs.name = [](int, int i) {
    return GetLang().ReadString("Appearance", Haircuts()[i]->hairKey, Haircuts()[i]->hairLabel);
  };
  hairs.definition = [](int, int i) { return std::string(Haircuts()[i]->model); };
  Source("hair", hairs);

  Items eyes;
  eyes.count = [](int) { return numEyeMeshes + 2; };
  eyes.id = [](int, int i) { return EyeId(i); };
  eyes.name = [](int, int i) {
    return i < 2 ? EyeId(i) : GetLang().ReadString("Appearance", eyeMeshes[i - 2].key, eyeMeshes[i - 2].name);
  };
  Source("eyes", eyes);

  Items melee, ranged;
  melee.count = [](int) { return static_cast<int>(Looks(true).size()); };
  melee.id = [](int, int i) { return WeaponId(Looks(true)[i]); };
  melee.name = [](int, int i) { return WeaponModelName(Looks(true)[i]); };
  melee.definition = [](int, int i) { return std::string(Looks(true)[i].object); };
  Source("melee_looks", melee);
  ranged.count = [](int) { return static_cast<int>(Looks(false).size()); };
  ranged.id = [](int, int i) { return WeaponId(Looks(false)[i]); };
  ranged.name = [](int, int i) { return WeaponModelName(Looks(false)[i]); };
  ranged.definition = [](int, int i) { return std::string(Looks(false)[i].object); };
  Source("ranged_looks", ranged);

  Items hands;
  hands.count = [](int) { return HandCount(); };
  hands.id = [](int, int i) { return HandId(i); };
  hands.name = [](int, int i) {
    if (i == 0 || i > HeroHands::numItems)
      return HandId(i);
    return HandItemName(i - 1);
  };
  Source("hand_items", hands);

  Items npc;
  npc.count = [](int) { return HeroWeapons::numWeapons; };
  npc.id = [](int, int i) { return NpcId(i); };
  npc.name = [](int, int i) { return SpecialWeaponName(i); };
  npc.definition = [](int, int i) { return std::string(HeroWeapons::weapons[i].object); };
  Source("npc_weapons", npc);
}

} // namespace

std::string EyesId(unsigned int mesh) {
  int chosen = mesh == CharacterAppearance::noEyes ? 1 : 0;
  for (int i = 0; i < numEyeMeshes; i++) {
    if (mesh == eyeMeshes[i].id)
      chosen = i + 2;
  }
  return EyeId(chosen);
}

unsigned int EyesMesh(int item) {
  return item == 0 ? 0 : item == 1 ? CharacterAppearance::noEyes : eyeMeshes[item - 2].id;
}

void RegisterLook() {
  RegisterSources();
  Bind("hero_hair", {Hair, SetHair});
  Bind("hero_eyes", {Eyes, SetEyes});
  Bind("hero_model", {HeroModel, SetModel});
  Bind("weapons_melee", {HasMelee});
  Bind("weapons_ranged", {HasRanged});
  Bind("melee_look", {MeleeLook, SetMeleeLook});
  Bind("ranged_look", {RangedLook, SetRangedLook});
  Bind("melee_damage", {MeleeDamage, SetMeleeDamage});
  Bind("ranged_damage", {RangedDamage, SetRangedDamage});
  Bind("weapons_left_hand", {LeftHand, SetLeftHand});
  Bind("weapons_equip_npc", {nullptr, nullptr, EquipNpc});
  Bind("weapons_sheathe", {nullptr, nullptr, Sheathe});
  Bind("weapons_remove_all", {nullptr, nullptr, RemoveWeapons});
  Bind("weapons_confiscate", {nullptr, nullptr, ConfiscateWeapons});
  Bind("weapons_augments", {Augments});
  Bind("inventory_confiscate", {nullptr, nullptr, Confiscate});
  Bind("inventory_return_all", {nullptr, nullptr, ReturnItems});
  Bind("hero_give", {nullptr, nullptr, Give});
  Bind("hero_add_renown", {nullptr, nullptr, AddRenown});
  Bind("hero_input", {Input, SetInput});
  Bind("hero_title", {Title, SetTitle});
  Bind("hero_respawn", {nullptr, nullptr, Respawn});
  Bind("creature_animate", {nullptr, nullptr, Animate});
  Bind("hero_drop_weapon", {nullptr, nullptr, DropWeapon});
}

} // namespace Api
