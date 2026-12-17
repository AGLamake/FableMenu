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
// on the game thread, also with the menu closed
State Read(CThing *hero);
bool RequestAdd(int card);
bool RequestRemove(int card);
bool RequestRemoveAll();
// the state is read only for the open menu, a request is carried out either way
void Update(CThing *hero, bool loading, bool menuOpen);

} // namespace HeroTattoos
