#include "ExpressionTuning.h"

#include "HeroAbilities.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <atomic>
#include <cstring>
#include <string>

namespace ExpressionTuning {

using HeroAbilities::numExpressions;
using ExpressionRule::none;
using ExpressionRule::own;

namespace {

// gets a definition by its index with an extra reference
constexpr uintptr_t getDef = 0x7CC8E0;
// CCreatureAction_PerformExpression::Initialise reads the deed of the definition
constexpr uintptr_t readDeed = 0x846975;
constexpr uintptr_t expressionVtable = 0x1233D1C;

// CExpressionDef: the eight animations, the two sounds
constexpr int animations = 0x3c;
constexpr int sounds = 0x68;
constexpr int deed = 0x80;
constexpr int extendable = 0x84;

struct Look {
  unsigned char animation[8 * 4];
  unsigned char sound[2 * 4];
};

// -2 is own, so zero cannot stand for it
struct Choice {
  std::atomic<int> value{own};
};
Choice reaction[numExpressions], gesture[numExpressions];
std::atomic<bool> changed{false}, asked{false}, ready{false}, failed{false};

// set once, before ready
unsigned char *defs[numExpressions];
int deeds[numExpressions];
bool held[numExpressions];
Look looks[numExpressions];

std::string Key(int expression, const char *what) {
  return std::string(HeroAbilities::expressions[expression].definition) + "." + what;
}

int Place(const std::string &name) {
  if (name == "none")
    return none;
  for (int i = 0; i < numExpressions; ++i)
    if (name == HeroAbilities::expressions[i].definition)
      return i;
  return own;
}

void Save(int expression, const char *what, int choice) {
  CIniReader user((char *)MOD_USER_INI);
  const char *value = choice == own ? "" : choice == none ? "none" : HeroAbilities::expressions[choice].definition;
  user.WriteString("Expressions", Key(expression, what).c_str(), value);
}

void Load() {
  CIniReader user((char *)MOD_USER_INI);
  for (int i = ExpressionRule::first; i < numExpressions; ++i) {
    reaction[i].value = Place(user.ReadString("Expressions", Key(i, "reaction").c_str(), ""));
    const int from = Place(user.ReadString("Expressions", Key(i, "gesture").c_str(), ""));
    gesture[i].value = from == none ? own : from;
    if (reaction[i].value != own || gesture[i].value != own)
      changed = asked = true;
  }
}

bool ReadDefs(CGameDefinitionManager *manager) {
  if (!Memory::MemEquals(getDef, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7e}) ||
      !Memory::MemEquals(readDeed, {0x8b, 0x88, 0x88, 0x00, 0x00, 0x00, 0x85, 0xc9, 0x8b, 0x88, 0x80, 0x00}))
    return false;
  for (int i = ExpressionRule::first; i < numExpressions; ++i) {
    CCharString name(const_cast<char *>(HeroAbilities::expressions[i].definition));
    const int index = manager->GetDefGlobalIndexFromName(&name);
    unsigned char *def = nullptr;
    // never released: the definitions are changed in place
    if (index <= 0 ||
        !CallMethodAndReturn<bool, getDef, CGameDefinitionManager *, int, unsigned char **>(manager, index, &def) ||
        !def || *reinterpret_cast<uintptr_t *>(def) != expressionVtable) {
      LogWarning("Expression definition %s was not found", HeroAbilities::expressions[i].definition);
      return false;
    }
    defs[i] = def;
    memcpy(&deeds[i], def + deed, sizeof(int));
    held[i] = def[extendable] != 0;
    memcpy(looks[i].animation, def + animations, sizeof(looks[i].animation));
    memcpy(looks[i].sound, def + sounds, sizeof(looks[i].sound));
  }
  return true;
}

void Apply() {
  for (int i = ExpressionRule::first; i < numExpressions; ++i) {
    const int value = ExpressionRule::Deed(deeds, numExpressions, i, reaction[i].value);
    memcpy(defs[i] + deed, &value, sizeof(value));
    const Look &look = looks[ExpressionRule::Gesture(held, numExpressions, i, gesture[i].value)];
    memcpy(defs[i] + animations, look.animation, sizeof(look.animation));
    memcpy(defs[i] + sounds, look.sound, sizeof(look.sound));
  }
}

void Choose(Choice &choice, int expression, const char *what, int value) {
  if (!ExpressionRule::Tunable(expression, numExpressions) || choice.value == value)
    return;
  choice.value = value;
  Save(expression, what, value);
  changed = true;
}

} // namespace

bool Failed() { return failed; }

bool Ready() {
  asked = true;
  return ready;
}

bool Prepare() {
  asked = true;
  Update(false);
  return ready;
}

bool Reacts(int expression) {
  return ready && ExpressionRule::Tunable(expression, numExpressions) && deeds[expression] != 0;
}

bool Gestures(int expression) {
  return ready && ExpressionRule::Tunable(expression, numExpressions) && !held[expression];
}

int Reaction(int expression) { return reaction[expression].value; }

void SetReaction(int expression, int choice) {
  Choose(reaction[expression], expression, "reaction", choice);
}

int Gesture(int expression) { return gesture[expression].value; }

void SetGesture(int expression, int choice) {
  Choose(gesture[expression], expression, "gesture", choice);
}

bool AnyChosen(int expression) {
  for (int i = 0; i < numExpressions; ++i)
    if ((expression < 0 || i == expression) && (reaction[i].value != own || gesture[i].value != own))
      return true;
  return false;
}

void Reset(int expression) {
  for (int i = ExpressionRule::first; i < numExpressions; ++i) {
    if (expression >= 0 && i != expression)
      continue;
    SetReaction(i, own);
    SetGesture(i, own);
  }
}

void Update(bool loading) {
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    Load();
  }
  CGameDefinitionManager *manager = CGameDefinitionManager::GetDefinitionManager();
  if (loading || failed || !asked || !manager)
    return;
  if (!ready) {
    if (!ReadDefs(manager)) {
      failed = true;
      LogWarning("Expression definitions were not found in this Fable.exe");
      return;
    }
    ready = true;
  }
  if (changed.exchange(false))
    Apply();
}

} // namespace ExpressionTuning
