#include "ApiCommon.h"
#include "../LuaMenu.h"
#include "../../AbilityTuning.h"
#include "../../ExpressionTuning.h"
#include "../../GhostCreatures.h"
#include "../../GiveAllItems.h"
#include "../../HeroAbilities.h"
#include "../../HeroOutfit.h"
#include "../../HeroTattoos.h"
#include "../../SpellEffects.h"
#include "../../menu/HeroParts.h"
#include "../../menu/ItemParts.h"
#include "../../ui/NewMenu.h"
#include "../../ui/SoundList.h"
#include "../../ui/Strings.h"
#include <algorithm>

// The abilities, stats, expressions, modes, tattoos and suits of the hero

namespace Api {

namespace {

using HeroAbilities::numAbilities;
using HeroAbilities::numExpressions;

// the stats the level up window has, EHeroTrainableStatType
const struct {
  const char *id;
  int index;
} stats[] = {{"physique", 0}, {"health", 1}, {"toughness", 2}, {"speed", 3},
             {"accuracy", 4}, {"stealth", 5}, {"power", 9}};

std::string AbilityId(int i) { return IdOf(HeroAbilities::abilities[i].definition, "HERO_ABILITY_", "_SPELL"); }

// the class of the abilities with settings of their own
std::string AbilityClass(int i) {
  if (i == HeroAbilities::summonSpell)
    return "SummonAbility";
  if (i == HeroAbilities::ghostSword)
    return "GhostSwordAbility";
  if (i == HeroAbilities::assassinRush)
    return "AssassinRushAbility";
  if (i == HeroAbilities::shieldSpell)
    return "ShieldAbility";
  return "";
}

HeroAbilities::State State(lua_State *L, CThing *hero) {
  HeroAbilities::State state;
  if (!HeroAbilities::Read(hero, state))
    Unavailable(L);
  return state;
}

int Item(lua_State *L) { return Test(L, 1)->item; }

int AbilityLevel(lua_State *L) {
  const int i = Item(L);
  const HeroAbilities::State state = State(L, Hero(L));
  lua_pushinteger(L, state.ability[i] ? state.level[i] + 1 : 0);
  return 1;
}

// the level of a stat or an ability, set one step at a time as + and - do
int SetRank(lua_State *L, bool stat, int which, int value, bool pay) {
  CThing *hero = Hero(L);
  HeroAbilities::State state = State(L, hero);
  if (!state.experience.available)
    return Unavailable(L);
  const auto rank = [&]() {
    return stat ? state.experience.stat[which] : state.experience.ability[which];
  };
  const int wanted = Integer(L, value, "level");
  if (wanted < 0 || wanted > rank().top)
    return Fail(L, "out_of_range", "api_level", "levels go from 0 to %1", std::to_string(rank().top));
  while (rank().level != wanted) {
    const int was = rank().level;
    HeroAbilities::Step(hero, stat, which, wanted > was ? 1 : -1, pay);
    state = State(L, hero);
    if (rank().level == was)
      return Fail(L, "unavailable", "api_no_experience", "not enough experience");
  }
  return 0;
}

int SetAbilityLevel(lua_State *L) { return SetRank(L, false, Item(L), 2, false); }
int AbilityTrain(lua_State *L) { return SetRank(L, false, Item(L), 2, true); }

int AbilityMaxLevel(lua_State *L) {
  const int i = Item(L);
  lua_pushinteger(L, State(L, Hero(L)).experience.ability[i].top);
  return 1;
}

int AbilityPrice(lua_State *L) {
  const int i = Item(L);
  lua_pushinteger(L, State(L, Hero(L)).experience.ability[i].price);
  return 1;
}

int AbilityLearn(lua_State *L) {
  if (!HeroAbilities::Learn(Hero(L), Item(L)))
    Unavailable(L);
  return 0;
}

int StatLevel(lua_State *L) {
  const int i = stats[Item(L)].index;
  lua_pushinteger(L, State(L, Hero(L)).experience.stat[i].level);
  return 1;
}
int SetStatLevel(lua_State *L) { return SetRank(L, true, stats[Item(L)].index, 2, false); }
int StatTrain(lua_State *L) { return SetRank(L, true, stats[Item(L)].index, 2, true); }

int StatMaxLevel(lua_State *L) {
  const int i = stats[Item(L)].index;
  lua_pushinteger(L, State(L, Hero(L)).experience.stat[i].top);
  return 1;
}

int ExpressionKnown(lua_State *L) {
  const int i = Item(L);
  lua_pushboolean(L, State(L, Hero(L)).expression[i]);
  return 1;
}

int ExpressionLearn(lua_State *L) {
  if (!HeroAbilities::LearnExpression(Hero(L), Item(L)))
    Unavailable(L);
  return 0;
}

// the place of the expression a script asks about
int Tuned(lua_State *L) {
  const int i = Item(L);
  if (!ExpressionRule::Tunable(i, numExpressions) || !ExpressionTuning::Prepare())
    Unavailable(L);
  return i;
}

int PushChoice(lua_State *L, int choice) {
  if (choice == ExpressionRule::own)
    lua_pushnil(L);
  else if (choice == ExpressionRule::none)
    lua_pushstring(L, "none");
  else
    lua_pushstring(L, IdOf(HeroAbilities::expressions[choice].definition, "EXPRESSION_").c_str());
  return 1;
}

int Reaction(lua_State *L) { return PushChoice(L, ExpressionTuning::Reaction(Tuned(L))); }
int SetReaction(lua_State *L) {
  const int i = Tuned(L);
  int from = ExpressionRule::own;
  if (!lua_isnoneornil(L, 2)) {
    from = String(L, 2, "expression") == "none" ? ExpressionRule::none : ItemArg(L, 2, "expressions");
    if (from >= 0 && !ExpressionTuning::Reacts(from))
      Unavailable(L);
  }
  ExpressionTuning::SetReaction(i, from);
  return 0;
}

int Gesture(lua_State *L) { return PushChoice(L, ExpressionTuning::Gesture(Tuned(L))); }
int SetGesture(lua_State *L) {
  const int i = Tuned(L);
  const int from = lua_isnoneornil(L, 2) ? ExpressionRule::own : ItemArg(L, 2, "expressions");
  if (from >= 0 && (!ExpressionTuning::Gestures(i) || !ExpressionTuning::Gestures(from)))
    Unavailable(L);
  ExpressionTuning::SetGesture(i, from);
  return 0;
}

// the numbers of an ability the game can be told to change
std::vector<int> Params(int ability) {
  std::vector<int> list;
  if (ability < 0 || !AbilityTuning::Ready())
    return list;
  for (int param = 0; param < AbilityTuning::ParamCount(); param++) {
    if (AbilityTuning::Ability(param) == ability && AbilityTuning::Usable(param))
      list.push_back(param);
  }
  return list;
}

void CheckTuning(lua_State *L) {
  const bool ready = AbilityTuning::Ready();
  if (AbilityTuning::Failed())
    Unavailable(L);
  if (!ready)
    Fail(L, "busy", "api_reading", "the game's numbers are being read, try again in a moment");
}

int Param(lua_State *L) {
  CheckTuning(L);
  const Object &self = *Test(L, 1);
  const std::vector<int> list = Params(self.owner);
  if (self.item < 0 || self.item >= static_cast<int>(list.size()))
    Unavailable(L);
  return list[self.item];
}

// false brings the number of the game back, only = 0 means every level
void Choose(lua_State *L, int param, int only, int value) {
  const bool own = lua_isboolean(L, value) && !lua_toboolean(L, value);
  const float number = own ? 0.0f : static_cast<float>(Number(L, value, "value"));
  if (number < 0)
    Fail(L, "out_of_range", "api_positive", "'%1' has to be above zero", "value");
  const int levels = AbilityTuning::Levels(param);
  if (only < 0 || only > levels)
    Fail(L, "out_of_range", "api_level", "levels go from 0 to %1", std::to_string(levels));
  for (int level = 0; level < levels; level++) {
    if (only && level != only - 1)
      continue;
    AbilityTuning::Choose(param, level, own ? AbilityTuning::Original(param, level) : number);
    AbilityTuning::Save(param, level);
  }
}

int TuningValue(lua_State *L) {
  lua_pushnumber(L, AbilityTuning::Value(Param(L), 0));
  return 1;
}
int SetTuningValue(lua_State *L) {
  Choose(L, Param(L), 0, 2);
  return 0;
}
int TuningLevel(lua_State *L) {
  const int param = Param(L), level = Integer(L, 2, "level");
  if (level < 1 || level > AbilityTuning::Levels(param))
    return Fail(L, "out_of_range", "api_level", "levels go from 0 to %1",
                std::to_string(AbilityTuning::Levels(param)));
  lua_pushnumber(L, AbilityTuning::Value(param, level - 1));
  return 1;
}
int SetTuningLevel(lua_State *L) {
  const int param = Param(L), level = Integer(L, 2, "level");
  Choose(L, param, level, 3);
  return 0;
}
int TuningReset(lua_State *L) {
  CheckTuning(L);
  AbilityTuning::Reset(Test(L, 1)->item);
  return 0;
}

// a definition of a creature, -1 when the value is nil: the game's own
int CreatureDef(lua_State *L, int index) {
  if (lua_isnoneornil(L, index))
    return -1;
  const std::string name = String(L, index, "creature");
  const int def = DefIndex(name.c_str());
  if (def <= 0 || !getById(crt_dir, def))
    Unknown(L, name);
  return def;
}

void PushCreature(lua_State *L, int def) {
  const Translation *creature = def > 0 ? getById(crt_dir, def) : nullptr;
  if (creature)
    lua_pushstring(L, creature->original.c_str());
  else
    lua_pushnil(L);
}

int *SummonedDef() { return reinterpret_cast<int *>(0x138306C); }

int Summoned(lua_State *L) {
  PushCreature(L, *SummonedDef());
  return 1;
}
int SetSummoned(lua_State *L) {
  *SummonedDef() = CreatureDef(L, 2);
  return 0;
}

int Ghost(lua_State *L) {
  if (!GhostCreatures::Install())
    Unavailable(L);
  PushCreature(L, GhostCreatures::Chosen());
  return 1;
}
int SetGhost(lua_State *L) {
  const int def = CreatureDef(L, 2);
  if (!GhostCreatures::Install())
    Unavailable(L);
  GhostCreatures::Choose(def < 0 ? 0 : def);
  GhostCreatures::Save();
  return 0;
}

int Effect(lua_State *L, int index) {
  const std::string text = String(L, index, "effect");
  CParticleEmitterDatabase *database = CParticleEmitterDatabase::Get();
  CCharString name(const_cast<char *>(text.c_str()));
  const int handle = database ? database->GetEmitterTemplateHandleFromName(&name) : 0;
  if (handle <= 0)
    Unknown(L, text);
  return handle;
}

int SwapEffect(lua_State *L) {
  if (!SpellEffects::Install())
    Unavailable(L);
  const int from = Effect(L, 2);
  if (!SpellEffects::Swap(from, lua_isnoneornil(L, 3) ? from : Effect(L, 3)))
    Fail(L, "unavailable", "api_swaps_full", "too many swaps");
  SaveEffectSwaps();
  return 0;
}

int Worn(lua_State *L) {
  const int card = Item(L);
  const HeroTattoos::State state = HeroTattoos::Read(Hero(L));
  if (!state.available)
    Unavailable(L);
  lua_pushboolean(L, std::find(state.worn.begin(), state.worn.end(), card) != state.worn.end());
  return 1;
}

HeroTattoos::State Tattooed(lua_State *L) {
  const HeroTattoos::State state = HeroTattoos::Read(Hero(L));
  if (!state.available)
    Unavailable(L);
  return state;
}

// one that is on the hero already is left
int TattooAdd(lua_State *L) {
  const int card = ItemArg(L, 2, "tattoos");
  const HeroTattoos::State state = Tattooed(L);
  if (std::find(state.worn.begin(), state.worn.end(), card) != state.worn.end())
    return 0;
  if (!HeroTattoos::RequestAdd(card))
    return Busy(L, TattooAdd);
  return 0;
}

int TattooRemove(lua_State *L) {
  const int card = ItemArg(L, 2, "tattoos");
  const HeroTattoos::State state = Tattooed(L);
  // with a tattoo of another kind they only come off all at once
  if (state.unknown)
    return Refused(L);
  if (std::find(state.worn.begin(), state.worn.end(), card) == state.worn.end())
    return 0;
  if (!HeroTattoos::RequestRemove(card))
    return Busy(L, TattooRemove);
  return 0;
}

// the pieces of the suit the hero has
int Wear(lua_State *L) {
  const int suit = ItemArg(L, 2, "suits");
  Hero(L);
  if (!HeroOutfit::Available())
    Unavailable(L);
  WearSuit(suit);
  return 0;
}

CPlayer *Player(lua_State *L) {
  Hero(L);
  CPlayer *player = Game::MainPlayer();
  if (!player)
    Refused(L);
  return player;
}

int ModeList(lua_State *L) {
  const std::vector<EPlayerMode> current = CurrentPlayerModes(Player(L));
  lua_createtable(L, static_cast<int>(current.size()), 0);
  for (size_t i = 0; i < current.size(); i++) {
    const int mode = static_cast<int>(current[i]);
    if (static_cast<unsigned>(mode) < NUM_PLAYER_MODE_NAMES)
      PushItem(L, "modes", mode);
    else
      lua_pushinteger(L, mode);
    lua_rawseti(L, -2, static_cast<int>(i) + 1);
  }
  return 1;
}

int ModeAdd(lua_State *L) {
  const EPlayerMode mode = static_cast<EPlayerMode>(ItemArg(L, 2, "modes"));
  Player(L);
  WorldActions::Queue([mode](CWorld *) {
    if (CPlayer *player = Game::MainPlayer())
      player->AddMode(mode, 0);
  });
  return 0;
}

int ModeRemove(lua_State *L) {
  const EPlayerMode mode = static_cast<EPlayerMode>(ItemArg(L, 2, "modes"));
  Player(L);
  WorldActions::Queue([mode](CWorld *) {
    if (CPlayer *player = Game::MainPlayer())
      player->RemoveMode(mode);
  });
  return 0;
}

std::string ModeId(int i) { return IdOf(szPlayerModeNames[i], "PLAYER_MODE_"); }

std::string TattooId(int i) { return IdOf(HeroTattoos::cards[i].object, "OBJECT_"); }

void RegisterSources() {
  Items abilities;
  abilities.count = [](int) { return numAbilities; };
  abilities.id = [](int, int i) { return AbilityId(i); };
  abilities.name = [](int, int i) { return EntryNames(HeroAbilities::abilities, numAbilities)[i]; };
  abilities.definition = [](int, int i) { return std::string(HeroAbilities::abilities[i].definition); };
  abilities.cls = [](int, int i) { return AbilityClass(i); };
  Source("abilities", abilities);

  // the game's own, then the looped sounds of the list
  Items shield;
  shield.count = [](int) { return 1 + static_cast<int>(SoundList::Looped().size()); };
  shield.id = [](int, int i) { return i ? SoundList::Looped()[i - 1]->tag : std::string("own"); };
  shield.name = [](int, int i) {
    return i ? SoundList::Looped()[i - 1]->shown : NewMenuText("NewMenu", "shield_own");
  };
  Source("shield_sounds", shield);

  Items tuning;
  tuning.count = [](int owner) { return static_cast<int>(Params(owner).size()); };
  tuning.id = [](int owner, int i) { return IdOf(AbilityTuning::Key(Params(owner)[i]), ""); };
  tuning.name = [](int owner, int i) { return std::string(AbilityTuning::Name(Params(owner)[i])); };
  Source("tuning", tuning);

  Items statItems;
  statItems.count = [](int) { return IM_ARRAYSIZE(stats); };
  statItems.id = [](int, int i) { return std::string(stats[i].id); };
  statItems.name = [](int, int i) { return NewMenuText("NewMenu", std::string("lvl_") + stats[i].id); };
  Source("stats", statItems);

  Items expressions;
  expressions.count = [](int) { return numExpressions; };
  expressions.id = [](int, int i) { return IdOf(HeroAbilities::expressions[i].definition, "EXPRESSION_"); };
  expressions.name = [](int, int i) { return EntryNames(HeroAbilities::expressions, numExpressions)[i]; };
  expressions.definition = [](int, int i) { return std::string(HeroAbilities::expressions[i].definition); };
  Source("expressions", expressions);

  Items modes;
  modes.count = [](int) { return NUM_PLAYER_MODE_NAMES; };
  modes.id = [](int, int i) { return ModeId(i); };
  modes.name = [](int, int i) { return findValue(player_modes_dir, szPlayerModeNames[i]).second.translate; };
  modes.definition = [](int, int i) { return std::string(szPlayerModeNames[i]); };
  Source("modes", modes);

  Items tattoos;
  tattoos.count = [](int) { return HeroTattoos::numCards; };
  tattoos.id = [](int, int i) { return TattooId(i); };
  tattoos.name = [](int, int i) { return TattooName(i); };
  tattoos.definition = [](int, int i) { return std::string(HeroTattoos::cards[i].object); };
  Source("tattoos", tattoos);

  Items suits;
  suits.count = [](int) { return IM_ARRAYSIZE(giveSuits); };
  suits.id = [](int, int i) { return IdOf(giveSuits[i].key, "suit_"); };
  suits.name = [](int, int i) { return GiveSuitName(i); };
  suits.definition = [](int, int i) { return std::string(giveSuits[i].key); };
  Source("suits", suits);
}

} // namespace

void RegisterHero() {
  RegisterSources();
  Bind("ability_level", {AbilityLevel, SetAbilityLevel});
  Bind("ability_max_level", {AbilityMaxLevel});
  Bind("ability_price", {AbilityPrice});
  Bind("ability_learn", {nullptr, nullptr, AbilityLearn});
  Bind("ability_train", {nullptr, nullptr, AbilityTrain});
  Bind("abilities_swap_effect", {nullptr, nullptr, SwapEffect});
  Bind("tuning_value", {TuningValue, SetTuningValue});
  Bind("tuning_level", {TuningLevel, SetTuningLevel});
  Bind("tuning_reset", {nullptr, nullptr, TuningReset});
  Bind("summon_creature", {Summoned, SetSummoned});
  Bind("ghost_creature", {Ghost, SetGhost});
  Bind("stat_level", {StatLevel, SetStatLevel});
  Bind("stat_max_level", {StatMaxLevel});
  Bind("stat_train", {nullptr, nullptr, StatTrain});
  Bind("expression_known", {ExpressionKnown});
  Bind("expression_learn", {nullptr, nullptr, ExpressionLearn});
  Bind("expression_reaction", {Reaction, SetReaction});
  Bind("expression_gesture", {Gesture, SetGesture});
  Bind("mode_list", {nullptr, nullptr, ModeList});
  Bind("mode_add", {nullptr, nullptr, ModeAdd});
  Bind("mode_remove", {nullptr, nullptr, ModeRemove});
  Bind("tattoo_worn", {Worn});
  Bind("tattoo_add", {nullptr, nullptr, TattooAdd});
  Bind("tattoo_remove", {nullptr, nullptr, TattooRemove});
  Bind("clothes_wear", {nullptr, nullptr, Wear});
}

} // namespace Api
