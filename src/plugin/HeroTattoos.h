#pragma once
#include <vector>

class CThing;

namespace HeroTattoos {

struct Card {
  const char *object;
  const char *name;
};

extern const Card cards[];
extern const int numCards;

struct State {
  bool available = false;
  bool busy = false;
  std::vector<int> worn;
  int unknown = 0;
};

State GetState();
bool RequestAdd(int card);
bool RequestRemove(int card);
bool RequestRemoveAll();
void Update(CThing *hero, bool loading);

} // namespace HeroTattoos
