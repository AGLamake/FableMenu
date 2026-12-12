#include "LuaHost.h"
#include "../../gui/log.h"
#include "../../gui/notifications.h"
#include "../menu/MenuCommon.h"
#include "../Settings.h"
#include <atomic>
#include <cstdarg>
#include <deque>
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
  running = true;
  Print(LineKind::Info, GetLang().ReadString("Console", "con_ready", "%s is ready.").c_str(), LUA_RELEASE);
}

void Stop() {
  if (!state)
    return;
  running = false;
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

void Update(CWorld *) {
  if (SettingsMgr->bDeveloperMode != (state != nullptr)) {
    if (SettingsMgr->bDeveloperMode)
      Start();
    else
      Stop();
  }
  if (!state)
    return;
  std::vector<Command> commands;
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    commands.swap(queue);
  }
  LuaSandbox::SetInstructionLimit(state, InstructionLimit());
  for (const Command &command : commands) {
    AddLine(LineKind::Input, "> " + command.code);
    LuaSandbox::RunLine(state, command.code);
  }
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
