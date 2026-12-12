#pragma once
#include "LuaTasks.h"
#include <string>
#include <vector>

// Scripts of one folder: run() starts a file as a task and reads it again every
// time, require() loads a module once. Nothing outside the folder is reached.
namespace LuaScripts {

// texts shown to the player, the specifiers have to stay
struct Messages {
  std::string badName = "bad script name '%s'";
  std::string noScript = "no script '%s'";
  std::string tooMany = "too many tasks";
};

// dir is UTF-8 with a trailing backslash; names are relative to it, without
// ".lua", with "/" between folders

// The name as scripts are listed and labelled, empty if it leaves the folder
std::string CleanName(const std::string &name);
bool Exists(const std::string &dir, const std::string &name);
// Pushes the script as a function, or the error text and returns false
bool Load(lua_State *L, const std::string &dir, const std::string &name, const Messages &messages);
// Every script of the folder, subfolders too, sorted
std::vector<std::string> List(const std::string &dir);
// Adds run() and require(); the scheduler lives as long as the state is used
void Install(lua_State *L, LuaTasks::Scheduler &scheduler, const std::string &dir, const Messages &messages);

} // namespace LuaScripts
