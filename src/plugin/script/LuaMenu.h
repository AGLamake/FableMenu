#pragma once
#include "../ui/MenuFunction.h"
#include <functional>
#include <string>

// The way from the scripts to the functions of the menu. A script reads them at
// once; what it sets or runs goes through a queue of the thread that draws the
// menu, the one the functions were made for.
namespace LuaMenu {

struct Host {
  // whether the function can be used now
  std::function<bool(const MenuFunction &)> usable;
  // right before a queued change
  std::function<void(const MenuFunction &)> changing;
  // around a change that must not be written to the settings
  std::function<void(bool)> quiet;
  // whether the script and the menu run in one thread, then nothing waits
  std::function<bool()> direct;
  // a queued call that could not be done, by the id of the function
  std::function<void(const std::string &)> failed;
};

struct Value {
  bool on = false;
  float number = 0;
  float floats[3] = {};
  int choice = 0;
  std::string text;
};

void Configure(const Host &host);
// Once all functions are registered, from then on they are only read
void SetReady();
bool Ready();
bool Usable(const MenuFunction &fn);
bool Direct();

// what was set and not applied yet comes first
Value Read(const MenuFunction &fn);
// saved: the change may stay in the settings of the player
void Write(const MenuFunction &fn, const Value &value, bool saved);
void Press(const MenuFunction &fn, bool saved);
// something that has no function, in turn with the rest
void Post(std::function<void()> call);

// The thread of the menu: does what was queued
void Apply();
// Drops what waits, its world is gone
void Clear();

} // namespace LuaMenu
