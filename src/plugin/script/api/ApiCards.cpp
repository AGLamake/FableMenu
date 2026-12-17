#include "ApiCommon.h"
#include "../LuaThing.h"
#include "../../Bodyguards.h"
#include "../../CharacterAppearance.h"
#include "../../ChestKeys.h"
#include "../../DeathExperience.h"
#include "../../HeroOpinion.h"
#include "../../MapMarks.h"
#include "../../NpcGroups.h"
#include "../../NpcNames.h"
#include "../../NpcWeapons.h"
#include "../../Placement.h"
#include "../../ReadableText.h"
#include "../../ThingTransform.h"
#include "../../WifeDowry.h"
#include "../../WorldActions.h"
#include "../../menu/ContainerParts.h"
#include "../../menu/HeroParts.h"
#include "../../menu/SearchList.h"
#include "../../menu/ThingActions.h"
#include <algorithm>
#include <map>

// What the cards of a creature, a building and an object do. They work through
// the same functions as the cards of the menu, so a script gets the same.

namespace Api {

namespace {

CThing *Self(lua_State *L) { return LuaThing::Check(L, 1); }

// the cards have no hero in these parts
CThing *Npc(lua_State *L) {
  CThing *creature = Self(L);
  if (creature == Game::Hero())
    Fail(L, "unavailable", "api_not_hero", "not for the hero");
  return creature;
}

template <typename T> T *Component(lua_State *L, CThing *thing, ETCInterfaceType type) {
  if (!thing->HasTC(type))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  return (T *)thing->GetTC(type);
}

unsigned long long Uid(CThing *thing) {
  return *reinterpret_cast<const unsigned long long *>(reinterpret_cast<const char *>(thing) + 0x18);
}

int PushBool(lua_State *L, bool value) {
  lua_pushboolean(L, value);
  return 1;
}

int PushInt(lua_State *L, long long value) {
  lua_pushinteger(L, value);
  return 1;
}

int PushText(lua_State *L, const std::string &value) {
  lua_pushlstring(L, value.c_str(), value.size());
  return 1;
}

int PushColor(lua_State *L, const float *values) {
  static const char *const keys[] = {"r", "g", "b"};
  PushTriple(L, values, keys);
  return 1;
}

int Amount(lua_State *L, int index, const char *name, int max) {
  const int value = Integer(L, index, name);
  if (value < 0 || value > max)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", name);
  return value;
}

float Range(lua_State *L, int index, const char *name, float min, float max) {
  const double value = Number(L, index, name);
  if (value < min || value > max)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", name);
  return static_cast<float>(value);
}

// ---- any object

int Hidden(lua_State *L) { return PushBool(L, Self(L)->IsInLimbo()); }
int SetHidden(lua_State *L) {
  const bool hidden = Boolean(L, 2, "hidden");
  WorldActions::QueueOnThing(Self(L), [hidden](CWorld *, CThing *thing) { thing->SetInLimbo(hidden ? 1 : 0); });
  return Applied(L);
}

CTCPhysicsStandard *Physics(lua_State *L) {
  return Component<CTCPhysicsStandard>(L, Self(L), TCI_PHYSICS);
}

int PhysicsOn(lua_State *L) { return PushBool(L, Physics(L)->IsPhysicsEnabled()); }
int SetPhysics(lua_State *L) {
  const bool on = Boolean(L, 2, "physics");
  Physics(L)->EnablePhysics(on);
  return 0;
}

int Direction(lua_State *L, bool up) {
  const RHSet &set = *Physics(L)->GetRHSet();
  const CVector &vector = up ? set.Up : set.Forward;
  PushVector(L, vector.X, vector.Y, vector.Z);
  return 1;
}

int SetDirection(lua_State *L, bool up) {
  CThing *thing = Self(L);
  const CVector vector = GameVector(L, 2, up ? "up_direction" : "facing");
  ThingTransform::State state;
  if (!ThingTransform::CanWrite(thing) || !ThingTransform::CanRotate(thing) || !ThingTransform::Read(thing, state))
    Fail(L, "unavailable", "api_cant_turn", "this object can't be turned");
  (up ? state.orientation.Up : state.orientation.Forward) = vector;
  if (!ThingTransform::Write(thing, state))
    Fail(L, "bad_value", "api_cant_turn", "this object can't be turned");
  return 0;
}

int Facing(lua_State *L) { return Direction(L, false); }
int SetFacing(lua_State *L) { return SetDirection(L, false); }
int UpDirection(lua_State *L) { return Direction(L, true); }
int SetUpDirection(lua_State *L) { return SetDirection(L, true); }

CThing *Door(lua_State *L) {
  CThing *thing = Self(L);
  // the game takes the animation for granted, a door without it only gets stuck
  if (!thing->HasTC(TCI_DOOR) || !thing->HasTC(TCI_ANIMATION))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  return thing;
}

int OpenDoor(lua_State *L) {
  QueueOnTC<CTCDoor>(Door(L), TCI_DOOR, [](CTCDoor *door) { door->Open(true); });
  return Applied(L);
}
int CloseDoor(lua_State *L) {
  QueueOnTC<CTCDoor>(Door(L), TCI_DOOR, [](CTCDoor *door) { door->Close(); });
  return Applied(L);
}

int Take(lua_State *L) {
  CThing *thing = Self(L);
  Hero(L);
  if (!ThingActions::CanTake(thing))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  ThingActions::AddToInventory(thing);
  return Applied(L);
}

int Delete(lua_State *L) {
  CThing *thing = Self(L);
  if (!CanDelete(thing))
    Fail(L, "unavailable", "api_cant_delete", "this object can't be deleted");
  DeleteThing(thing, LuaThing::DefName(thing));
  return Applied(L);
}

CThing *Readable(lua_State *L) {
  CThing *thing = Self(L);
  if (!ReadableText::Is(thing))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  return thing;
}

int Text(lua_State *L) { return PushText(L, ReadableText::Shown(ReadableText::Tag(Readable(L)))); }
int SetText(lua_State *L) {
  const std::string text = String(L, 2, "text");
  if (text.empty())
    Fail(L, "bad_value", "api_need_text", "a text is needed here");
  WorldActions::QueueOnThing(Readable(L), [text](CWorld *, CThing *thing) { ReadableText::Set(thing, text); });
  return Applied(L);
}
int RestoreText(lua_State *L) {
  WorldActions::QueueOnThing(Readable(L), [](CWorld *, CThing *thing) { ReadableText::Restore(thing); });
  return Applied(L);
}

int HasContainer(lua_State *L) { return PushBool(L, ContainerActions::List(Self(L)) != nullptr); }
int HasLight(lua_State *L) { return PushBool(L, Self(L)->HasTC(TCI_LIGHT)); }
int HasHands(lua_State *L) { return PushBool(L, Self(L)->HasTC(TCI_CARRYING)); }

// ---- the contents of a container

ContainerList *Contents(lua_State *L) {
  ContainerList *list = ContainerActions::List(Self(L));
  if (!list || ContainerCount(*list) < 0)
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  return list;
}

CTCChest *Chest(lua_State *L) {
  CThing *thing = Self(L);
  Contents(L);
  if (!ContainerActions::IsChest(thing))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  return (CTCChest *)thing->GetTC(TCI_CONTAINER);
}

int IsChest(lua_State *L) {
  Contents(L);
  return PushBool(L, ContainerActions::IsChest(Self(L)));
}

int ChestOpen(lua_State *L) { return PushBool(L, Chest(L)->IsOpen()); }
int SetChestOpen(lua_State *L) {
  const bool open = Boolean(L, 2, "open");
  Chest(L);
  QueueOnTC<CTCChest>(Self(L), TCI_CONTAINER, [open](CTCChest *chest) {
    if (open)
      chest->Open();
    else
      chest->Close();
  });
  return Applied(L);
}

int *Gold(lua_State *L) {
  unsigned char *gold = Component<unsigned char>(L, Self(L), TCI_GOLD);
  // CTCGold::GetGold, it picks the amount from the definition the first time
  CallMethodAndReturn<int, 0x7CBDC0, unsigned char *>(gold);
  return reinterpret_cast<int *>(gold + 0xc);
}

int ChestGold(lua_State *L) { return PushInt(L, *Gold(L)); }
int SetChestGold(lua_State *L) {
  const int amount = Amount(L, 2, "gold", InputLimits::maxGold);
  *Gold(L) = amount;
  return 0;
}

int ListItems(lua_State *L) {
  const ContainerList *list = Contents(L);
  const int count = ContainerCount(*list);
  lua_createtable(L, count, 0);
  for (int i = 0; i < count; i++) {
    const int def = list->begin[i].def;
    lua_createtable(L, 0, 2);
    PushText(L, ContainerActions::DefinitionName(def));
    lua_setfield(L, -2, "definition");
    PushText(L, ContainerActions::ItemName(def));
    lua_setfield(L, -2, "name");
    lua_rawseti(L, -2, i + 1);
  }
  return 1;
}

int AddItem(lua_State *L) {
  const std::string name = String(L, 2, "definition");
  Contents(L);
  const int def = DefIndex(name.c_str());
  if (def <= 0 || !ContainerActions::CanHold(name))
    Unknown(L, name);
  ContainerActions::Add(Self(L), def);
  return Applied(L);
}

int RemoveItem(lua_State *L) {
  const std::string name = String(L, 2, "definition");
  const ContainerList *list = Contents(L);
  for (int i = 0; i < ContainerCount(*list); i++) {
    const int def = list->begin[i].def;
    if (_stricmp(ContainerActions::DefinitionName(def).c_str(), name.c_str()) == 0) {
      ContainerActions::Remove(Self(L), i, def);
      return Applied(L);
    }
  }
  return Unknown(L, name);
}

CThing *KeyChest(lua_State *L) {
  Chest(L);
  CThing *chest = Self(L);
  if (ChestKeys::Original(chest) <= 0)
    Fail(L, "unavailable", "api_no_keys", "this chest needs no keys");
  return chest;
}

int Keys(lua_State *L) {
  CThing *chest = KeyChest(L);
  const int own = ChestKeys::Own(chest), kind = ChestKeys::OfKind(chest);
  return PushInt(L, own >= 0 ? own : kind >= 0 ? kind : ChestKeys::Original(chest));
}
int SetKeys(lua_State *L) {
  const int keys = Amount(L, 2, "keys", 99);
  ChestKeys::SetOwn(KeyChest(L), keys);
  return 0;
}
int ResetKeys(lua_State *L) {
  ChestKeys::SetOwn(KeyChest(L), -1);
  return 0;
}

int KindKeys(lua_State *L) {
  CThing *chest = KeyChest(L);
  const int kind = ChestKeys::OfKind(chest);
  return PushInt(L, kind >= 0 ? kind : ChestKeys::Original(chest));
}
int SetKindKeys(lua_State *L) {
  const int keys = Amount(L, 2, "kind_keys", 99);
  ChestKeys::SetKind(KeyChest(L), keys);
  return 0;
}
int ResetKindKeys(lua_State *L) {
  ChestKeys::SetKind(KeyChest(L), -1);
  return 0;
}

// ---- company, name and group

int Guard(lua_State *L) { return PushBool(L, Bodyguards::Is(Self(L))); }
int SetGuard(lua_State *L) {
  const bool on = Boolean(L, 2, "bodyguard");
  CThing *creature = Self(L);
  if (!Bodyguards::Can(creature))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  WorldActions::QueueOnThing(creature, [on](CWorld *, CThing *creature) {
    if (on)
      Bodyguards::Add(creature);
    else
      Bodyguards::Dismiss(creature);
  });
  return Applied(L);
}

int Stop(lua_State *L) {
  WorldActions::QueueOnThing(Self(L), [](CWorld *, CThing *creature) {
    creature->FinishCurrentAction();
    creature->ClearQueuedActions();
  });
  return Applied(L);
}

CThing *Named(lua_State *L) {
  CThing *creature = Npc(L);
  if (!NpcNames::Supported())
    Unavailable(L);
  return creature;
}

int NameShown(lua_State *L) { return PushBool(L, !NpcNames::Hidden(Named(L))); }
int SetNameShown(lua_State *L) {
  const bool shown = Boolean(L, 2, "name_shown");
  CThing *creature = Named(L);
  NpcNames::Set(creature, !shown, NpcNames::Own(creature));
  return 0;
}

int OwnName(lua_State *L) { return PushText(L, NpcNames::Own(Named(L))); }
int SetOwnName(lua_State *L) {
  const std::string name = String(L, 2, "own_name");
  CThing *creature = Named(L);
  NpcNames::Set(creature, NpcNames::Hidden(creature), name);
  return 0;
}
int ResetName(lua_State *L) {
  NpcNames::Reset(Named(L));
  return 0;
}

int HideNames(lua_State *L) { return PushBool(L, NpcNames::HideAll()); }
int SetHideNames(lua_State *L) {
  if (!NpcNames::Supported())
    Unavailable(L);
  NpcNames::SetHideAll(Boolean(L, 2, "npc_names_hidden"));
  return 0;
}

int MarkOpen(lua_State *L) { return PushBool(L, SettingsMgr->bMarkSelected); }
int SetMarkOpen(lua_State *L) {
  SettingsMgr->bMarkSelected = Boolean(L, 2, "mark_open_cards");
  SettingsMgr->SaveMarkSelected();
  return 0;
}

int JoinedGroup(lua_State *L) {
  const int id = NpcGroups::GroupOf(Npc(L));
  for (const NpcGroupRule::Group &group : NpcGroups::List()) {
    if (group.id == id)
      return PushText(L, group.name);
  }
  return PushText(L, "none");
}
int SetJoinedGroup(lua_State *L) {
  CThing *creature = Npc(L);
  // a group of the set is as good as its name
  if (const Object *object = Test(L, 2)) {
    if (object->set && object->set->items == "npc_groups") {
      const std::vector<NpcGroupRule::Group> groups = NpcGroups::List();
      if (object->item < static_cast<int>(groups.size()))
        NpcGroups::Assign(creature, groups[object->item].id);
      return 0;
    }
  }
  const int chosen = ItemArg(L, 2, "npc_group_choices");
  NpcGroups::Assign(creature, chosen ? NpcGroups::List()[chosen - 1].id : 0);
  return 0;
}

NpcGroupRule::Group Group(lua_State *L) {
  const Object &self = *Test(L, 1);
  const std::vector<NpcGroupRule::Group> groups = NpcGroups::List();
  if (self.item < 0 || self.item >= static_cast<int>(groups.size()))
    Fail(L, "gone", "api_gone", "this object is gone");
  return groups[self.item];
}

int Title(lua_State *L) { return PushText(L, Group(L).name); }
int SetTitle(lua_State *L) {
  const std::string title = String(L, 2, "title");
  if (!NpcGroups::Rename(Group(L).id, title))
    Fail(L, "bad_value", "api_group_name", "the name is empty or taken");
  return 0;
}

int GroupXp(lua_State *L) { return PushInt(L, Group(L).xp); }
int SetGroupXp(lua_State *L) {
  const int xp = Integer(L, 2, "xp");
  if (xp < -1 || xp > 1000000)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "xp");
  if (!DeathExperience::Supported())
    Unavailable(L);
  NpcGroups::SetXp(Group(L).id, xp);
  return 0;
}

int GroupNameShown(lua_State *L) { return PushBool(L, !Group(L).hideName); }
int SetGroupNameShown(lua_State *L) {
  const bool shown = Boolean(L, 2, "name_shown");
  NpcGroups::SetHideName(Group(L).id, !shown);
  return 0;
}

int GroupOwnName(lua_State *L) { return PushText(L, Group(L).ownName); }
int SetGroupOwnName(lua_State *L) {
  const std::string name = String(L, 2, "own_name");
  NpcGroups::SetOwnName(Group(L).id, name);
  return 0;
}

int RemoveGroup(lua_State *L) {
  NpcGroups::Remove(Group(L).id);
  return 0;
}

int CreateGroup(lua_State *L) {
  const std::string name = String(L, 2, "name");
  const int id = NpcGroups::Create(name);
  if (!id)
    Fail(L, "bad_value", "api_group_name", "the name is empty or taken");
  const std::vector<NpcGroupRule::Group> groups = NpcGroups::List();
  for (size_t i = 0; i < groups.size(); i++) {
    if (groups[i].id == id) {
      PushItem(L, "groups", static_cast<int>(i));
      return 1;
    }
  }
  return 0;
}

// ---- experience for the kill

CThing *Mortal(lua_State *L) {
  CThing *creature = Npc(L);
  if (!DeathExperience::Supported())
    Unavailable(L);
  return creature;
}

int DeathXp(lua_State *L) { return PushInt(L, DeathExperience::Amount(Mortal(L))); }
int SetDeathXp(lua_State *L) {
  const int amount = Amount(L, 2, "death_xp", 1000000);
  DeathExperience::Set(Mortal(L), amount);
  return 0;
}
int ResetDeathXp(lua_State *L) {
  DeathExperience::Reset(Mortal(L));
  return 0;
}

int KindXp(lua_State *L) {
  CThing *creature = Mortal(L);
  const int chosen = DeathExperience::KindOverride(creature);
  return PushInt(L, chosen >= 0 ? chosen : DeathExperience::KindAmount(creature));
}
int SetKindXp(lua_State *L) {
  const int amount = Amount(L, 2, "kind_death_xp", 1000000);
  CThing *creature = Mortal(L);
  DeathExperience::SetKindOverride(creature, amount);
  DeathExperience::SaveKindOverride(creature);
  return 0;
}
int ResetKindXp(lua_State *L) {
  CThing *creature = Mortal(L);
  DeathExperience::SetKindOverride(creature, -1);
  DeathExperience::SaveKindOverride(creature);
  return 0;
}

// ---- behaviour

std::string FactionId(int i) { return IdOf(szFactions[i], "FACTION_"); }
std::string BrainId(int i) { return IdOf(szBrainNames[i], "BRAIN_"); }
std::string StyleId(int i) { return IdOf(szAttackStyleNames[i], ""); }

int Faction(lua_State *L) {
  const int faction = ThingActions::FactionOf(Self(L));
  return PushText(L, faction < 0 ? std::string() : FactionId(faction));
}
int SetFaction(lua_State *L) {
  const int faction = ItemArg(L, 2, "factions");
  CThing *creature = Self(L);
  Component<CTCEnemy>(L, creature, TCI_ENEMY);
  ThingActions::ChangeFaction(creature, faction);
  return Applied(L);
}

int Brain(lua_State *L) {
  const std::string brain = CreatureBrain(Self(L));
  for (int i = 0; i < IM_ARRAYSIZE(szBrainNames); i++) {
    if (brain == szBrainNames[i])
      return PushText(L, BrainId(i));
  }
  return PushText(L, brain);
}
int SetBrainName(lua_State *L) {
  // any other definition would crash the creature
  const int brain = ItemArg(L, 2, "brains");
  ThingActions::ChangeBrain(Self(L), szBrainNames[brain]);
  return Applied(L);
}

int Style(lua_State *L) {
  const std::string style = ThingActions::CombatStyle(Self(L));
  for (int i = 0; i < IM_ARRAYSIZE(szAttackStyleNames); i++) {
    if (style == szAttackStyleNames[i])
      return PushText(L, StyleId(i));
  }
  return PushText(L, style);
}
int SetStyle(lua_State *L) {
  const int style = ItemArg(L, 2, "combat_styles");
  const std::string name = szAttackStyleNames[style];
  if (name.find("ATTACK_STYLE") == std::string::npos && name.find("COMBAT_TYPE") == std::string::npos)
    Fail(L, "bad_value", "api_no_option", "'%1' has no option '%2'", "combat_style", StyleId(style));
  CThing *creature = Self(L);
  Component<CTCCombat>(L, creature, TCI_COMBAT);
  ThingActions::ChangeCombatStyle(creature, name);
  return Applied(L);
}

// 0 leaves it to the game, the attitudes follow
std::string AttitudeId(int i) { return i == 0 ? "game" : IdOf(ThingActions::AttitudeKey(i), "att_"); }

CThing *Thinker(lua_State *L) {
  CThing *creature = Npc(L);
  if (!HeroOpinion::Has(creature))
    Fail(L, "unavailable", "api_no_opinion", "this creature has no opinion of the hero");
  return creature;
}

int FixedAttitude(lua_State *L) {
  const int fixed = HeroOpinion::Fixed(Thinker(L));
  return PushText(L, AttitudeId(fixed >= 0 && fixed <= 12 ? fixed : 0));
}
int SetFixedAttitude(lua_State *L) {
  const int attitude = ItemArg(L, 2, "attitudes");
  WorldActions::QueueOnThing(Thinker(L),
                             [attitude](CWorld *, CThing *creature) { HeroOpinion::Fix(creature, attitude); });
  return Applied(L);
}

int SetOpinion(lua_State *L) {
  const int kind = Integer(L, 2, "kind");
  if (kind < 0 || kind >= OPINION_LAST)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "kind");
  const float value = Range(L, 3, "value", -1.0f, 1.0f);
  WorldActions::QueueOnThing(Thinker(L), [kind, value](CWorld *, CThing *creature) {
    HeroOpinion::SetValue(creature, kind, value);
  });
  return Applied(L);
}

int ForgetHero(lua_State *L) {
  WorldActions::QueueOnThing(Thinker(L), [](CWorld *, CThing *creature) { HeroOpinion::Forget(creature); });
  return Applied(L);
}

std::string DeedId(int i) { return IdOf(ThingActions::DeedKey(i), "deed_"); }

int HeroDeed(lua_State *L) {
  const int deed = ItemArg(L, 2, "deeds");
  CThing *creature = Npc(L);
  Hero(L);
  ThingActions::DoDeed(creature, deed);
  return Applied(L);
}

int Deeds(lua_State *L) {
  lua_createtable(L, ThingActions::DeedCount(), 0);
  for (int i = 0; i < ThingActions::DeedCount(); i++) {
    PushText(L, DeedId(i));
    lua_rawseti(L, -2, i + 1);
  }
  return 1;
}

CThing *ModeUser(lua_State *L) {
  CThing *creature = Self(L);
  Component<CTCCreatureModeManager>(L, creature, TCI_ENTITY_MODE_MANAGER);
  return creature;
}

int ChangeMode(lua_State *L, bool add) {
  const NCreatureMode::EMode mode = static_cast<NCreatureMode::EMode>(ItemArg(L, 2, "creature_modes"));
  QueueOnTC<CTCCreatureModeManager>(ModeUser(L), TCI_ENTITY_MODE_MANAGER,
                                    [mode, add](CTCCreatureModeManager *modes) {
                                      if (add)
                                        modes->AddMode(mode);
                                      else
                                        modes->RemoveMode(mode);
                                    });
  return Applied(L);
}
int AddMode(lua_State *L) { return ChangeMode(L, true); }
int RemoveMode(lua_State *L) { return ChangeMode(L, false); }
int ResetModes(lua_State *L) {
  ThingActions::ResetModes(ModeUser(L));
  return Applied(L);
}

// ---- what the creature holds

// 0 is an empty hand, the choices of the card follow
std::string HoldId(int i) { return i == 0 ? "none" : IdOf(ThingActions::ChoiceName(i - 1), "OBJECT_"); }

int Held(lua_State *L, int hand) {
  CThing *creature = Self(L);
  Component<CTCCarrying>(L, creature, TCI_CARRYING);
  const int choice = ThingActions::HeldChoice(creature, hand);
  if (choice >= 0)
    return PushText(L, HoldId(choice + 1));
  return PushText(L, ThingActions::Held(creature, hand).empty() ? "none" : "other");
}

int SetHeld(lua_State *L, int hand) {
  const int chosen = ItemArg(L, 2, "hold_choices");
  CThing *creature = Self(L);
  Component<CTCCarrying>(L, creature, TCI_CARRYING);
  if (!chosen) {
    ThingActions::Empty(creature, hand);
  } else {
    if (hand > 1 && !ThingActions::ChoiceIsWeapon(chosen - 1))
      Fail(L, "bad_value", "api_hand_only", "this item only goes into a hand");
    ThingActions::Hold(creature, hand, chosen - 1);
  }
  return Applied(L);
}

#define HAND(name, hand)                                                                                               \
  int Get##name(lua_State *L) { return Held(L, hand); }                                                                \
  int Set##name(lua_State *L) { return SetHeld(L, hand); }

HAND(Right, 0)
HAND(Left, 1)
HAND(Back1, 2)
HAND(Back2, 3)

#undef HAND

int HoldBoth(lua_State *L) {
  const int chosen = ItemArg(L, 2, "hold_choices");
  CThing *creature = Self(L);
  Component<CTCCarrying>(L, creature, TCI_CARRYING);
  if (!chosen || !ThingActions::ChoiceIsWeapon(chosen - 1))
    Fail(L, "bad_value", "api_hand_only", "this item only goes into a hand");
  ThingActions::Hold(creature, ThingActions::bothHands, chosen - 1);
  return Applied(L);
}

CThing *Fighter(lua_State *L) {
  CThing *creature = Npc(L);
  if (!NpcWeapons::Available())
    Unavailable(L);
  return creature;
}

int FightWith(lua_State *L) {
  const int chosen = ItemArg(L, 2, "hold_choices");
  CThing *creature = Fighter(L);
  if (!chosen || !ThingActions::CanFightWith(creature, chosen - 1))
    Fail(L, "bad_value", "api_cant_fight", "this creature can't fight with that");
  ThingActions::FightWith(creature, chosen - 1);
  return Applied(L);
}

int OwnWeapons(lua_State *L) {
  NpcWeapons::Reset(Fighter(L));
  return 0;
}

// ---- marriage

int Marriageable(lua_State *L) { return PushBool(L, Npc(L)->HasTC(TCI_WIFE)); }

int MakeMarriageable(lua_State *L) {
  ThingActions::MakeMarryable(Npc(L));
  return Applied(L);
}

CThing *Spouse(lua_State *L) {
  CThing *creature = Npc(L);
  Component<CTCWife>(L, creature, TCI_WIFE);
  return creature;
}

int Marry(lua_State *L) {
  ThingActions::Marry(Spouse(L));
  return Applied(L);
}
int Divorce(lua_State *L) {
  QueueOnTC<CTCWife>(Spouse(L), TCI_WIFE, [](CTCWife *wife) { wife->Divorce(); });
  return Applied(L);
}
int HaveSex(lua_State *L) {
  CThing *creature = Spouse(L);
  if (creature->IsChild())
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  QueueOnTC<CTCWife>(creature, TCI_WIFE, [](CTCWife *wife) { wife->HaveSex(); });
  return Applied(L);
}

WifeDowry::Group Dowry(lua_State *L) {
  WifeDowry::Group group;
  if (!WifeDowry::Find(Npc(L), group))
    Fail(L, "unavailable", "api_no_dowry", "this character brings no dowry");
  return group;
}

int GroupSum(lua_State *L) { return PushInt(L, Dowry(L).sum); }
int SetGroupSum(lua_State *L) {
  const int sum = Amount(L, 2, "dowry", InputLimits::maxGold);
  WifeDowry::Set(Dowry(L), sum);
  return 0;
}
int ResetGroupSum(lua_State *L) {
  WifeDowry::Set(Dowry(L), -1);
  return 0;
}
int GameSum(lua_State *L) { return PushInt(L, Dowry(L).original); }

WifeDowry::Group OwnGroup(lua_State *L) {
  const WifeDowry::Group group = Dowry(L);
  if (!group.uid)
    Fail(L, "unavailable", "api_no_dowry", "this character brings no dowry");
  return group;
}

// what the hero gets from this one
int OwnDowry(lua_State *L) {
  const WifeDowry::Group group = OwnGroup(L);
  return PushInt(L, WifeDowryRule::Paid(group.sum, group.own, WifeDowry::GroupSum));
}
int SetOwnDowry(lua_State *L) {
  const int sum = Amount(L, 2, "own_dowry", InputLimits::maxGold);
  WifeDowry::SetOwn(OwnGroup(L), {WifeDowryRule::Choice::Sum, sum});
  return 0;
}
int ResetOwnDowry(lua_State *L) {
  WifeDowry::SetOwn(OwnGroup(L), {WifeDowryRule::Choice::None, 0});
  return 0;
}
int TakeDowryOf(lua_State *L) {
  const int number = Integer(L, 2, "group");
  const WifeDowry::Group group = OwnGroup(L);
  if (WifeDowryRule::GameSum(number) < 0 || number == group.number)
    Fail(L, "bad_value", "api_no_option", "'%1' has no option '%2'", "take_dowry_of", std::to_string(number));
  WifeDowry::SetOwn(group, {WifeDowryRule::Choice::OtherGroup, number});
  return 0;
}

// ---- looks: the game has no getters, what was set is answered

std::map<unsigned long long, ThingActions::Look> looks;

struct Lamp {
  float inner = 1.0f, outer = 10.0f;
  float color[3] = {1, 1, 1};
};
std::map<unsigned long long, Lamp> lamps;

CThing *Drawn(lua_State *L) {
  CThing *thing = Self(L);
  Component<CTCGraphicAppearance>(L, thing, TCI_GRAPHIC_APPEARANCE_NEW);
  return thing;
}

int Apply(lua_State *L, CThing *thing, int part) {
  ThingActions::ApplyLook(thing, looks[Uid(thing)], part);
  return Applied(L);
}

int Size(lua_State *L) {
  lua_pushnumber(L, looks[Uid(Drawn(L))].scale);
  return 1;
}
int SetSize(lua_State *L) {
  const float size = Range(L, 2, "size", 0.3f, 2.5f);
  CThing *thing = Drawn(L);
  looks[Uid(thing)].scale = size;
  return Apply(L, thing, ThingActions::lookScale);
}

int Opacity(lua_State *L) {
  lua_pushnumber(L, looks[Uid(Drawn(L))].alpha / 255.0);
  return 1;
}
int SetOpacity(lua_State *L) {
  const float opacity = Range(L, 2, "opacity", 0.0f, 1.0f);
  CThing *thing = Drawn(L);
  looks[Uid(thing)].alpha = static_cast<int>(opacity * 255.0f + 0.5f);
  return Apply(L, thing, ThingActions::lookAlpha);
}

int Tint(lua_State *L) { return PushColor(L, looks[Uid(Drawn(L))].colour); }
int SetTint(lua_State *L) {
  float color[3];
  Vector(L, 2, "tint", color);
  CThing *thing = Drawn(L);
  std::copy(color, color + 3, looks[Uid(thing)].colour);
  return Apply(L, thing, ThingActions::lookColour);
}

int ClearGlow(lua_State *L, CThing *thing) {
  QueueOnTC<CTCGraphicAppearance>(thing, TCI_GRAPHIC_APPEARANCE_NEW,
                                  [](CTCGraphicAppearance *ga) { ga->ClearHighlighted(ga); });
  return Applied(L);
}

int Glow(lua_State *L) { return PushBool(L, looks[Uid(Drawn(L))].highlight); }
int SetGlow(lua_State *L) {
  const bool glow = Boolean(L, 2, "glow");
  CThing *thing = Drawn(L);
  looks[Uid(thing)].highlight = glow;
  return glow ? Apply(L, thing, ThingActions::lookHighlight) : ClearGlow(L, thing);
}

int GlowColor(lua_State *L) { return PushColor(L, looks[Uid(Drawn(L))].highlightColour); }
int SetGlowColor(lua_State *L) {
  float color[3];
  Vector(L, 2, "glow_color", color);
  CThing *thing = Drawn(L);
  ThingActions::Look &look = looks[Uid(thing)];
  std::copy(color, color + 3, look.highlightColour);
  return look.highlight ? Apply(L, thing, ThingActions::lookHighlight) : 0;
}

// the menu has a card of its own for creatures, told by the definition
bool IsCreatureCard(CThing *thing) { return TranslationOf(crt_dir, LuaThing::DefName(thing)) != nullptr; }

// the hero has body.model for this
unsigned int Own(lua_State *L) {
  CThing *thing = Npc(L);
  const unsigned int model =
      IsCreatureCard(thing) ? CharacterAppearance::BodyModel(thing) : CharacterAppearance::ItemModel(thing);
  if (!model)
    Unavailable(L);
  return model;
}

int ShownModel(lua_State *L) {
  const unsigned int own = Own(L);
  const unsigned int preview = CharacterAppearance::PreviewModel(Self(L));
  return PushInt(L, preview ? preview : own);
}

int RequestModel(lua_State *L, unsigned int model, lua_CFunction again) {
  CThing *thing = Self(L);
  const bool asked = IsCreatureCard(thing) ? CharacterAppearance::RequestModel(thing, model, false, model != 0)
                                         : CharacterAppearance::RequestItemModel(thing, model, model != 0);
  return asked ? 0 : Busy(L, again);
}

int SetModel(lua_State *L) {
  const int model = Amount(L, 2, "model", 1000000);
  Own(L);
  return RequestModel(L, static_cast<unsigned int>(model), SetModel);
}
int ResetModel(lua_State *L) {
  Own(L);
  return RequestModel(L, 0, ResetModel);
}

int Eyes(lua_State *L) {
  return PushText(L, EyesId(CharacterAppearance::EyeModel(Self(L))));
}
int SetEyes(lua_State *L) {
  const unsigned int mesh = EyesMesh(ItemArg(L, 2, "eyes"));
  CThing *thing = Self(L);
  if (!CharacterAppearance::RequestEyes(thing, mesh, thing == Game::Hero()))
    return Busy(L, SetEyes);
  return 0;
}

// the slots of FindWeaponLook, in its order
const char *const slots[] = {"back1", "back2", "right", "left", "both"};

WeaponLook Weapon(lua_State *L) {
  const std::string name = String(L, 2, "slot");
  CThing *holder = Self(L);
  for (int i = 0; i < 5; i++) {
    if (name != slots[i])
      continue;
    WeaponLook look;
    if (holder == Game::Hero() || !FindWeaponLook(holder, false, i, look))
      Fail(L, "unavailable", "api_no_weapon_model", "no weapon whose model can be changed there");
    return look;
  }
  Fail(L, "bad_value", "api_no_option", "'%1' has no option '%2'", "slot", name);
  return WeaponLook();
}

int WeaponModels(lua_State *L) {
  const WeaponLook look = Weapon(L);
  lua_createtable(L, 0, 0);
  lua_Integer count = 0;
  for (auto model = look.group.begin; model != look.group.end; ++model) {
    lua_createtable(L, 0, 2);
    PushInt(L, model->id);
    lua_setfield(L, -2, "model");
    PushText(L, WeaponModelName(*model));
    lua_setfield(L, -2, "name");
    lua_rawseti(L, -2, ++count);
  }
  return 1;
}

int SetWeaponModel(lua_State *L) {
  const WeaponLook look = Weapon(L);
  const int model = Amount(L, 3, "model", 1000000);
  if (model) {
    bool known = false;
    for (auto each = look.group.begin; each != look.group.end; ++each)
      known = known || static_cast<int>(each->id) == model;
    if (!known)
      Unknown(L, std::to_string(model));
  }
  const unsigned int wanted = static_cast<unsigned int>(model);
  if (!CharacterAppearance::RequestItemModel(look.weapon, wanted == look.source ? 0 : wanted,
                                             wanted && !look.ownName.empty()))
    return Busy(L, SetWeaponModel);
  return 0;
}

// ---- the light of a thing

CTCLight *Light(lua_State *L) { return Component<CTCLight>(L, Self(L), TCI_LIGHT); }

int LightOn(lua_State *L) { return PushBool(L, Light(L)->m_bActive); }
int SetLightOn(lua_State *L) {
  const bool on = Boolean(L, 2, "on");
  Light(L);
  QueueOnTC<CTCLight>(Self(L), TCI_LIGHT, [on](CTCLight *light) {
    light->m_bActive = on;
    light->SetOverridden(1);
    light->SetActive(on);
  });
  return Applied(L);
}

Lamp &LampOf(lua_State *L) {
  Light(L);
  return lamps[Uid(Self(L))];
}

int Inner(lua_State *L) {
  lua_pushnumber(L, LampOf(L).inner);
  return 1;
}
int SetInner(lua_State *L) {
  const float radius = Range(L, 2, "inner", 0.0f, 20.0f);
  LampOf(L).inner = radius;
  QueueOnTC<CTCLight>(Self(L), TCI_LIGHT, [radius](CTCLight *light) { light->SetInnerRadius(radius); });
  return Applied(L);
}

int Outer(lua_State *L) {
  lua_pushnumber(L, LampOf(L).outer);
  return 1;
}
int SetOuter(lua_State *L) {
  const float radius = Range(L, 2, "outer", 0.0f, 50.0f);
  LampOf(L).outer = radius;
  QueueOnTC<CTCLight>(Self(L), TCI_LIGHT, [radius](CTCLight *light) { light->SetOuterRadius(radius); });
  return Applied(L);
}

int LightColor(lua_State *L) { return PushColor(L, LampOf(L).color); }
int SetLightColor(lua_State *L) {
  float color[3];
  Vector(L, 2, "color", color);
  std::copy(color, color + 3, LampOf(L).color);
  CRGBAFloat value = {color[0], color[1], color[2], 1.0f};
  QueueOnTC<CTCLight>(Self(L), TCI_LIGHT,
                      [value](CTCLight *light) mutable { light->SetColour(&value.GetUINTColor()); });
  return Applied(L);
}

void RegisterSources() {
  Items groups;
  groups.count = [](int) { return static_cast<int>(NpcGroups::List().size()); };
  groups.id = [](int, int i) { return NpcGroups::List()[i].name; };
  groups.name = groups.id;
  Source("npc_groups", groups);

  Items groupChoices;
  groupChoices.count = [](int) { return static_cast<int>(NpcGroups::List().size()) + 1; };
  groupChoices.id = [](int, int i) { return i ? NpcGroups::List()[i - 1].name : std::string("none"); };
  groupChoices.name = groupChoices.id;
  Source("npc_group_choices", groupChoices);

  Items factions;
  factions.count = [](int) { return static_cast<int>(IM_ARRAYSIZE(szFactions)); };
  factions.id = [](int, int i) { return FactionId(i); };
  factions.name = [](int, int i) { return ListName(factions_dir, szFactions[i]); };
  factions.definition = [](int, int i) { return std::string(szFactions[i]); };
  Source("factions", factions);

  Items brains;
  brains.count = [](int) { return static_cast<int>(IM_ARRAYSIZE(szBrainNames)); };
  brains.id = [](int, int i) { return BrainId(i); };
  brains.name = [](int, int i) { return ListName(brain_dir, szBrainNames[i]); };
  brains.definition = [](int, int i) { return std::string(szBrainNames[i]); };
  Source("brains", brains);

  Items styles;
  styles.count = [](int) { return static_cast<int>(IM_ARRAYSIZE(szAttackStyleNames)); };
  styles.id = [](int, int i) { return StyleId(i); };
  styles.name = [](int, int i) { return ListName(attack_dir, szAttackStyleNames[i]); };
  styles.definition = [](int, int i) { return std::string(szAttackStyleNames[i]); };
  Source("combat_styles", styles);

  Items attitudes;
  attitudes.count = [](int) { return 13; };
  attitudes.id = [](int, int i) { return AttitudeId(i); };
  attitudes.name = [](int, int i) { return i ? ThingActions::AttitudeName(i) : AttitudeId(0); };
  Source("attitudes", attitudes);

  Items deeds;
  deeds.count = [](int) { return ThingActions::DeedCount(); };
  deeds.id = [](int, int i) { return DeedId(i); };
  deeds.name = [](int, int i) { return ThingActions::DeedName(i); };
  Source("deeds", deeds);

  Items modes;
  modes.count = [](int) { return static_cast<int>(IM_ARRAYSIZE(szCreatureModeNames)); };
  modes.id = [](int, int i) { return IdOf(szCreatureModeNames[i], "CREATURE_MODE_"); };
  modes.name = [](int, int i) {
    const std::string *name = TranslationOf(creature_modes_dir, std::to_string(i));
    return name ? *name : std::string(szCreatureModeNames[i]);
  };
  modes.definition = [](int, int i) { return std::string(szCreatureModeNames[i]); };
  Source("creature_modes", modes);

  Items hold;
  hold.count = [](int) { return static_cast<int>(ThingActions::HoldChoices().size()) + 1; };
  hold.id = [](int, int i) { return HoldId(i); };
  hold.name = [](int, int i) { return i ? ThingActions::HoldChoices()[i - 1] : HoldId(0); };
  hold.definition = [](int, int i) { return std::string(i ? ThingActions::ChoiceName(i - 1) : ""); };
  Source("hold_choices", hold);
}

} // namespace

void RegisterCards() {
  RegisterSources();
  Bind("thing_hidden", {Hidden, SetHidden});
  Bind("thing_physics", {PhysicsOn, SetPhysics});
  Bind("thing_facing", {Facing, SetFacing});
  Bind("thing_up", {UpDirection, SetUpDirection});
  Bind("thing_open_door", {nullptr, nullptr, OpenDoor});
  Bind("thing_close_door", {nullptr, nullptr, CloseDoor});
  Bind("thing_take", {nullptr, nullptr, Take});
  Bind("thing_delete", {nullptr, nullptr, Delete});
  Bind("thing_text", {Text, SetText, nullptr, RestoreText});
  Bind("thing_container", {HasContainer});
  Bind("thing_light", {HasLight});

  Bind("container_chest", {IsChest});
  Bind("container_open", {ChestOpen, SetChestOpen});
  Bind("container_gold", {ChestGold, SetChestGold});
  Bind("container_items", {nullptr, nullptr, ListItems});
  Bind("container_add", {nullptr, nullptr, AddItem});
  Bind("container_remove", {nullptr, nullptr, RemoveItem});
  Bind("container_keys", {Keys, SetKeys, nullptr, ResetKeys});
  Bind("container_kind_keys", {KindKeys, SetKindKeys, nullptr, ResetKindKeys});

  Bind("creature_bodyguard", {Guard, SetGuard});
  Bind("creature_stop", {nullptr, nullptr, Stop});
  Bind("creature_name_shown", {NameShown, SetNameShown});
  Bind("creature_own_name", {OwnName, SetOwnName, nullptr, ResetName});
  Bind("creature_group", {JoinedGroup, SetJoinedGroup});
  Bind("world_hide_names", {HideNames, SetHideNames});
  Bind("menu_mark_open", {MarkOpen, SetMarkOpen});
  Bind("group_title", {Title, SetTitle});
  Bind("group_xp", {GroupXp, SetGroupXp});
  Bind("group_name_shown", {GroupNameShown, SetGroupNameShown});
  Bind("group_own_name", {GroupOwnName, SetGroupOwnName});
  Bind("group_remove", {nullptr, nullptr, RemoveGroup});
  Bind("groups_create", {nullptr, nullptr, CreateGroup});

  Bind("creature_death_xp", {DeathXp, SetDeathXp, nullptr, ResetDeathXp});
  Bind("creature_kind_xp", {KindXp, SetKindXp, nullptr, ResetKindXp});
  Bind("creature_faction", {Faction, SetFaction});
  Bind("creature_brain", {Brain, SetBrainName});
  Bind("creature_style", {Style, SetStyle});
  Bind("creature_fixed_attitude", {FixedAttitude, SetFixedAttitude});
  Bind("creature_set_opinion", {nullptr, nullptr, SetOpinion});
  Bind("creature_forget_hero", {nullptr, nullptr, ForgetHero});
  Bind("creature_hero_deed", {nullptr, nullptr, HeroDeed});
  Bind("creature_deeds", {nullptr, nullptr, Deeds});
  Bind("creature_add_mode", {nullptr, nullptr, AddMode});
  Bind("creature_remove_mode", {nullptr, nullptr, RemoveMode});
  Bind("creature_reset_modes", {nullptr, nullptr, ResetModes});
  Bind("creature_fight_with", {nullptr, nullptr, FightWith});
  Bind("creature_own_weapons", {nullptr, nullptr, OwnWeapons});
  Bind("creature_hands", {HasHands});
  Bind("hands_right", {GetRight, SetRight});
  Bind("hands_left", {GetLeft, SetLeft});
  Bind("hands_back1", {GetBack1, SetBack1});
  Bind("hands_back2", {GetBack2, SetBack2});
  Bind("hands_both", {nullptr, nullptr, HoldBoth});

  Bind("marriage_marriageable", {Marriageable});
  Bind("marriage_make", {nullptr, nullptr, MakeMarriageable});
  Bind("marriage_marry", {nullptr, nullptr, Marry});
  Bind("marriage_divorce", {nullptr, nullptr, Divorce});
  Bind("marriage_sex", {nullptr, nullptr, HaveSex});
  Bind("marriage_dowry", {GroupSum, SetGroupSum, nullptr, ResetGroupSum});
  Bind("marriage_game_dowry", {GameSum});
  Bind("marriage_own_dowry", {OwnDowry, SetOwnDowry, nullptr, ResetOwnDowry});
  Bind("marriage_dowry_of", {nullptr, nullptr, TakeDowryOf});

  Bind("look_size", {Size, SetSize});
  Bind("look_opacity", {Opacity, SetOpacity});
  Bind("look_tint", {Tint, SetTint});
  Bind("look_glow", {Glow, SetGlow});
  Bind("look_glow_color", {GlowColor, SetGlowColor});
  Bind("look_model", {ShownModel, SetModel, nullptr, ResetModel});
  Bind("look_eyes", {Eyes, SetEyes});
  Bind("look_weapon_models", {nullptr, nullptr, WeaponModels});
  Bind("look_set_weapon_model", {nullptr, nullptr, SetWeaponModel});
  Bind("light_on", {LightOn, SetLightOn});
  Bind("light_inner", {Inner, SetInner});
  Bind("light_outer", {Outer, SetOuter});
  Bind("light_color", {LightColor, SetLightColor});
}

} // namespace Api
