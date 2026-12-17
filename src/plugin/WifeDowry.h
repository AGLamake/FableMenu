#pragma once
#include "WifeDowryRule.h"
#include <cstdint>

class CThing;

// The gold a spouse brings. The sum is in a definition that several kinds of
// characters share: it can be changed for the whole group, or one character can
// have an own sum or take the sum of another group. The changes are kept in the
// user settings.
namespace WifeDowry {

struct Group {
  int number;
  int original;
  int sum;
  // 0 if this character can't have a dowry of its own
  uint64_t uid;
  WifeDowryRule::Choice own;
};

void Install();
// false if the character has no dowry in its definition
bool Find(CThing *creature, Group &group);
// -1 takes the change away
void Set(const Group &group, int sum);
// for this character only, Choice::None takes it away
void SetOwn(const Group &group, const WifeDowryRule::Choice &choice);
// what another group gives now
int GroupSum(int number);

} // namespace WifeDowry
