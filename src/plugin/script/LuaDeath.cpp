#include "LuaDeath.h"
#include "LuaThing.h"
#include "../../fable/GameAccess.h"
#include "../../gui/log.h"
#include "../menu/MenuCommon.h"

namespace LuaDeath {

namespace {

// CThingCreatureBase::OnDie, the hero and every other creature end up in it
constexpr uintptr_t onDie = 0x663F50;
// the creature that attacked this one last, a pointer the game clears itself
const int attackedBy = 0xF4;

using OnDieFn = void(__fastcall *)(CThing *, int);
OnDieFn original = nullptr;

lua_State *state = nullptr;
LuaTasks::Scheduler *tasks = nullptr;
DWORD gameThread = 0;
bool busy = false;
bool failed = false;

struct Info {
  CThing *target;
  CThing *killer;
};

// e, under lua_pcall: making the objects can run out of memory
int MakeEvent(lua_State *L) {
  const Info &info = *static_cast<const Info *>(lua_touserdata(L, 1));
  lua_createtable(L, 0, 2);
  LuaThing::Push(L, info.target);
  lua_setfield(L, -2, "target");
  LuaThing::Push(L, info.killer);
  lua_setfield(L, -2, "killer");
  return 1;
}

void Tell(Info &info) {
  const int top = lua_gettop(state);
  if (!lua_checkstack(state, 8))
    return;
  lua_pushcfunction(state, MakeEvent);
  lua_pushlightuserdata(state, &info);
  if (LuaSandbox::Call(state, 1, 1))
    tasks->Emit("death", 1);
  lua_settop(state, top);
}

CThing *Attacker(CThing *creature) {
  void *pointer = reinterpret_cast<char *>(creature) + attackedBy;
  CThing *attacker = CallMethodAndReturn<CThing *, 0xA01B50, void *>(pointer);
  // one that is being removed is of no use
  return attacker && !(reinterpret_cast<unsigned char *>(attacker)[0x91] & 1) ? attacker : nullptr;
}

void __fastcall OnDie(CThing *creature, int edx) {
  CWorld *world = Game::World();
  if (state && !busy && creature && GetCurrentThreadId() == gameThread && world && !world->isLoadSave() &&
      tasks->Has("death")) {
    Info info = {creature, Attacker(creature)};
    busy = true;
    Tell(info);
    busy = false;
  }
  original(creature, edx);
}

bool Create() {
  if (original)
    return true;
  if (!Memory::MemEquals(onDie, {0x83, 0xec, 0x10, 0x53, 0x55, 0x56, 0x33, 0xdb}))
    return false;
  return MH_CreateHook(reinterpret_cast<void *>(onDie), reinterpret_cast<void *>(&OnDie),
                       reinterpret_cast<void **>(&original)) == MH_OK;
}

} // namespace

bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler) {
  if (failed)
    return false;
  // enabling what is enabled already is no failure
  const MH_STATUS status = Create() ? MH_EnableHook(reinterpret_cast<void *>(onDie)) : MH_ERROR_NOT_CREATED;
  if (status != MH_OK && status != MH_ERROR_ENABLED) {
    failed = true;
    LogWarning("Death code does not match this Fable.exe, deaths are not watched");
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
  MH_DisableHook(reinterpret_cast<void *>(onDie));
  state = nullptr;
  tasks = nullptr;
}

void SetBusy(bool value) { busy = value; }

} // namespace LuaDeath
