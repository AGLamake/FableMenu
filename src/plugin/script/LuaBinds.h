#pragma once
#include "LuaScripts.h"
#include <functional>
#include <map>
#include <mutex>

// Keys bound from Lua with bind(). An action is a function, a script of the
// folder or a line of Lua. Knows nothing about the game.
namespace LuaBinds {

// texts shown to the player, the specifiers have to stay
struct Messages {
  std::string unknownKey = "unknown key '%s'";
  std::string taken = "%s is used by the menu: %s";
  std::string none = "no binds";
  std::string function = "function";
  std::string tooMany = "too many tasks";
};

// a key with its modifiers: the virtual key code and the flags below
const int ctrlFlag = 0x100;
const int shiftFlag = 0x200;
const int altFlag = 0x400;

// "Ctrl+F8" and back; 0 if there is no such key
int ParseKey(const std::string &name);
std::string KeyName(int key);

// what uses a key without modifiers, empty if nothing does
using Owner = std::function<std::string(int)>;

class Binds {
public:
  // Adds bind, unbind and binds; lives no longer than the state
  Binds(lua_State *state, LuaTasks::Scheduler &scheduler, const std::string &scriptsDir,
        const LuaScripts::Messages &scriptMessages, const Messages &messages, Owner owner);

  // From any thread: whether the key runs something
  bool Has(int key) const;
  // Runs the action as a task, from the thread of the state
  void Fire(int key);
  // the key names and what each runs
  std::vector<std::pair<std::string, std::string>> List() const;

private:
  struct Action {
    // a registry reference of a function, or LUA_NOREF and a string
    int ref;
    std::string text;
  };

  void Remove(int key);

  static int LuaBind(lua_State *L);
  static int LuaUnbind(lua_State *L);
  static int LuaList(lua_State *L);

  lua_State *main;
  LuaTasks::Scheduler &scheduler;
  std::string scriptsDir;
  LuaScripts::Messages scriptMessages;
  Messages messages;
  Owner owner;
  // the keys are read from the window thread
  mutable std::mutex mutex;
  std::map<int, Action> actions;
};

} // namespace LuaBinds
