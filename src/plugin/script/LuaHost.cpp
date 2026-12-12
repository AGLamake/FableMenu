#include "LuaHost.h"
#include "LuaTasks.h"
#include "../../fable/World.h"
#include "../../helper/StepTimer.h"
#include "../../gui/log.h"
#include "../../gui/notifications.h"
#include "../menu/MenuCommon.h"
#include "../Settings.h"
#include <atomic>
#include <cstdarg>
#include <deque>
#include <memory>
#include <mutex>

namespace LuaHost {

namespace {

// lines the console keeps
const size_t maxLines = 1000;

struct Registered {
  const char *module;
  const char *name;
  lua_CFunction fn;
  const char *help;
};

struct Command {
  std::string code;
  std::string label;
};

lua_State *state = nullptr;
std::atomic<bool> running(false);

std::mutex linesMutex;
std::deque<Line> lines;

std::mutex queueMutex;
std::vector<Command> queue;

std::unique_ptr<LuaTasks::Scheduler> scheduler;
StepTimer timer;
// no world or a save being loaded: the things scripts hold are gone
bool loading = true;
CWorld *lastWorld = nullptr;

std::vector<Registered> &Functions() {
  static std::vector<Registered> functions;
  return functions;
}

void AddLine(LineKind kind, const std::string &text) {
  if (kind == LineKind::Error)
    LogWarning("Lua: %s", text.c_str());
  else
    LogInfo("Lua: %s", text.c_str());
  std::lock_guard<std::mutex> lock(linesMutex);
  lines.push_back({kind, text});
  while (lines.size() > maxLines)
    lines.pop_front();
}

int Notify(lua_State *L) {
  const char *text = luaL_checkstring(L, 1);
  LuaSandbox::Charge(L);
  Notifications->SetNotificationTime(3000);
  Notifications->PushNotification("%s", text);
  return 0;
}

void Install(lua_State *L, const Registered &fn) {
  if (!fn.module) {
    lua_pushcfunction(L, fn.fn);
    lua_setglobal(L, fn.name);
    return;
  }
  if (lua_getglobal(L, fn.module) != LUA_TTABLE) {
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setglobal(L, fn.module);
  }
  lua_pushcfunction(L, fn.fn);
  lua_setfield(L, -2, fn.name);
  lua_pop(L, 1);
}

long long InstructionLimit() { return SettingsMgr->iLuaInstructionLimit; }

LuaTasks::Messages Messages() {
  LuaTasks::Messages messages;
  messages.waitOutside = GetLang().ReadString("Console", "con_wait_outside",
                                              "wait() works only inside a task, start one with spawn(fn)");
  messages.tooMany = GetLang().ReadString("Console", "con_too_many", "too many tasks");
  messages.noTasks = GetLang().ReadString("Console", "con_no_tasks", "no tasks");
  messages.waitSeconds = GetLang().ReadString("Console", "con_wait_seconds", "waiting %.1f s");
  messages.waitFrames = GetLang().ReadString("Console", "con_wait_frames", "waiting %d frames");
  messages.unknownEvent = GetLang().ReadString("Console", "con_unknown_event", "unknown event '%s'");
  return messages;
}

void StopTasks() {
  if (!scheduler)
    return;
  const int count = scheduler->StopAll();
  if (count)
    Print(LineKind::Info,
          GetLang().ReadString("Console", "con_stopped_load", "The game is loading, tasks stopped: %d").c_str(),
          count);
}

} // namespace

void Start() {
  if (state)
    return;
  Register(nullptr, "notify", Notify, "notify");
  state = LuaSandbox::Open(AddLine, InstructionLimit(),
                           GetLang().ReadString("Console", "con_too_long", "script ran too long without wait()"));
  if (!state) {
    AddLine(LineKind::Error, "Lua: not enough memory");
    return;
  }
  for (const Registered &fn : Functions())
    Install(state, fn);
  scheduler.reset(new LuaTasks::Scheduler(state, Messages()));
  running = true;
  Print(LineKind::Info, GetLang().ReadString("Console", "con_ready", "%s is ready.").c_str(), LUA_RELEASE);
}

void Stop() {
  if (!state)
    return;
  running = false;
  scheduler.reset();
  LuaSandbox::Close(state);
  state = nullptr;
  std::lock_guard<std::mutex> lock(queueMutex);
  queue.clear();
}

bool Running() { return running; }

void Submit(std::string code, std::string label) {
  if (!running)
    return;
  std::lock_guard<std::mutex> lock(queueMutex);
  queue.push_back({std::move(code), std::move(label)});
}

void CheckLoad(CWorld *wrld) {
  const bool busy = !wrld || wrld->isLoadSave();
  // another world means another load, even if it went by between two calls
  const bool changed = wrld && lastWorld && wrld != lastWorld;
  if (wrld)
    lastWorld = wrld;
  if ((busy && !loading) || changed)
    StopTasks();
  if (busy || changed)
    loading = true;
}

int Spawn(int functionRef, std::string label) { return scheduler ? scheduler->Spawn(functionRef, label) : 0; }

void Emit(const char *event, int nargs) {
  if (scheduler)
    scheduler->Emit(event, nargs);
  else if (state)
    lua_pop(state, nargs);
}

void Update(CWorld *wrld) {
  if (SettingsMgr->bDeveloperMode != (state != nullptr)) {
    if (SettingsMgr->bDeveloperMode)
      Start();
    else
      Stop();
  }
  CheckLoad(wrld);
  const float seconds = timer.Step();
  // commands wait for the world
  if (!wrld || wrld->isLoadSave() || wrld->isLoadRegion())
    return;
  const bool loaded = loading;
  loading = false;
  if (!state)
    return;
  LuaSandbox::SetInstructionLimit(state, InstructionLimit());
  if (loaded)
    Emit("load", 0);
  std::vector<Command> commands;
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    commands.swap(queue);
  }
  for (const Command &command : commands) {
    AddLine(LineKind::Input, "> " + command.code);
    scheduler->Run(command.code, command.label);
  }
  scheduler->Update(seconds);
}

void Print(LineKind kind, const char *format, ...) {
  char text[2048];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  AddLine(kind, text);
}

std::vector<Line> Lines() {
  std::lock_guard<std::mutex> lock(linesMutex);
  return std::vector<Line>(lines.begin(), lines.end());
}

void ClearLines() {
  std::lock_guard<std::mutex> lock(linesMutex);
  lines.clear();
}

void Register(const char *module, const char *name, lua_CFunction fn, const char *help) {
  for (Registered &known : Functions()) {
    if (known.name == std::string(name) && (known.module ? std::string(known.module) : "") ==
                                               (module ? std::string(module) : "")) {
      known.fn = fn;
      known.help = help;
      return;
    }
  }
  Functions().push_back({module, name, fn, help});
  if (state)
    Install(state, Functions().back());
}

} // namespace LuaHost
