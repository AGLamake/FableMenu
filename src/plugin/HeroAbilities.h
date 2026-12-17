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
constexpr int shieldSpell = 3;
constexpr int assassinRush = 12;
constexpr int ghostSword = 14;
constexpr int numExpressions = 38;
extern const Entry abilities[numAbilities];
extern const Entry expressions[numExpressions];

// EHeroTrainableStatType goes up to the magic power
constexpr int numStats = 10;

// A row of the level up window
struct Rank {
  // as the game shows it: zero is not learned, or the first level of a stat
  int level = 0;
  int top = 0;
  // of the next level, -1 at the top
  int price = -1;
  // paid for the levels the hero has
  int spent = 0;
  int category = 0;
};

struct Experience {
  bool available = false;
  int general = 0;
  int pool[3] = {};
  Rank stat[numStats];
  Rank ability[numAbilities];
};

struct State {
  bool available = false;
  bool busy = false;
  bool ability[numAbilities] = {};
  int level[numAbilities] = {};
  int maxLevel[numAbilities] = {};
  bool expression[numExpressions] = {};
  Experience experience;
};

State GetState();
bool RequestAbility(int index, bool learn);
bool RequestExpression(int index);
// counted from zero
bool RequestLevel(int index, int level);
// one level up (+1) or down (-1), pay spends and returns experience as the game does
bool RequestStep(bool stat, int index, int step, bool pay);
// the state is read only for the open menu, a request is carried out either way
void Update(CThing *hero, bool loading, bool menuOpen);

// The same at once, for the game thread. False if this Fable.exe differs or
// the hero is not there.
bool Read(CThing *hero, State &state);
bool Learn(CThing *hero, int ability);
bool LearnExpression(CThing *hero, int index);
// nothing happens past the ends or without the experience to pay
bool Step(CThing *hero, bool stat, int index, int step, bool pay);

} // namespace HeroAbilities
