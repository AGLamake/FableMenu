#pragma once

class CWorld;

// A carryable item shown in the hero's left hand. It is only for looks: the
// item leaves the hand whenever the game puts something into the hero's hands,
// before every save and on region change, and comes back once the hands are
// free again.
namespace HeroHands {

struct Item {
  const char *object;
  const char *name;
};

extern const Item items[];
extern const int numItems;

// a mesh shown on a carried prop instead of its own
struct Look {
  unsigned int mesh;
  const char *key;
  const char *name;
};

extern const Look shields[];
extern const int numShields;

extern const Look props[];
extern const int numProps;

enum class Status { Off, Shown, Waiting, Failed, Unavailable };

// Call once at the start: things in a hand that came from no inventory, also
// those given to other characters
void GuardItems();

// -1 removes the item
void Request(int item);
// a shield or melee weapon mesh, only for looks
void RequestLook(unsigned int mesh);
// -1 while a look is chosen
int Requested();
unsigned int RequestedLook();
Status GetStatus();

void Update(CWorld *wrld);

} // namespace HeroHands
