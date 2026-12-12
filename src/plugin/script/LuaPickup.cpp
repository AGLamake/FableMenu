#include "LuaPickup.h"
#include "LuaThing.h"
#include "../../fable/GameAccess.h"
#include "../../gui/log.h"
#include "../menu/MenuCommon.h"

namespace LuaPickup {

namespace {

// CCreatureAction_AddRealObjectToInventory::PerformAction: the creature at +8
// puts the thing at +0xA8 away. Without the call the thing stays where it is
constexpr uintptr_t performPickup = 0x844B40;

using PerformFn = void(__fastcall *)(void *, int);
PerformFn original = nullptr;

lua_State *state = nullptr;
LuaTasks::Scheduler *tasks = nullptr;
DWORD gameThread = 0;
bool busy = false;
bool failed = false;

struct Info {
  CThing *item;
  CThing *creature;
};

// one that is being removed is of no use
CThing *Pointed(void *pointer) {
  CThing *thing = CallMethodAndReturn<CThing *, 0xA01B50, void *>(pointer);
  return thing && !(reinterpret_cast<unsigned char *>(thing)[0x91] & 1) ? thing : nullptr;
}

// e, under lua_pcall: making the objects can run out of memory
int MakeEvent(lua_State *L) {
  const Info &info = *static_cast<const Info *>(lua_touserdata(L, 1));
  lua_createtable(L, 0, 3);
  LuaThing::Push(L, info.item);
  lua_setfield(L, -2, "item");
  LuaThing::Push(L, info.creature);
  lua_setfield(L, -2, "creature");
  lua_pushboolean(L, 0);
  lua_setfield(L, -2, "cancel");
  return 1;
}

// true if the handlers cancelled it
bool Cancelled(Info &info) {
  const int top = lua_gettop(state);
  if (!lua_checkstack(state, 8))
    return false;
  lua_pushcfunction(state, MakeEvent);
  lua_pushlightuserdata(state, &info);
  if (!LuaSandbox::Call(state, 1, 1))
    return false;
  lua_pushvalue(state, -1);
  bool cancel = false;
  // one handler failing leaves the thing to the game
  if (tasks->Emit("pickup", 1)) {
    lua_pushliteral(state, "cancel");
    lua_rawget(state, -2);
    cancel = lua_toboolean(state, -1) != 0;
  }
  lua_settop(state, top);
  return cancel;
}

void __fastcall Perform(void *action, int edx) {
  CWorld *world = Game::World();
  if (state && !busy && GetCurrentThreadId() == gameThread && world && !world->isLoadSave() && tasks->Has("pickup")) {
    Info info = {Pointed(static_cast<char *>(action) + 0xA8), Pointed(static_cast<char *>(action) + 8)};
    // the game only acts for a creature with an inventory
    if (info.item && info.creature && (*reinterpret_cast<int *>(reinterpret_cast<char *>(info.creature) + 0x38) & 0x800)) {
      busy = true;
      const bool cancel = Cancelled(info);
      busy = false;
      if (cancel)
        return;
    }
  }
  original(action, edx);
}

bool Create() {
  if (original)
    return true;
  if (!Memory::MemEquals(performPickup, {0x51, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0xbe, 0xa8}))
    return false;
  return MH_CreateHook(reinterpret_cast<void *>(performPickup), reinterpret_cast<void *>(&Perform),
                       reinterpret_cast<void **>(&original)) == MH_OK;
}

} // namespace

bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler) {
  if (failed)
    return false;
  // enabling what is enabled already is no failure
  const MH_STATUS status = Create() ? MH_EnableHook(reinterpret_cast<void *>(performPickup)) : MH_ERROR_NOT_CREATED;
  if (status != MH_OK && status != MH_ERROR_ENABLED) {
    failed = true;
    LogWarning("Pickup code does not match this Fable.exe, pickups are not watched");
    return false;
  }
  state = L;
  tasks = &scheduler;
  gameThread = GetCurrentThreadId();
  return true;
}

void Disable() {
  if (!state)
    return;
  MH_DisableHook(reinterpret_cast<void *>(performPickup));
  state = nullptr;
  tasks = nullptr;
}

} // namespace LuaPickup
