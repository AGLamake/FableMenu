#pragma once
#include "../LuaSandbox.h"
#include "../../ui/MenuFunction.h"
#include "ApiModel.h"
#include <functional>
#include <string>
#include <vector>

// The objects of the scripts, made from the description of ApiModel
namespace Api {

struct Object {
  // the class and, for an entry of a set, the set it is from
  const Class *cls;
  const Class *set;
  // the entry of the set and of the set above it, -1 outside a set
  int item, owner;
  // what the object stands for in the game, released with it
  void *data;
  void (*release)(void *);
};

// the entries of a set; owner is the entry the set belongs to
struct Items {
  std::function<int(int owner)> count;
  std::function<std::string(int owner, int i)> id, name;
  // the name of the game, accepted as the id is; may be empty
  std::function<std::string(int owner, int i)> definition;
  // a class of its own for some entries, "" or nothing for the usual one
  std::function<std::string(int owner, int i)> cls;
};

// functions of the mod behind '@'. get and call run with the object at 1, set
// with the value at 2, the arguments of call follow the object
struct Native {
  lua_CFunction get, set, call, reset;
};

struct Host {
  std::function<const MenuFunction *(const std::string &id)> find;
  // the hint of the menu about the function, "" without one
  std::function<std::string(const MenuFunction &)> hint;
  // a text in the language of the mod by its key, english otherwise
  std::function<std::string(const std::string &key, const std::string &english)> text;
  std::function<bool()> inGame;
  // two objects of the game are the same, and what tostring says of one
  std::function<bool(const Object &, const Object &)> same;
  std::function<std::string(const Object &)> describe;
};

void Bind(const std::string &key, const Native &native);
void Source(const std::string &key, const Items &items);

// Parses the description and puts its global objects into the state
bool Open(lua_State *L, const char *spec, const Host &host, std::string &error);
const Model &Description();

// a new object of the class; data is released when Lua drops it
void Push(lua_State *L, const char *cls, void *data = nullptr, void (*release)(void *) = nullptr);
// an entry of the set of the class
void PushItem(lua_State *L, const char *set, int item, int owner = -1);
// false, nothing pushed, if the set has no entry of this id
bool PushItemById(lua_State *L, const char *set, const char *id);
// the object at the index, an error for anything that is not of the class
Object &Check(lua_State *L, int index, const char *cls);
// null for anything else
Object *Test(lua_State *L, int index);
// the entry of the source named by the value at the index: an id, the name of
// the game or the entry itself
int ItemArg(lua_State *L, int index, const std::string &source, int owner = -1);

// errors have a code that stays and a message in the language of the mod;
// %1 and %2 in the text take the given words
int Fail(lua_State *L, const char *code, const char *key, const char *english, const std::string &first = "",
         const std::string &second = "");
double Number(lua_State *L, int index, const char *name);
int Integer(lua_State *L, int index, const char *name);
bool Boolean(lua_State *L, int index, const char *name);
std::string String(lua_State *L, int index, const char *name);
void Vector(lua_State *L, int index, const char *name, float (&vector)[3]);
// {x=, y=, z=} or {r=, g=, b=}, a copy that can't be changed
void PushTriple(lua_State *L, const float *values, const char *const *keys);
void PushVector(lua_State *L, float x, float y, float z);

// The game can't take the action yet: a task waits a frame and calls it again,
// elsewhere it is the error "busy". To be returned from the action.
int Busy(lua_State *L, lua_CFunction action);

// for a change left to the next world update: it is done by the next line
int Applied(lua_State *L);

// the id of an entry of a source, "" if it has no such entry
std::string ItemId(const std::string &source, int i);

// what a script can write, for Tab
std::vector<std::string> Names();
// lines about the object at the index, or about one member of it
std::vector<std::string> Describe(lua_State *L, int index, const std::string &member = "");

} // namespace Api
