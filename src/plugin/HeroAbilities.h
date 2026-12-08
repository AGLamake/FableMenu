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
void Update(CThing *hero, bool loading);

} // namespace HeroAbilities
