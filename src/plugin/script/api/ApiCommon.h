#pragma once
#include "ApiObjects.h"
#include "ApiSpec.h"
#include "../LuaGuard.h"
#include "../../menu/MenuCommon.h"
#include "../../../fable/GameAccess.h"
#include <cmath>
#include <string>

// What the functions of the mod behind '@' share
namespace Api {

void RegisterThings();
void RegisterHero();
void RegisterLook();
void RegisterWorld();
void RegisterGame();
void RegisterCards();
void RegisterItems();

// the eyes of the set 'eyes': the id of a mesh and the mesh of an entry
std::string EyesId(unsigned int mesh);
unsigned int EyesMesh(int item);

// an error of each kind the game can answer with
inline int NoHero(lua_State *L) { return Fail(L, "no_hero", "api_no_hero", "there is no hero now"); }
inline int NoWorld(lua_State *L) { return Fail(L, "unavailable", "api_no_world", "there is no world now"); }
inline int Unavailable(lua_State *L) {
  return Fail(L, "unavailable", "api_no_version", "not available in this version of the game");
}
inline int Refused(lua_State *L) { return Fail(L, "busy", "api_game_busy", "the game can't do it now"); }
inline int Unknown(lua_State *L, const std::string &name) {
  return Fail(L, "not_found", "api_no_entry", "nothing named '%1'", name);
}

inline CThing *Hero(lua_State *L) {
  CThing *hero = Game::Hero();
  if (!hero)
    NoHero(L);
  return hero;
}

inline CWorld *World(lua_State *L) {
  CWorld *world = Game::World();
  if (!world)
    NoWorld(L);
  return world;
}

inline CGameScriptInterface *Script(lua_State *L) {
  CGameScriptInterface *script = World(L)->GetScriptInterface();
  if (!script)
    NoWorld(L);
  return script;
}

// runs the game function; a crash inside it becomes an error of the script.
// Nothing with a destructor may be held by the call itself.
bool RunGuarded(lua_State *L, const char *name, void (*call)(void *), void *data);

template <typename Call> void Guarded(lua_State *L, const char *name, Call call) {
  RunGuarded(L, name, [](void *data) { (*static_cast<Call *>(data))(); }, &call);
}

// the game reads text in the code page of Windows, Lua has UTF-8
std::string GameText(lua_State *L, int index, const char *name);

inline CVector GameVector(lua_State *L, int index, const char *name) {
  float value[3];
  Vector(L, index, name, value);
  CVector vector;
  vector.X = value[0];
  vector.Y = value[1];
  vector.Z = value[2];
  return vector;
}

// an optional field of the table of options at the index, left on the stack
inline bool Option(lua_State *L, int index, const char *name) {
  if (lua_isnoneornil(L, index))
    return false;
  luaL_checktype(L, index, LUA_TTABLE);
  lua_getfield(L, index, name);
  if (!lua_isnil(L, -1))
    return true;
  lua_pop(L, 1);
  return false;
}

inline bool Flag(lua_State *L, int index, const char *name, bool otherwise) {
  if (!Option(L, index, name))
    return otherwise;
  const bool value = lua_toboolean(L, -1) != 0;
  lua_pop(L, 1);
  return value;
}

inline double Field(lua_State *L, int index, const char *name, double otherwise) {
  if (!Option(L, index, name))
    return otherwise;
  const double value = Number(L, -1, name);
  lua_pop(L, 1);
  return value;
}

// lower case id of a definition of the game, without the prefix and suffix
std::string IdOf(const char *definition, const char *prefix, const char *suffix = "");

} // namespace Api
