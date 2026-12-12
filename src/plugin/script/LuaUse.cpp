#include "LuaUse.h"
#include "LuaHost.h"
#include "../../fable/GameAccess.h"
#include "../menu/MenuCommon.h"

namespace LuaUse {

namespace {

// CCreatureAction_UseObject::PerformAction: the moment the creature at +8 uses
// the thing at +0xA8. The game then runs the quest hook or the action of the thing
const uintptr_t performUse = 0x69FE60;

using PerformFn = void(__fastcall *)(void *, int);
PerformFn original = nullptr;

CThing *Pointed(void *pointer) { return CallMethodAndReturn<CThing *, 0xA01B50, void *>(pointer); }

// quests watch such things, they are left to the game
bool HeldByQuest(CThing *thing) {
  return thing->HasTC(TCI_ENTITY_EVENTS) || thing->HasTC(TCI_ACTION_USE_SCRIPTED_HOOK);
}

void __fastcall Perform(void *action, int edx) {
  CThing *user = Pointed(static_cast<char *>(action) + 8);
  CThing *thing = Pointed(static_cast<char *>(action) + 0xA8);
  if (user && thing && user == Game::Hero() && LuaHost::ThingUsed(thing)) {
    if (!HeldByQuest(thing))
      return;
    LuaHost::Print(LuaHost::LineKind::Info, "%s",
                   GetLang()
                       .ReadString("Console", "con_use_quest", "a quest watches this thing, the game's action stays")
                       .c_str());
  }
  original(action, edx);
}

} // namespace

bool Install() {
  static bool failed = false;
  if (original)
    return true;
  if (failed)
    return false;
  void *entry = reinterpret_cast<void *>(performUse);
  failed = true;
  if (Memory::MemEquals(performUse, {0x83, 0xec, 0x08, 0x53, 0x56, 0x8b, 0xf1, 0x57}) &&
      MH_CreateHook(entry, reinterpret_cast<void *>(&Perform), reinterpret_cast<void **>(&original)) == MH_OK) {
    if (MH_EnableHook(entry) == MH_OK) {
      failed = false;
    } else {
      MH_RemoveHook(entry);
      original = nullptr;
    }
  }
  return !failed;
}

} // namespace LuaUse
