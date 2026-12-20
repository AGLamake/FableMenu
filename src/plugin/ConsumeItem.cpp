#include "ConsumeItem.h"

#include "../fable/Thing.h"
#include "../gui/log.h"

namespace ConsumeItem {

// OnActionUse of the food and of the potion, slot 28 of their tables in the
// Steam Fable.exe. Both take the hero and remove the item.
static const unsigned foodUse = 0x7EDA90;
static const unsigned potionUse = 0x7EDD60;
static const int useSlot = 28;

using UseFn = void(__thiscall *)(void *, CThing *);

bool Use(CThing *hero, const char *object) {
  if (!hero)
    return false;
  const int id = CThing::GetThingID(const_cast<char *>(object));
  if (id <= 0) {
    LogWarning("Item %s not found", object);
    return false;
  }
  CVector pos = *hero->GetPosition();
  CThing *thing = CreateThing(id, &pos, 0, 0, 0, (char *)"obj");
  if (!thing)
    return false;
  void *use = thing->HasTC(TCI_CARRIED_ON_ACTION_USE) ? thing->GetTC(TCI_CARRIED_ON_ACTION_USE) : nullptr;
  void **table = use ? *reinterpret_cast<void ***>(use) : nullptr;
  const unsigned fn = table ? reinterpret_cast<unsigned>(table[useSlot]) : 0;
  if (fn != foodUse && fn != potionUse) {
    LogWarning("Item %s can't be eaten or drunk", object);
    thing->Kill(false);
    return false;
  }
  reinterpret_cast<UseFn>(fn)(use, hero);
  return true;
}

}
