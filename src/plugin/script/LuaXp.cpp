#include "LuaXp.h"
#include "../../fable/GameAccess.h"
#include "../../gui/log.h"
#include "../menu/MenuCommon.h"
#include <cmath>

namespace LuaXp {

namespace {

// CTCHeroExperience: AddExperience for the general one and
// AddTrainableStatExperience for strength, skill and will. The game still
// multiplies the amount after the hook
constexpr uintptr_t addGeneral = 0x6D77C0;
constexpr uintptr_t addStat = 0x6D8300;
// the multiplied sum has to fit the game's counters
const int maxAmount = 10000000;
const char *const statNames[] = {"strength", "skill", "will"};

using GeneralFn = void(__fastcall *)(void *, int, long);
using StatFn = void(__fastcall *)(void *, int, int, long);
GeneralFn originalGeneral = nullptr;
StatFn originalStat = nullptr;

lua_State *state = nullptr;
LuaTasks::Scheduler *tasks = nullptr;
DWORD gameThread = 0;
bool busy = false;
bool failed = false;

struct Info {
  const char *kind;
  long amount;
};

// e, under lua_pcall: making the strings can run out of memory
int MakeEvent(lua_State *L) {
  const Info &info = *static_cast<const Info *>(lua_touserdata(L, 1));
  lua_createtable(L, 0, 3);
  lua_pushstring(L, info.kind);
  lua_setfield(L, -2, "kind");
  lua_pushinteger(L, info.amount);
  lua_setfield(L, -2, "amount");
  lua_pushboolean(L, 0);
  lua_setfield(L, -2, "cancel");
  return 1;
}

// what the handlers left in e, without its metamethods
void ReadEvent(lua_State *L, long &amount, bool &cancel) {
  lua_pushliteral(L, "amount");
  if (lua_rawget(L, -2) == LUA_TNUMBER) {
    const double value = lua_tonumber(L, -1);
    if (std::isfinite(value) && value != amount && value >= 0 && value <= maxAmount)
      amount = static_cast<long>(value + 0.5);
  }
  lua_pop(L, 1);
  lua_pushliteral(L, "cancel");
  lua_rawget(L, -2);
  cancel = lua_toboolean(L, -1) != 0;
  lua_pop(L, 1);
}

// false if nothing is to be gained
bool Ask(const char *kind, long &amount) {
  CWorld *world = Game::World();
  if (!state || busy || GetCurrentThreadId() != gameThread || !world || world->isLoadSave() || !tasks->Has("xp"))
    return true;
  const int top = lua_gettop(state);
  if (!lua_checkstack(state, 8))
    return true;
  Info info = {kind, amount};
  bool cancel = false;
  busy = true;
  lua_pushcfunction(state, MakeEvent);
  lua_pushlightuserdata(state, &info);
  if (LuaSandbox::Call(state, 1, 1)) {
    lua_pushvalue(state, -1);
    // one handler failing leaves the experience to the game
    if (tasks->Emit("xp", 1))
      ReadEvent(state, amount, cancel);
  }
  lua_settop(state, top);
  busy = false;
  return !cancel;
}

void __fastcall AddGeneral(void *experience, int edx, long amount) {
  if (Ask("general", amount))
    originalGeneral(experience, edx, amount);
}

void __fastcall AddStat(void *experience, int edx, int category, long amount) {
  if (category < 0 || category >= 3 || Ask(statNames[category], amount))
    originalStat(experience, edx, category, amount);
}

bool Create() {
  static bool created = false;
  if (created)
    return true;
  if (!Memory::MemEquals(addGeneral, {0x53, 0x55, 0x56, 0x8b, 0xf1, 0x8a, 0x46, 0x3c}) ||
      !Memory::MemEquals(addStat, {0x56, 0x8b, 0xf1, 0x8a, 0x46, 0x3c, 0x84, 0xc0}))
    return false;
  if (MH_CreateHook(reinterpret_cast<void *>(addGeneral), reinterpret_cast<void *>(&AddGeneral),
                    reinterpret_cast<void **>(&originalGeneral)) != MH_OK)
    return false;
  if (MH_CreateHook(reinterpret_cast<void *>(addStat), reinterpret_cast<void *>(&AddStat),
                    reinterpret_cast<void **>(&originalStat)) != MH_OK) {
    MH_RemoveHook(reinterpret_cast<void *>(addGeneral));
    return false;
  }
  created = true;
  return true;
}

// enabling what is enabled already is no failure
bool Hook(uintptr_t address) {
  const MH_STATUS status = MH_EnableHook(reinterpret_cast<void *>(address));
  return status == MH_OK || status == MH_ERROR_ENABLED;
}

void Unhook() {
  MH_DisableHook(reinterpret_cast<void *>(addGeneral));
  MH_DisableHook(reinterpret_cast<void *>(addStat));
}

} // namespace

bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler) {
  if (failed)
    return false;
  if (!Create() || !Hook(addGeneral) || !Hook(addStat)) {
    Unhook();
    failed = true;
    LogWarning("Experience code does not match this Fable.exe, experience is not watched");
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
  Unhook();
  state = nullptr;
  tasks = nullptr;
}

void SetBusy(bool value) { busy = value; }

} // namespace LuaXp
