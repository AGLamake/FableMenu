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

enum class Status { Off, Shown, Waiting, Failed, Unavailable };

// -1 removes the item
void Request(int item);
int Requested();
Status GetStatus();

void Update(CWorld *wrld);

} // namespace HeroHands
