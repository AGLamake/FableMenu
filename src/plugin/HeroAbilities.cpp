#include "HeroAbilities.h"
#include "ExperienceRows.h"
#include "InputLimits.h"
#include "../core.h"

#include "../fable/Thing.h"
#include "../fable/ThingComponents/Hero.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <mutex>

namespace HeroAbilities {

// English titles of the spells as the player sees them; the object of a few
// carries another name in the game's data
const Entry abilities[numAbilities] = {
    {"HERO_ABILITY_FORCE_PUSH", "OBJECT_ABILITY_FORCE_PUSH_DUMMY", "Force Push"},
    {"HERO_ABILITY_TIME_SPELL", "OBJECT_ABILITY_TIME_SPELL_DUMMY", "Slow Time"},
    {"HERO_ABILITY_ENFLAME_SPELL", "OBJECT_ABILITY_ENFLAME_SPELL_DUMMY", "Enflame"},
    {"HERO_ABILITY_PHYSICAL_SHIELD_SPELL", "OBJECT_ABILITY_PHYSICAL_SHIELD_SPELL_DUMMY", "Physical Shield"},
    {"HERO_ABILITY_TURNCOAT_SPELL", "OBJECT_ABILITY_TURNCOAT_SPELL_DUMMY", "Turncoat"},
    {"HERO_ABILITY_DRAIN_LIFE_SPELL", "OBJECT_ABILITY_DRAIN_LIFE_SPELL_DUMMY", "Drain Life"},
    {"HERO_ABILITY_RAISE_DEAD_SPELL", "OBJECT_ABILITY_RAISE_DEAD_SPELL_DUMMY", "null"},
    {"HERO_ABILITY_BERSERK", "OBJECT_ABILITY_BERSERK_DUMMY", "Berserk"},
    {"HERO_ABILITY_DOUBLE_STRIKE", "OBJECT_ABILITY_DOUBLE_STRIKE_DUMMY", "Multi Strike"},
    {"HERO_ABILITY_SUMMON_SPELL", "OBJECT_ABILITY_SUMMON_SPELL_DUMMY", "Summon"},
    {"HERO_ABILITY_LIGHTNING_SPELL", "OBJECT_ABILITY_LIGHTNING_SPELL_DUMMY", "Lightning"},
    {"HERO_ABILITY_BATTLE_CHARGE", "OBJECT_ABILITY_BATTLE_CHARGE_DUMMY", "Battle Charge"},
    {"HERO_ABILITY_ASSASSIN_RUSH", "OBJECT_ABILITY_ASSASSIN_RUSH_DUMMY", "Assassin Rush"},
    {"HERO_ABILITY_HEAL_LIFE_SPELL", "OBJECT_ABILITY_HEAL_LIFE_SPELL_DUMMY", "Heal Life"},
    {"HERO_ABILITY_GHOST_SWORD_SPELL", "OBJECT_ABILITY_GHOST_SWORD_SPELL_DUMMY", "Ghost Sword"},
    {"HERO_ABILITY_FIREBALL_SPELL", "OBJECT_ABILITY_FIREBALL_SPELL_DUMMY", "Fireball"},
    {"HERO_ABILITY_MULTI_ARROW", "OBJECT_ABILITY_MULTI_ARROW_DUMMY", "Multi Arrow"},
    {"HERO_ABILITY_DIVINE_WRATH_SPELL", "OBJECT_ABILITY_DIVINE_WRATH_SPELL_DUMMY", "Divine Fury"},
    {"HERO_ABILITY_UNHOLY_POWER_SPELL", "OBJECT_ABILITY_UNHOLY_POWER_SPELL_DUMMY", "Infernal Wrath"},
};

const Entry expressions[numExpressions] = {
    {"EXPRESSION_FOLLOW", "OBJECT_EXPRESSION_FOLLOW_DUMMY", "Follow"},
    {"EXPRESSION_WAIT", "OBJECT_EXPRESSION_WAIT_DUMMY", "Wait"},
    {"EXPRESSION_PICKPOCKET", "OBJECT_EXPRESSION_PICKPOCKET_DUMMY", "Pickpocket"},
    {"EXPRESSION_PICKLOCK", "OBJECT_EXPRESSION_PICKLOCK_DUMMY", "Lockpick"},
    {"EXPRESSION_STEAL", "OBJECT_EXPRESSION_STEAL_DUMMY", "Steal"},
    {"EXPRESSION_BANDIT_WAVE_1", "OBJECT_EXPRESSION_BANDIT_WAVE_1_DUMMY", "Bandit Wave"},
    {"EXPRESSION_BANDIT_WAVE_2", "OBJECT_EXPRESSION_BANDIT_WAVE_2_DUMMY", "Bandit Wave"},
    {"EXPRESSION_INSULT_01", "OBJECT_EXPRESSION_INSULT_01_DUMMY", "Insult"},
    {"EXPRESSION_INSULT_02", "OBJECT_EXPRESSION_INSULT_02_DUMMY", "Insult"},
    {"EXPRESSION_INSULT_03", "OBJECT_EXPRESSION_INSULT_03_DUMMY", "Insult"},
    {"EXPRESSION_INSULT_04", "OBJECT_EXPRESSION_INSULT_04_DUMMY", "Insult"},
    {"EXPRESSION_HEROIC_STANCE", "OBJECT_EXPRESSION_HEROIC_STANCE_DUMMY", "Sexy Hero Pose"},
    {"EXPRESSION_FLIRT", "OBJECT_EXPRESSION_FLIRT_DUMMY", "Flirt"},
    {"EXPRESSION_APOLOGY", "OBJECT_EXPRESSION_APOLOGY_DUMMY", "Apologise"},
    {"EXPRESSION_SNEER", "OBJECT_EXPRESSION_SNEER_DUMMY", "Sneer"},
    {"EXPRESSION_EVIL_LAUGH", "OBJECT_EXPRESSION_EVIL_LAUGH_DUMMY", "Scary Laugh"},
    {"EXPRESSION_BATTLE_CRY", "OBJECT_EXPRESSION_BATTLE_CRY_DUMMY", "Bloodlust Roar"},
    {"EXPRESSION_PELVIC_THRUST", "OBJECT_EXPRESSION_PELVIC_THRUST_DUMMY", "Vulgar Thrust"},
    {"EXPRESSION_MIDDLE_FINGER", "OBJECT_EXPRESSION_MIDDLE_FINGER_DUMMY", "Middle Finger"},
    {"EXPRESSION_BELCH", "OBJECT_EXPRESSION_BELCH_DUMMY", "Belch"},
    {"EXPRESSION_FART", "OBJECT_EXPRESSION_FART_DUMMY", "Fart"},
    {"EXPRESSION_VICTORY_PUMP", "OBJECT_EXPRESSION_VICTORY_PUMP_DUMMY", "Manly Arm Pump"},
    {"EXPRESSION_GIGGLE", "OBJECT_EXPRESSION_GIGGLE_DUMMY", "Giggle"},
    {"EXPRESSION_SHIT", "OBJECT_EXPRESSION_SHIT_DUMMY", "Insult"},
    {"EXPRESSION_THANKS", "OBJECT_EXPRESSION_THANKS_DUMMY", "Thanks"},
    {"EXPRESSION_COCK_A_DOODLE_DO", "OBJECT_EXPRESSION_COCK_A_DOODLE_DO_DUMMY", "Cock-A-Doodle-Do"},
    {"EXPRESSION_CROTCH_GRAB", "OBJECT_EXPRESSION_CROTCH_GRAB_DUMMY", "Crotch Grab"},
    {"EXPRESSION_KISS_MY_ASS", "OBJECT_EXPRESSION_KISS_MY_ASS_DUMMY", "Kiss My Ass"},
    {"EXPRESSION_FLAMENCO", "OBJECT_EXPRESSION_FLAMENCO_DUMMY", "Flamenco Dance"},
    {"EXPRESSION_COSSACK", "OBJECT_EXPRESSION_COSSACK_DUMMY", "Cossack Dance"},
    {"EXPRESSION_AIR_GUITAR", "OBJECT_EXPRESSION_AIR_GUITAR_DUMMY", "Air Guitar"},
    {"EXPRESSION_BALLET", "OBJECT_EXPRESSION_BALLET_DUMMY", "Ballet Dance"},
    {"EXPRESSION_SATURDAY_NIGHT_FEVER", "OBJECT_EXPRESSION_SATURDAY_NIGHT_FEVER_DUMMY", "Disco Dance"},
    {"EXPRESSION_TAP", "OBJECT_EXPRESSION_TAP_DUMMY", "Tap Dance"},
    {"EXPRESSION_Y", "OBJECT_EXPRESSION_Y_DUMMY", "Yeron"},
    {"EXPRESSION_M", "OBJECT_EXPRESSION_M_DUMMY", "Moryk"},
    {"EXPRESSION_C", "OBJECT_EXPRESSION_C_DUMMY", "Calran"},
    {"EXPRESSION_A", "OBJECT_EXPRESSION_A_DUMMY", "Avisto"},
};

namespace {

enum class Action { None, LearnAbility, ForgetAbility, LearnExpression, SetLevel, StepStat, StepAbility };

struct Request {
  Action action = Action::None;
  int index = -1;
  int level = 0;
  bool pay = false;
};

std::mutex stateMutex;
Request pending;
State shown;

bool CodeMatches() {
  // CThingPlayerCreature::LearnAbility, LearnExpression, IsExpressionAvailable
  // and CTCInventoryAbilities::IsAbilityAvailable
  static const bool matches =
      Memory::MemEquals(0x6AC690, {0x83, 0xec, 0x0c, 0x53, 0x55, 0x56, 0x8b, 0xf1}) &&
      Memory::MemEquals(0x6AC430, {0x83, 0xec, 0x10, 0x53, 0x55, 0x56, 0x57}) &&
      Memory::MemEquals(0x6AC390, {0x51, 0x56, 0x57, 0x8b, 0xf1}) &&
      Memory::MemEquals(0x5EDF08, {0x8b, 0x81, 0x60, 0x01, 0x00, 0x00}) &&
      // CTCInventoryAbilities::GetAbilityLevel, its highest level and
      // ForceAbilityLevelTo
      Memory::MemEquals(0x5EDE93, {0x8b, 0x81, 0x60, 0x01, 0x00, 0x00, 0x8b, 0x4c}) &&
      Memory::MemEquals(0x5EDEA3, {0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08}) &&
      Memory::MemEquals(0x5EEF84, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x56, 0x8b, 0xd1});
  static bool logged = false;
  if (!matches && !logged) {
    LogWarning("Ability code does not match this Fable.exe, single abilities are disabled");
    logged = true;
  }
  return matches;
}

// CTCHeroExperience: the stat levels and the prices of the next ones, the
// spending and the upgrade of CTCInventoryExperience
bool ExperienceCodeMatches() {
  static const bool matches =
      // GetExperienceCostToUpgradeAbility and GetAbilityStatType
      Memory::MemEquals(0x5EE77C, {0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x08}) &&
      Memory::MemEquals(0x5EDEEB, {0x8b, 0x81, 0x60, 0x01, 0x00, 0x00, 0x8b, 0x4c}) &&
      // GetCostToUpgradeTrainableStat, UpgradeTrainableStat, ModifyTrainableStatLevel
      Memory::MemEquals(0x6D67B0, {0x8b, 0x51, 0x5c, 0x8b, 0x44, 0x24, 0x04}) &&
      Memory::MemEquals(0x6D8980, {0x53, 0x56, 0x8b, 0xf1, 0x8b, 0x4c, 0x24, 0x0c}) &&
      Memory::MemEquals(0x6D6810, {0x8b, 0x41, 0x24, 0x8b, 0x4c, 0x24, 0x04}) &&
      // UpdateAbilitiesForStat, OnStatLevelChange, both SpendExperience
      Memory::MemEquals(0x6D8170, {0x51, 0x8b, 0x44, 0x24, 0x08, 0x83, 0xf8, 0x01}) &&
      Memory::MemEquals(0x6D83B0, {0x83, 0xec, 0x0c, 0x56, 0x57, 0x6a, 0x00}) &&
      Memory::MemEquals(0x6D6590, {0x8b, 0x54, 0x24, 0x04, 0x8b, 0x41, 0x18}) &&
      Memory::MemEquals(0x6D6F60, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x51, 0x5c});
  static bool logged = false;
  if (!matches && !logged) {
    LogWarning("Experience code does not match this Fable.exe, the level up rows are disabled");
    logged = true;
  }
  return matches;
}

// The levels of one trainable stat in the hero's definition
struct StatDef {
  int *level = nullptr;
  const char *levels = nullptr;
  int top = 0;
  int category = 0;

  // of reaching the level, counted from one
  int Price(int to) const { return *reinterpret_cast<const int *>(levels + to * 0x48 + 0x3c); }
};

bool GetStat(CTCHeroExperience *experience, int stat, StatDef &result) {
  char *base = reinterpret_cast<char *>(experience);
  int *levels = *reinterpret_cast<int **>(base + 0x24);
  char *def = *reinterpret_cast<char **>(base + 0x5c);
  if (!levels || !def)
    return false;
  const char *stats = *reinterpret_cast<const char **>(def + 0xfc);
  if (!stats)
    return false;
  const char *entry = stats + stat * 0x50;
  const char *begin = *reinterpret_cast<const char *const *>(entry + 0x40);
  const char *end = *reinterpret_cast<const char *const *>(entry + 0x44);
  result.category = *reinterpret_cast<const int *>(entry + 0x3c);
  if (!begin || end <= begin || result.category < 0 || result.category >= TOTAL_EXPERIENCE)
    return false;
  result.levels = begin;
  result.top = static_cast<int>(end - begin) / 0x48 - 1;
  result.level = levels + stat;
  return true;
}

// counted from zero, below it when not learned
int AbilityLevel(void *inventory, int index) {
  char *entries = *reinterpret_cast<char **>(static_cast<char *>(inventory) + 0x160);
  return *reinterpret_cast<int *>(entries + (index + 1) * 8);
}

// the price of a level, with the hero's morality counted in
int AbilityPrice(void *inventory, int index, int level) {
  return CallMethodAndReturn<int, 0x5EE77C, void *, int, int, int>(inventory, index + 1,
      level - AbilityLevel(inventory, index), 1);
}

Rank AbilityRank(CTCInventoryAbilities *inventory, int index) {
  Rank rank;
  const bool learned = inventory->IsAbilityAvailable(static_cast<EHeroAbility>(index + 1));
  const int top = CallMethodAndReturn<int, 0x5EDEA3, void *, int>(inventory, index + 1);
  // below zero for an ability the game has no levels for
  if (top < 0)
    return rank;
  rank.top = top + 1;
  rank.level = learned ? AbilityLevel(inventory, index) + 1 : 0;
  rank.category = CallMethodAndReturn<int, 0x5EDEEB, void *, int>(inventory, index + 1);
  if (rank.level < rank.top)
    rank.price = AbilityPrice(inventory, index, rank.level);
  for (int level = 0; level < rank.level; ++level) {
    const int price = AbilityPrice(inventory, index, level);
    rank.spent += price > 0 ? price : 0;
  }
  return rank;
}

void ReadExperience(CThing *hero, CTCInventoryAbilities *inventory, Experience &result) {
  auto *experience = (CTCHeroExperience *)hero->GetTC(TCI_HERO_EXPERIENCE);
  if (!experience || !experience->m_pExperience || !ExperienceCodeMatches())
    return;
  result.general = experience->m_nGeneralExperience;
  for (int i = 0; i < TOTAL_EXPERIENCE; ++i)
    result.pool[i] = experience->m_pExperience[i];
  for (const ExperienceRows::Row &row : ExperienceRows::rows) {
    if (!row.stat) {
      result.ability[row.index] = AbilityRank(inventory, row.index);
      continue;
    }
    StatDef stat;
    if (!GetStat(experience, row.index, stat))
      return;
    Rank &rank = result.stat[row.index];
    rank.level = *stat.level;
    rank.top = stat.top;
    rank.category = stat.category;
    if (rank.level >= 0 && rank.level < stat.top)
      rank.price = stat.Price(rank.level + 1);
    for (int level = 1; level <= rank.level && level <= stat.top; ++level)
      rank.spent += stat.Price(level);
  }
  result.available = true;
}

void Refund(CTCHeroExperience *experience, int category, int price) {
  if (category >= 0 && category < TOTAL_EXPERIENCE)
    experience->m_pExperience[category] =
        ExperienceRows::Refund(experience->m_pExperience[category], price, InputLimits::maxExperience);
}

bool CanPay(CTCHeroExperience *experience, int category, int price) {
  return category >= 0 && category < TOTAL_EXPERIENCE &&
         ExperienceRows::CanPay(price, experience->m_pExperience[category], experience->m_nGeneralExperience);
}

void StepStat(CThing *hero, int index, int step, bool pay) {
  auto *experience = (CTCHeroExperience *)hero->GetTC(TCI_HERO_EXPERIENCE);
  StatDef stat;
  if (!experience || !experience->m_pExperience || !ExperienceCodeMatches() ||
      !GetStat(experience, index, stat))
    return;
  const int level = *stat.level;
  if (level + step < 0 || level + step > stat.top)
    return;
  if (pay && step > 0) {
    const int price = stat.Price(level + 1);
    if (!CanPay(experience, stat.category, price))
      return;
    // as bought in the game, which also ages the hero
    CallMethod<0x6D6F60, void *, int, int>(experience, index, price);
    CallMethod<0x6D8980, void *, int>(experience, index);
  } else {
    if (pay)
      Refund(experience, stat.category, stat.Price(level));
    CallMethod<0x6D6810, void *, int, int>(experience, index, step);
    // health and will power follow the level, then the looks
    CallMethod<0x6D8170, void *, int, int>(experience, index, 0);
    CallMethod<0x6D83B0, void *, int>(experience, 1);
  }
  LogInfo("Hero stat %d set to level %d", index, level + step);
}

void StepAbility(CThing *hero, int index, int step, bool pay) {
  auto *inventory = (CTCInventoryAbilities *)hero->GetTC(TCI_HERO_ABILITIES);
  auto *experience = (CTCHeroExperience *)hero->GetTC(TCI_HERO_EXPERIENCE);
  if (!inventory || !experience || !experience->m_pExperience || !ExperienceCodeMatches())
    return;
  const Rank rank = AbilityRank(inventory, index);
  const int level = rank.level + step;
  if (level < 0 || level > rank.top)
    return;
  if (pay) {
    if (step > 0) {
      if (!CanPay(experience, rank.category, rank.price))
        return;
      CallMethod<0x6D6590, void *, int, int>(experience, rank.category, rank.price);
    } else {
      Refund(experience, rank.category, AbilityPrice(inventory, index, level));
    }
  }
  if (rank.level == 0 || level == 0)
    hero->LearnAbility(static_cast<EHeroAbility>(index + 1), level > 0, -1, true);
  else
    CallMethod<0x5EEF84, void *, int, int>(inventory, index + 1, level - 1);
  LogInfo("Hero ability %s set to level %d", abilities[index].definition, level);
}

// made once and kept, the menu asks for them again and again
CCharString *ExpressionName(int index) {
  static CCharString *names[numExpressions] = {};
  if (!names[index])
    names[index] = new CCharString(const_cast<char *>(expressions[index].definition));
  return names[index];
}

bool IsLive(CThing *thing) {
  return thing && !(reinterpret_cast<unsigned char *>(thing)[0x91] & 1);
}

void Apply(CThing *hero, const Request &request) {
  switch (request.action) {
  case Action::LearnAbility:
  case Action::ForgetAbility: {
    const bool learn = request.action == Action::LearnAbility;
    hero->LearnAbility(static_cast<EHeroAbility>(request.index + 1), learn, -1, true);
    LogInfo("Hero ability %s %s", abilities[request.index].definition, learn ? "learned" : "removed");
    break;
  }
  case Action::LearnExpression:
    hero->LearnExpression(ExpressionName(request.index), -1, true);
    LogInfo("Hero expression %s learned", expressions[request.index].definition);
    break;
  case Action::SetLevel: {
    void *inventory = hero->GetTC(TCI_HERO_ABILITIES);
    if (inventory) {
      CallMethod<0x5EEF84, void *, int, int>(inventory, request.index + 1, request.level);
      LogInfo("Hero ability %s set to level %d", abilities[request.index].definition, request.level + 1);
    }
    break;
  }
  case Action::StepStat:
    StepStat(hero, request.index, request.level, request.pay);
    break;
  case Action::StepAbility:
    StepAbility(hero, request.index, request.level, request.pay);
    break;
  default:
    break;
  }
}

CTCInventoryAbilities *Inventory(CThing *hero) {
  return IsLive(hero) && CodeMatches() ? (CTCInventoryAbilities *)hero->GetTC(TCI_HERO_ABILITIES) : nullptr;
}

void ReadState(CThing *hero, CTCInventoryAbilities *inventory, State &state) {
  state.available = true;
  for (int i = 0; i < numAbilities; ++i) {
    state.ability[i] = inventory->IsAbilityAvailable(static_cast<EHeroAbility>(i + 1));
    if (state.ability[i]) {
      state.level[i] = CallMethodAndReturn<int, 0x5EDE93, void *, int>(inventory, i + 1);
      state.maxLevel[i] = CallMethodAndReturn<int, 0x5EDEA3, void *, int>(inventory, i + 1);
    }
  }
  for (int i = 0; i < numExpressions; ++i)
    state.expression[i] = hero->IsExpressionAvailable(ExpressionName(i));

  ReadExperience(hero, inventory, state.experience);
}

bool Now(CThing *hero, const Request &request) {
  if (!Inventory(hero))
    return false;
  Apply(hero, request);
  return true;
}

} // namespace

bool Read(CThing *hero, State &state) {
  CTCInventoryAbilities *inventory = Inventory(hero);
  if (!inventory)
    return false;
  ReadState(hero, inventory, state);
  return true;
}

bool Learn(CThing *hero, int ability) {
  return ability >= 0 && ability < numAbilities && Now(hero, {Action::LearnAbility, ability, 0, false});
}

bool LearnExpression(CThing *hero, int index) {
  return index >= 0 && index < numExpressions && Now(hero, {Action::LearnExpression, index, 0, false});
}

bool Step(CThing *hero, bool stat, int index, int step, bool pay) {
  if (index < 0 || index >= (stat ? numStats : numAbilities) || (step != 1 && step != -1))
    return false;
  return Now(hero, {stat ? Action::StepStat : Action::StepAbility, index, step, pay});
}

State GetState() {
  std::lock_guard<std::mutex> lock(stateMutex);
  State state = shown;
  state.busy = pending.action != Action::None;
  return state;
}

static bool Queue(Action action, int index, int level = 0, bool pay = false) {
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!shown.available || pending.action != Action::None)
    return false;
  pending = {action, index, level, pay};
  return true;
}

bool RequestAbility(int index, bool learn) {
  return index >= 0 && index < numAbilities &&
         Queue(learn ? Action::LearnAbility : Action::ForgetAbility, index);
}

bool RequestLevel(int index, int level) {
  return index >= 0 && index < numAbilities && level >= 0 && Queue(Action::SetLevel, index, level);
}

bool RequestStep(bool stat, int index, int step, bool pay) {
  if (index < 0 || index >= (stat ? numStats : numAbilities) || (step != 1 && step != -1))
    return false;
  return Queue(stat ? Action::StepStat : Action::StepAbility, index, step, pay);
}

bool RequestExpression(int index) {
  return index >= 0 && index < numExpressions && Queue(Action::LearnExpression, index);
}

void Update(CThing *hero, bool loading, bool menuOpen) {
  Request request;
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    request = pending;
    pending = {};
    if (!hero || loading) {
      shown = {};
      return;
    }
  }

  static int framesToRefresh = 0;
  if (!menuOpen && request.action == Action::None) {
    framesToRefresh = 0;
    return;
  }

  auto *inventory = Inventory(hero);
  if (!inventory) {
    std::lock_guard<std::mutex> lock(stateMutex);
    shown = {};
    return;
  }

  if (request.action != Action::None)
    Apply(hero, request);

  // Reading the expressions looks up definitions by name, so not every frame
  if (request.action == Action::None && framesToRefresh-- > 0)
    return;
  framesToRefresh = 15;

  State state;
  ReadState(hero, inventory, state);

  std::lock_guard<std::mutex> lock(stateMutex);
  shown = state;
}

} // namespace HeroAbilities
