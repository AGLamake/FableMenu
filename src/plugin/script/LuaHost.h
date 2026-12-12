#pragma once
#include "LuaSandbox.h"
#include <string>
#include <vector>

class CWorld;
class CThing;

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

// From any thread; starts as a task in the next Update
void Submit(std::string code, std::string label);
// From HookWorldUpdate: follows developer mode, starts what was submitted and
// continues the tasks. Nothing runs while the game is loading.
void Update(CWorld *wrld);
// From the game thread every frame, loading screens too: a load stops the tasks
void CheckLoad(CWorld *wrld);
// A task running the function, the registry reference is taken over; 0 if it
// did not start. Game thread only.
int Spawn(int functionRef, std::string label);
// A key pressed in the game window: true if a bind of it will run
bool OnKey(int vk, bool ctrl, bool shift, bool alt);
// The scripts folder, UTF-8 with a trailing backslash
std::string ScriptsDir();
// From any thread: run(name) and stop(name) of the next Update
void RunScript(std::string name);
void StopScript(std::string name);
// Labels of the running tasks, from any thread
std::vector<std::string> RunningLabels();
// What Tab completes, from any thread; refreshed about once a second
std::vector<std::string> Names();
// Calls the handlers of on(event), the arguments are on top of the stack
void Emit(const char *event, int nargs);
// The hero is using the thing, game thread. Its handlers of on("use") run at
// the next Update; true if one of them is to run instead of the game
bool ThingUsed(CThing *thing);

// Into the console and the log
void Print(LineKind kind, const char *format, ...);
// A copy of the last lines, from any thread
std::vector<Line> Lines();
void ClearLines();

// module == nullptr: a global function. Described for help() in LuaHelp.
// Kept for every later Start.
void Register(const char *module, const char *name, lua_CFunction fn);

} // namespace LuaHost
