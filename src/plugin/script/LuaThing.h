#pragma once
#include "LuaSandbox.h"
#include "LuaTasks.h"
#include <string>

class CThing;

// Things of the world in Lua: the hero, the world and what world.find returns.
// A thing is held by the game's weak pointer and dies with its world. Game
// thread only.
namespace LuaThing {

// Adds the hero and world globals
void Install(lua_State *L);
// Every handle made before is gone, called when a load starts
void NewWorld();

// of the loaded world: the name of the region, "" if unknown, and the hour
// of the day from 0 to 23, -1 if unknown
std::string RegionName();
int Hour();

// what on("use") needs to know of a thing
LuaTasks::Use Describe(CThing *thing);

// nil for a null thing
void Push(lua_State *L, CThing *thing);
// The thing at idx, a Lua error if it is not one or it is gone
CThing *Check(lua_State *L, int idx);

} // namespace LuaThing
