#pragma once

class CThing;

namespace HeroAbilities {

struct Entry {
  const char *definition;
  const char *object;
  const char *name;
};

// abilities[i] is EHeroAbility i + 1
constexpr int numAbilities = 19;
// the ones with options of their own
constexpr int summonSpell = 9;
constexpr int assassinRush = 12;
constexpr int ghostSword = 14;
constexpr int numExpressions = 38;
extern const Entry abilities[numAbilities];
extern const Entry expressions[numExpressions];

struct State {
  bool available = false;
  bool busy = false;
  bool ability[numAbilities] = {};
  int level[numAbilities] = {};
  int maxLevel[numAbilities] = {};
  bool expression[numExpressions] = {};
};

State GetState();
bool RequestAbility(int index, bool learn);
bool RequestExpression(int index);
// counted from zero
bool RequestLevel(int index, int level);
// the state is read only for the open menu, a request is carried out either way
void Update(CThing *hero, bool loading, bool menuOpen);

} // namespace HeroAbilities
