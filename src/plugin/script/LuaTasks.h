#pragma once
#include "LuaSandbox.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Coroutines of one Lua state: every run is a task that can wait, and event
// handlers. Adds wait, wait_frames, spawn, tasks, stop, stopall, on and off.
// Knows nothing about the game: the caller counts the time.
namespace LuaTasks {

// texts shown to the player, the specifiers have to stay
struct Messages {
  std::string waitOutside = "wait() works only inside a task, start one with spawn(fn)";
  std::string tooMany = "too many tasks";
  std::string noTasks = "no tasks";
  std::string waitSeconds = "waiting %.1f s";
  std::string waitFrames = "waiting %d frames";
  std::string unknownEvent = "unknown event '%s'";
  std::string badTarget = "use needs an object name or a place {x, y, z}";
  std::string noEvent = "event not available for this Fable.exe";
};

// What the hero has just used
struct Use {
  std::string def;
  float x = 0, y = 0, z = 0;
  std::string region;
};

// The things a handler of "use" is for: all of them, those of a definition or
// those around a place
struct UseTarget {
  std::string def;
  bool place = false;
  float x = 0, y = 0, z = 0;
  float radius = 2.0f;
  std::string region;
  // the script runs instead of the game's action
  bool instead = false;
};

bool Matches(const UseTarget &target, const Use &use);

// What runs right now: the label of the task or "label on(event)" in a handler,
// empty outside of both. For the lines that code prints.
const std::string &CurrentSource();

// Called on the first on() of an event, false if it can't be watched
using Subscribe = std::function<bool(const std::string &event)>;

class Scheduler {
public:
  // lives no longer than the state
  Scheduler(lua_State *state, Messages messages);
  void OnSubscribe(Subscribe fn) { subscribe = std::move(fn); }

  // A line of the console as a new task; its results are printed
  void Run(const std::string &line, const std::string &label);
  // A function kept in the registry, the reference is taken over.
  // Returns the task id, 0 when there are too many.
  int Spawn(int functionRef, const std::string &label);
  // A function and nargs arguments on top of L, both are popped. Returns as Spawn.
  int Start(lua_State *L, int nargs, const std::string &label);
  // of the tasks that are still running
  std::vector<std::string> Labels() const;
  // Starts new tasks and continues the ones whose wait is over
  void Update(float seconds);
  int StopAll();
  // the tasks with the label; not from inside a task
  void Stop(const std::string &label);
  int Count() const;
  int Listeners(const char *event) const;
  // true if on() added a handler of the event
  bool Has(const char *event) const;
  // Calls the handlers of an event at once, the arguments are on top of the
  // stack; false if one of them failed
  bool Emit(const char *event, int nargs);
  // The handlers of "use" that are for this thing, as Emit
  void EmitUse(const Use &use, int nargs);
  // true if one of them runs instead of the game
  bool UseReplaced(const Use &use) const;

private:
  struct Task {
    int id;
    std::string label;
    lua_State *thread;
    int ref;
    bool print;
    bool stopped;
    // values under the function for its first run
    int nargs;
    // left to wait: frames if not zero, otherwise seconds
    int frames;
    float seconds;
  };
  struct Handler {
    int id;
    std::string event;
    int ref;
    UseTarget target;
    // the task that called on()
    std::string owner;
  };

  bool Call(const char *event, const Use *use, int nargs);
  UseTarget CheckTarget(lua_State *L);
  // takes the function and its arguments on top of L
  Task *Add(lua_State *L, int nargs, const std::string &label);
  void Resume(Task &task);
  void Sweep();
  int Stop(lua_State *L, int id, const char *label);
  int Wait(lua_State *L, int frames, float seconds);

  static Scheduler &Self(lua_State *L);
  static int LuaWait(lua_State *L);
  static int LuaWaitFrames(lua_State *L);
  static int LuaSpawn(lua_State *L);
  static int LuaTaskList(lua_State *L);
  static int LuaStop(lua_State *L);
  static int LuaStopAll(lua_State *L);
  static int LuaOn(lua_State *L);
  static int LuaOff(lua_State *L);

  lua_State *main;
  Messages messages;
  Subscribe subscribe;
  std::vector<std::unique_ptr<Task>> list;
  std::vector<Handler> handlers;
  Task *running = nullptr;
  int lastId = 0;
  int lastHandler = 0;
};

} // namespace LuaTasks
