#pragma once
#include "LuaTasks.h"

// on("pickup"): the handlers are told of a thing that goes from the world into
// an inventory, before it does, and may leave it where it is. Game thread only.
namespace LuaPickup {

// Installs the hook for the handlers of this state; false if it can't be
bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler);
// The hook is taken off, nothing of the state is used after it
void Disable();

} // namespace LuaPickup
