#pragma once
#include "LuaSandbox.h"
#include "api/ApiObjects.h"
#include "LuaTasks.h"
#include <string>

class CThing;

// Things of the world in Lua: what stands behind the Thing objects of the API.
// A thing is held by the game's weak pointer and dies with its world. Game
// thread only.
namespace LuaThing {

// Every handle made before is gone, called when a load starts
void NewWorld();

// of the loaded world: the name of the region, "" if unknown, and the hour
// of the day from 0 to 23, -1 if unknown
std::string RegionName();
int Hour();

// what on("use") needs to know of a thing
LuaTasks::Use Describe(CThing *thing);
std::string DefName(CThing *thing);

// a Creature, a Building or a Thing unless another class is asked for, nil for a null thing
void Push(lua_State *L, CThing *thing, const char *cls = nullptr);
// for == and tostring of the objects
bool Same(const Api::Object &first, const Api::Object &second);
std::string Text(const Api::Object &object);
// The thing at idx, a Lua error if it is not one or it is gone
CThing *Check(lua_State *L, int idx);
// the same, null for anything that is not a live thing
CThing *Find(lua_State *L, int idx);

// what the script set, the game has no getter for it
bool Killable(lua_State *L, int idx);
void SetKillable(lua_State *L, int idx, bool killable);

} // namespace LuaThing
