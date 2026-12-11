#pragma once

// How many items of one kind the hero can carry
namespace ItemLimitRule {

constexpr int raised = 999999;

// The game stops at 9999 items that are meant to stack. The resurrection phial
// and the black rose stack too but have lower limits of their own; weapons,
// clothes and quest items also have low ones and keep them.
inline int Limit(int own, bool stacks) { return own == 9999 || (stacks && own > 0) ? raised : own; }

// the game adds prices up in 32 bits and keeps at most 9999999 gold
inline int TotalPrice(int price, int count) {
  constexpr long long most = 1000000000;
  const long long total = (long long)price * count;
  return (int)(total < most ? total : most);
}

} // namespace ItemLimitRule
