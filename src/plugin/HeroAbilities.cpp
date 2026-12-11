#include "HeroAbilities.h"
#include "../core.h"

#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <mutex>

namespace HeroAbilities {

// English titles from the game texts; a few spells share one title there, so
// they get the spell's own name in brackets
const Entry abilities[numAbilities] = {
    {"HERO_ABILITY_FORCE_PUSH", "OBJECT_ABILITY_FORCE_PUSH_DUMMY", "Force Push"},
    {"HERO_ABILITY_TIME_SPELL", "OBJECT_ABILITY_TIME_SPELL_DUMMY", "Slow Time"},
    {"HERO_ABILITY_ENFLAME_SPELL", "OBJECT_ABILITY_ENFLAME_SPELL_DUMMY", "Enflame"},
    {"HERO_ABILITY_PHYSICAL_SHIELD_SPELL", "OBJECT_ABILITY_PHYSICAL_SHIELD_SPELL_DUMMY", "Physical Shield"},
    {"HERO_ABILITY_TURNCOAT_SPELL", "OBJECT_ABILITY_TURNCOAT_SPELL_DUMMY", "Turncoat"},
    {"HERO_ABILITY_DRAIN_LIFE_SPELL", "OBJECT_ABILITY_DRAIN_LIFE_SPELL_DUMMY", "Drain Life"},
    {"HERO_ABILITY_RAISE_DEAD_SPELL", "OBJECT_ABILITY_RAISE_DEAD_SPELL_DUMMY", "Raise Dead"},
    {"HERO_ABILITY_BERSERK", "OBJECT_ABILITY_BERSERK_DUMMY", "Berserk"},
    {"HERO_ABILITY_DOUBLE_STRIKE", "OBJECT_ABILITY_DOUBLE_STRIKE_DUMMY", "Multi Strike"},
    {"HERO_ABILITY_SUMMON_SPELL", "OBJECT_ABILITY_SUMMON_SPELL_DUMMY", "Burning Hands (Summon)"},
    {"HERO_ABILITY_LIGHTNING_SPELL", "OBJECT_ABILITY_LIGHTNING_SPELL_DUMMY", "Lightning"},
    {"HERO_ABILITY_BATTLE_CHARGE", "OBJECT_ABILITY_BATTLE_CHARGE_DUMMY", "Battle Charge"},
    {"HERO_ABILITY_ASSASSIN_RUSH", "OBJECT_ABILITY_ASSASSIN_RUSH_DUMMY", "Assassin Rush"},
    {"HERO_ABILITY_HEAL_LIFE_SPELL", "OBJECT_ABILITY_HEAL_LIFE_SPELL_DUMMY", "Heal Life"},
    {"HERO_ABILITY_GHOST_SWORD_SPELL", "OBJECT_ABILITY_GHOST_SWORD_SPELL_DUMMY", "Ghost Sword"},
    {"HERO_ABILITY_FIREBALL_SPELL", "OBJECT_ABILITY_FIREBALL_SPELL_DUMMY", "Fireball"},
    {"HERO_ABILITY_MULTI_ARROW", "OBJECT_ABILITY_MULTI_ARROW_DUMMY", "Multi Arrow"},
    {"HERO_ABILITY_DIVINE_WRATH_SPELL", "OBJECT_ABILITY_DIVINE_WRATH_SPELL_DUMMY", "Fireball (Divine Wrath)"},
    {"HERO_ABILITY_UNHOLY_POWER_SPELL", "OBJECT_ABILITY_UNHOLY_POWER_SPELL_DUMMY", "Fireball (Unholy Power)"},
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

enum class Action { None, LearnAbility, ForgetAbility, LearnExpression, SetLevel };

struct Request {
  Action action = Action::None;
  int index = -1;
  int level = 0;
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

// The menu's string wrapper never frees the game string, so make them once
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
  default:
    break;
  }
}

} // namespace

State GetState() {
  std::lock_guard<std::mutex> lock(stateMutex);
  State state = shown;
  state.busy = pending.action != Action::None;
  return state;
}

static bool Queue(Action action, int index, int level = 0) {
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!shown.available || pending.action != Action::None)
    return false;
  pending = {action, index, level};
  return true;
}

bool RequestAbility(int index, bool learn) {
  return index >= 0 && index < numAbilities &&
         Queue(learn ? Action::LearnAbility : Action::ForgetAbility, index);
}

bool RequestLevel(int index, int level) {
  return index >= 0 && index < numAbilities && level >= 0 && Queue(Action::SetLevel, index, level);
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

  auto *inventory = IsLive(hero) && CodeMatches()
      ? (CTCInventoryAbilities *)hero->GetTC(TCI_HERO_ABILITIES)
      : nullptr;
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

  std::lock_guard<std::mutex> lock(stateMutex);
  shown = state;
}

} // namespace HeroAbilities
