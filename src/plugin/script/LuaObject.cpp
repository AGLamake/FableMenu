#include "LuaObject.h"
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace LuaObject {

namespace {

Messages messages;
const char *const axes[] = {"x", "y", "z"};

int Error(lua_State *L, const std::string &format, const char *name) {
  char text[256];
  snprintf(text, sizeof(text), format.c_str(), name);
  return luaL_error(L, "%s", text);
}

// the property named by argument 2, an error if there is none
const Property &Find(lua_State *L) {
  const char *name = luaL_tolstring(L, 2, nullptr);
  lua_pop(L, 1);
  const Property *property = static_cast<const Property *>(lua_touserdata(L, lua_upvalueindex(1)));
  for (; property->name; property++) {
    if (strcmp(property->name, name) == 0)
      return *property;
  }
  Error(L, messages.noProperty, name);
  return *property;
}

int Index(lua_State *L) { return Find(L).get(L); }

int NewIndex(lua_State *L) {
  const Property &property = Find(L);
  if (!property.set)
    return Error(L, messages.readOnly, property.name);
  lua_remove(L, 2);
  property.set(L);
  return 0;
}

int PrintVector(lua_State *L) {
  char text[128];
  double value[3] = {};
  for (int i = 0; i < 3; i++) {
    lua_getfield(L, 1, axes[i]);
    value[i] = lua_tonumber(L, -1);
    lua_pop(L, 1);
  }
  snprintf(text, sizeof(text), "x=%.2f y=%.2f z=%.2f", value[0], value[1], value[2]);
  lua_pushstring(L, text);
  return 1;
}

} // namespace

void SetMessages(const Messages &texts) { messages = texts; }

void NewType(lua_State *L, const char *type, const Property *properties, lua_CFunction toString, lua_CFunction equals,
             lua_CFunction collect) {
  luaL_newmetatable(L, type);
  lua_pushlightuserdata(L, const_cast<Property *>(properties));
  lua_pushcclosure(L, Index, 1);
  lua_setfield(L, -2, "__index");
  lua_pushlightuserdata(L, const_cast<Property *>(properties));
  lua_pushcclosure(L, NewIndex, 1);
  lua_setfield(L, -2, "__newindex");
  const luaL_Reg events[] = {{"__tostring", toString}, {"__eq", equals}, {"__gc", collect}};
  for (const luaL_Reg &event : events) {
    if (event.func) {
      lua_pushcfunction(L, event.func);
      lua_setfield(L, -2, event.name);
    }
  }
  // scripts can't reach the metatable and break the object
  lua_pushstring(L, type);
  lua_setfield(L, -2, "__metatable");
  lua_pop(L, 1);
}

double CheckNumber(lua_State *L, const char *name) {
  if (lua_type(L, 2) != LUA_TNUMBER || !std::isfinite(lua_tonumber(L, 2)))
    Error(L, messages.needNumber, name);
  return lua_tonumber(L, 2);
}

int CheckInt(lua_State *L, const char *name) {
  const double value = CheckNumber(L, name);
  return value >= INT_MAX ? INT_MAX : value <= INT_MIN ? INT_MIN : static_cast<int>(value);
}

void PushVector(lua_State *L, float x, float y, float z) {
  const float value[] = {x, y, z};
  lua_createtable(L, 0, 3);
  for (int i = 0; i < 3; i++) {
    lua_pushnumber(L, value[i]);
    lua_setfield(L, -2, axes[i]);
  }
  if (luaL_newmetatable(L, "fm.vector")) {
    lua_pushcfunction(L, PrintVector);
    lua_setfield(L, -2, "__tostring");
  }
  lua_setmetatable(L, -2);
}

void CheckVector(lua_State *L, const char *name, float (&vector)[3]) { ReadVector(L, 2, name, vector); }

void ReadVector(lua_State *L, int index, const char *name, float (&vector)[3]) {
  if (!lua_istable(L, index))
    Error(L, messages.needVector, name);
  float value[3];
  for (int i = 0; i < 3; i++) {
    if (lua_getfield(L, index, axes[i]) == LUA_TNIL) {
      lua_pop(L, 1);
      lua_geti(L, index, i + 1);
    }
    if (lua_type(L, -1) != LUA_TNUMBER || !std::isfinite(lua_tonumber(L, -1)))
      Error(L, messages.needVector, name);
    value[i] = static_cast<float>(lua_tonumber(L, -1));
    lua_pop(L, 1);
  }
  // all of it or nothing
  memcpy(vector, value, sizeof(value));
}

} // namespace LuaObject
