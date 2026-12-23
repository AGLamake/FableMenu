#include "DrinkAnimation.h"

#include "Settings.h"
#include "../fable/FCore.h"
#include "../fable/GameAccess.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../helper/InstallHook.h"
#include "../utils/MemoryMgr.h"
#include "../core.h"
#include <cstring>

namespace DrinkAnimation {
namespace {

// OnActionUse of the potion: applies its effect and removes it
constexpr unsigned int potionUse = 0x7EDD60;
// CCreatureAction_Drink(creature, item), does the same once the animation ends
constexpr unsigned int drinkAction = 0x843510;
// where the use of a drink such as beer starts that action
constexpr unsigned int drinkStart = 0x7ED3EC;
constexpr unsigned int setCurrentAction = 0x6644F0;
constexpr unsigned int getPointed = 0xA01B50;
// the drink inside CCreatureAction_Drink
constexpr unsigned int actionItem = 0xA8;

using UseFn = void(__thiscall *)(void *, CThing *);
UseFn originalUse = nullptr;

bool Drink(CThing *hero, CThing *potion) {
  // the phial brings the hero back, it has to work at once
  CDefString name = potion->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, name.tablePos);
  const char *def = buffer.GetStringData();
  if (!def || strstr(def, "RESURRECTION"))
    return false;
  void *action = GameMalloc(GameSize::CreatureAction);
  if (!action)
    return false;
  CallMethod<drinkAction, void *, CThing *, CThing *>(action, hero, potion);
  // the game copies it, and says no while the hero is busy
  return hero->SetCurrentAction((CTCBase *)action);
}

void __fastcall Use(void *component, void *, CThing *hero) {
  CThing *potion = static_cast<CTCBase *>(component)->m_pParentThing;
  if (SettingsMgr->bDrinkAnimation && potion && hero && hero == Game::Hero()) {
    const bool drinking = Drink(hero, potion);
    LogInfo("Drink animation: %s", drinking ? "started" : "not now, applied at once");
    if (drinking)
      return;
  }
  originalUse(component, hero);
}

// the same as the potion does: the effect and no drink left
bool __fastcall Start(CThing *creature, void *, CTCBase *action) {
  if (SettingsMgr->bQuickBeer && originalUse && creature == Game::Hero()) {
    CThing *item = CallMethodAndReturn<CThing *, getPointed, void *>(reinterpret_cast<char *>(action) + actionItem);
    if (item) {
      struct {
        void *vtable;
        CThing *parent;
      } use = {nullptr, item};
      originalUse(&use, creature);
      return true;
    }
  }
  return creature->SetCurrentAction(action);
}

void PatchStart() {
  const auto call = *reinterpret_cast<const int *>(drinkStart + 1);
  if (*reinterpret_cast<const unsigned char *>(drinkStart) != 0xE8 ||
      drinkStart + 5 + call != setCurrentAction) {
    LogWarning("Quick drink: the code does not match this Fable.exe");
    return;
  }
  DWORD old;
  VirtualProtect(reinterpret_cast<void *>(drinkStart), 5, PAGE_EXECUTE_READWRITE, &old);
  Memory::InjectHook(drinkStart, &Start);
  VirtualProtect(reinterpret_cast<void *>(drinkStart), 5, old, &old);
}

}

void Install() {
  static bool tried = false;
  if (tried)
    return;
  tried = true;
  if (!Memory::MemEquals(potionUse, {0x53, 0x56, 0x8B, 0x74, 0x24, 0x0C}) ||
      !Memory::MemEquals(drinkAction, {0x83, 0xEC, 0x0C, 0x56, 0x57})) {
    LogWarning("Drink animation: the code does not match this Fable.exe");
    return;
  }
  InstallHook("potion use", reinterpret_cast<void *>(potionUse), reinterpret_cast<void *>(&Use),
              reinterpret_cast<void **>(&originalUse));
  if (originalUse)
    PatchStart();
}

}
