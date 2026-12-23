#pragma once
#include "OrderRule.h"
#include "../fable/FCore.h"

class CThing;
class CWorld;

// Sends a character somewhere and has it do something there, by the list of
// actions the scripts of the quests lead creatures with. While the list has
// something in it the mind of the character waits
namespace CreatureOrders {

struct Order {
  // whether to walk first
  bool go = false;
  CVector to = {0, 0, 0};
  OrderRule::Gait gait = OrderRule::walk;
  int deed = 0;
  // nothing of its own, a fight either, takes the character away from the order
  bool focused = true;
};

struct Offer {
  // false until the next update of the world has looked at the character
  bool ready = false;
  // a bit for each of OrderRule::deeds
  unsigned deeds = 0;
  // a quest leads it
  bool scripted = false;
};

struct Status {
  OrderRule::Stage stage = OrderRule::Stage::Over;
  OrderRule::End end = OrderRule::End::None;
  int deed = 0;
};

// false for what has no such list, no legs or another Fable.exe
bool Can(CThing *creature);
Offer Offered(CThing *creature);
Status Of(CThing *creature);

// these from the update of the world
void Give(CThing *creature, const Order &order);
void Release(CThing *creature);
void Update(CWorld *wrld);

} // namespace CreatureOrders
