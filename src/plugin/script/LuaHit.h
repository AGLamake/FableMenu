#pragma once
#include "LuaTasks.h"

// on("hit"): the handlers get each hit of a creature before the game does and
// may change its damage or cancel it. Game thread only.
namespace LuaHit {

// Installs the hook for the handlers of this state; false if it can't be
bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler);
// The hook is taken off, nothing of the state is used after it
void Disable();
// While the mod runs Lua itself, hits it causes go straight to the game
void SetBusy(bool busy);

} // namespace LuaHit
