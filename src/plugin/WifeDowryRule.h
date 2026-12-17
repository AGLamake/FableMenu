#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

// How a changed dowry is kept in the user settings
namespace WifeDowryRule {

// every dowry definition of the game, by its number
struct GameGroup {
  int number;
  int sum;
};

const GameGroup gameGroups[] = {{8943, 1000},  {10838, 15000}, {10842, 15000}, {11011, 500}, {11043, 2000},
                                {11061, 250},  {11084, 5000},  {11090, 0},     {11099, 100}, {11117, 10}};

// -1 if the game has no such group
inline int GameSum(int number) {
  for (const GameGroup &group : gameGroups)
    if (group.number == number)
      return group.sum;
  return -1;
}

// the sum of the game is part of the key: a change made for other game data
// does not land on a group that happens to have the same number
inline std::string Key(int group, int original) {
  return "group." + std::to_string(group) + "." + std::to_string(original);
}

// -1 for no change
inline int Parse(const std::string &value, int most) {
  if (value.empty())
    return -1;
  char *end = nullptr;
  const long sum = strtol(value.c_str(), &end, 10);
  return *end || sum < 0 || sum > most ? -1 : (int)sum;
}

// one character, told apart by the uid. The group keeps a number reused by
// another savegame from landing on a character of another kind.
inline std::string SpouseKey(uint64_t uid, int group, int original) {
  char hex[17];
  snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(uid));
  return std::string("spouse.") + hex + "." + std::to_string(group) + "." + std::to_string(original);
}

// what one character has in place of the sum of the group
struct Choice {
  enum Kind { None, Sum, OtherGroup };
  Kind kind;
  // the sum, or the number of the other group
  int value;
};

inline Choice ParseChoice(const std::string &text, int most) {
  if (text.size() > 1 && (text[0] == 's' || text[0] == 'g')) {
    const int value = Parse(text.substr(1), text[0] == 's' ? most : 0x7FFFFFFF);
    if (value >= 0 && text[0] == 's')
      return {Choice::Sum, value};
    if (value >= 0 && GameSum(value) >= 0)
      return {Choice::OtherGroup, value};
  }
  return {Choice::None, 0};
}

inline std::string Format(const Choice &choice) {
  if (choice.kind == Choice::None)
    return "";
  return (choice.kind == Choice::Sum ? "s" : "g") + std::to_string(choice.value);
}

// groupSum tells the sum of another group
template <class GroupSum> int Paid(int ownSum, const Choice &choice, GroupSum groupSum) {
  if (choice.kind == Choice::Sum)
    return choice.value;
  return choice.kind == Choice::OtherGroup ? groupSum(choice.value) : ownSum;
}

} // namespace WifeDowryRule
