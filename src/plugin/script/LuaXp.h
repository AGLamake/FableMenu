#pragma once
#include "LuaTasks.h"

// on("xp"): the handlers get the experience the hero is about to gain and may
// change its amount or cancel it. Game thread only.
namespace LuaXp {

// Installs the hooks for the handlers of this state; false if it can't be
bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler);
// The hooks are taken off, nothing of the state is used after it
void Disable();
// While the mod runs Lua itself, experience it gives is not told
void SetBusy(bool busy);

} // namespace LuaXp
