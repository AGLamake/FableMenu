#pragma once
#include "LuaHelp.h"
#include "LuaSandbox.h"
#include <string>
#include <utility>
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
  // when it was printed, "23:26:01"
  std::string time;
  // the script or the handler that printed it, empty for the mod itself
  std::string source;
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
// The keys bound from Lua and what each runs
std::vector<std::pair<std::string, std::string>> BoundKeys();
// How many handlers of on(event) there are, from any thread
int Listeners(const std::string &event);
// How many lines were printed, the last ones are in Lines()
unsigned LineCount();
// What Tab completes, from any thread; refreshed about once a second
std::vector<std::string> Names();
// what the reference of the console says about an entry, in the language of the mod
std::string HelpText(const LuaHelp::Info &entry);
// From the thread that draws the menu, before what the scripts queued is done
void MenuThread();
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
