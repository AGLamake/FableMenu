#pragma once
#include "LuaSandbox.h"

// Userdata whose fields are properties: read and written by name, everything
// else is an error. Knows nothing about the game.
namespace LuaObject {

// get runs with the object at 1 and pushes one value; set runs with the object
// at 1 and the new value at 2. A null set makes the property read only.
struct Property {
  const char *name;
  lua_CFunction get;
  lua_CFunction set;
};

// texts shown to the player, the specifiers have to stay
struct Messages {
  std::string noProperty = "no property '%s'";
  std::string readOnly = "'%s' can't be changed";
  std::string needNumber = "'%s' needs a number";
  std::string needVector = "'%s' needs {x, y, z}";
};

void SetMessages(const Messages &messages);

// A metatable named type; properties end with a null name and have to outlive
// the state. toString and equals may be null, collect too.
void NewType(lua_State *L, const char *type, const Property *properties, lua_CFunction toString, lua_CFunction equals,
             lua_CFunction collect);

// The new value of the property, an error for anything but a finite number
double CheckNumber(lua_State *L, const char *name);
// The same, cut to the range of int
int CheckInt(lua_State *L, const char *name);

// {x=, y=, z=} that prints as its numbers
void PushVector(lua_State *L, float x, float y, float z);
// Reads {x=, y=, z=} or {x, y, z} at the index, an error otherwise
void ReadVector(lua_State *L, int index, const char *name, float (&vector)[3]);
// The same for the new value of the property
void CheckVector(lua_State *L, const char *name, float (&vector)[3]);

} // namespace LuaObject
