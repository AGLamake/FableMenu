#pragma once
#include "LuaTasks.h"

// on("death"): the handlers are told of a creature that dies, before the game
// deals with it. Game thread only.
namespace LuaDeath {

// Installs the hook for the handlers of this state; false if it can't be
bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler);
// The hook is taken off, nothing of the state is used after it
void Disable();
// While the mod runs Lua itself, deaths it causes are not told
void SetBusy(bool busy);

} // namespace LuaDeath
