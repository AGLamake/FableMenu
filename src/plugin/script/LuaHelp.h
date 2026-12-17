#pragma once
#include "LuaSandbox.h"
#include <functional>
#include <string>
#include <vector>

// help() and Tab completion of the console
namespace LuaHelp {

// the description of [ConsoleHelp] key, english if there is none
using Translate = std::function<std::string(const char *key, const char *english)>;
struct Messages {
  // "%s" is what was asked for
  std::string unknown = "no help for '%s'";
  // "%s" is the list of modules
  std::string modules = "Modules: %s. help(\"name\") shows one";
};

struct Info {
  std::string name;
  std::string args;
  // english
  std::string text;
  // of [ConsoleHelp] and, for what a function of the menu does, its id
  std::string key, menu;
};
// The reference of the console: the functions and the members of the objects
std::vector<Info> Entries();

void Install(lua_State *L, Translate translate, const Messages &texts);
// Every name Tab can complete: globals and the fields of tables and objects
std::vector<std::string> Names(lua_State *L);

struct Completion {
  std::string word;
  // the variants when there is more than one, without the module
  std::vector<std::string> options;
};
Completion Complete(const std::vector<std::string> &names, const std::string &word);
// Where the word before the cursor starts
size_t WordStart(const char *text, size_t cursor);

} // namespace LuaHelp
