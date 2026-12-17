#pragma once

// What one expression of the hero may borrow from another, by their places in
// HeroAbilities::expressions
namespace ExpressionRule {

// follow, wait and the three thieving ones are commands and scripts
constexpr int first = 5;
// the choices besides the places
constexpr int own = -2;
constexpr int none = -1;

inline bool Tunable(int expression, int count) {
  return expression >= first && expression < count;
}

// the deed people see when the expression is made
inline int Deed(const int *deeds, int count, int expression, int choice) {
  if (choice == none)
    return 0;
  if (Tunable(choice, count) && deeds[choice])
    return deeds[choice];
  return deeds[expression];
}

// whose animation and voice are played; the ones held on a button are kept
inline int Gesture(const bool *held, int count, int expression, int choice) {
  return Tunable(choice, count) && !held[expression] && !held[choice] ? choice : expression;
}

} // namespace ExpressionRule
