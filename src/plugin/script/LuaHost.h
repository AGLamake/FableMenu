#pragma once
#include "LuaSandbox.h"
#include <string>
#include <vector>

class CWorld;

// The one Lua state of the mod. It lives only in developer mode and runs only
// in the game thread (Update); the console window and the keys just queue
// commands and read the output.
namespace LuaHost {

using LineKind = LuaSandbox::LineKind;
struct Line {
  LineKind kind;
  std::string text;
};

void Start();
void Stop();
bool Running();

// From any thread; runs in the next Update
void Submit(std::string code, std::string label);
// From HookWorldUpdate: follows developer mode and runs what was submitted
void Update(CWorld *wrld);

// Into the console and the log
void Print(LineKind kind, const char *format, ...);
// A copy of the last lines, from any thread
std::vector<Line> Lines();
void ClearLines();

// module == nullptr: a global function. help is a key of [ConsoleHelp].
// Kept for every later Start.
void Register(const char *module, const char *name, lua_CFunction fn, const char *help);

} // namespace LuaHost
