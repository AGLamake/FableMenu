#pragma once
#include "LuaTasks.h"

// The events of on() that are found by looking at the game: region, hour,
// hero_death, quest and combat. Only what has a handler is looked at. Game
// thread only.
namespace LuaEvents {

// Every frame while the world is there
void Update(lua_State *L, LuaTasks::Scheduler &scheduler, float seconds);
// The next look starts over, after a load
void Forget();

} // namespace LuaEvents
