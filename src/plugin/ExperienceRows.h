#pragma once

// The game's level up window: three columns, the rows of each in its order

namespace ExperienceRows {

enum Group { strengthStats, skillStats, willStats, attackSpells, surroundSpells, physicalSpells, otherSpells, numGroups };

struct Row {
  Group group;
  // a trainable stat, or else an ability
  bool stat;
  // EHeroTrainableStatType, or the ability counted from zero
  int index;
};

constexpr int magicPower = 9;
constexpr int numRows = 26;

constexpr Row rows[numRows] = {
    {strengthStats, true, 0},    {strengthStats, true, 1},    {strengthStats, true, 2},
    {skillStats, true, 3},       {skillStats, true, 4},       {skillStats, true, 5},
    {willStats, true, magicPower},
    {attackSpells, false, 2},    {attackSpells, false, 15},   {attackSpells, false, 11},
    {attackSpells, false, 8},    {attackSpells, false, 10},   {attackSpells, false, 17},
    {attackSpells, false, 18},
    {surroundSpells, false, 0},  {surroundSpells, false, 4},  {surroundSpells, false, 1},
    {surroundSpells, false, 5},  {surroundSpells, false, 9},
    {physicalSpells, false, 3},  {physicalSpells, false, 7},  {physicalSpells, false, 12},
    {physicalSpells, false, 13}, {physicalSpells, false, 14}, {physicalSpells, false, 16},
    // Raise Dead can't be bought in the game
    {otherSpells, false, 6},
};

constexpr int numColumns = 3;

constexpr int ColumnOf(Group group) { return group == strengthStats ? 0 : group == skillStats ? 1 : 2; }

// a category's experience is spent first, then the general one
inline bool CanPay(int price, int pool, int general) {
  return price >= 0 && static_cast<long long>(pool) + general >= price;
}

inline int Refund(int pool, int price, int limit) {
  if (price <= 0)
    return pool;
  const long long sum = static_cast<long long>(pool) + price;
  return sum > limit ? limit : static_cast<int>(sum);
}

} // namespace ExperienceRows
