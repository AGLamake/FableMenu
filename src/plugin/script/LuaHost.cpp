#include "LuaHost.h"
#include "LuaBinds.h"
#include "LuaEvents.h"
#include "LuaGame.h"
#include "LuaHelp.h"
#include "LuaDeath.h"
#include "LuaHit.h"
#include "LuaHook.h"
#include "LuaPickup.h"
#include "LuaNative.h"
#include "LuaScripts.h"
#include "LuaTasks.h"
#include "LuaThing.h"
#include "LuaUse.h"
#include "LuaXp.h"
#include "../../utils/ModPaths.h"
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
};

enum class CommandKind { Line, RunScript, StopScript, Bind };
struct Command {
  CommandKind kind;
  // a line of Lua or the name of a script
  std::string code;
  std::string label;
  int key;
};

lua_State *state = nullptr;
std::atomic<bool> running(false);

std::mutex linesMutex;
std::deque<Line> lines;

std::mutex queueMutex;
std::vector<Command> queue;
// under queueMutex too
std::vector<std::string> labels;
std::vector<std::string> names;
// seconds since names were read
float namesAge = 1.0f;

std::unique_ptr<LuaTasks::Scheduler> scheduler;
// the pointer is under queueMutex, keys come from the window thread
std::unique_ptr<LuaBinds::Binds> binds;
StepTimer timer;
// used things waiting for their handlers: a handle in the registry and what it was
struct Used {
  int ref;
  LuaTasks::Use use;
};
std::vector<Used> used;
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
  messages.badTarget = GetLang().ReadString("Console", "con_bad_target",
                                            "use needs an object name or a place {x, y, z}");
  messages.noEvent =
      GetLang().ReadString("Console", "con_no_event", "event not available for this Fable.exe");
  return messages;
}

LuaScripts::Messages ScriptMessages() {
  LuaScripts::Messages messages;
  messages.badName = GetLang().ReadString("Console", "con_bad_name", "bad script name '%s'");
  messages.noScript = GetLang().ReadString("Console", "con_no_script", "no script '%s'");
  messages.tooMany = GetLang().ReadString("Console", "con_too_many", "too many tasks");
  return messages;
}

LuaBinds::Messages BindMessages() {
  LuaBinds::Messages messages;
  messages.unknownKey = GetLang().ReadString("Console", "con_unknown_key", "unknown key '%s'");
  messages.taken = GetLang().ReadString("Console", "con_key_taken", "%s is used by the menu: %s");
  messages.none = GetLang().ReadString("Console", "con_no_binds", "no binds");
  messages.function = GetLang().ReadString("Console", "con_bind_function", "function");
  messages.tooMany = GetLang().ReadString("Console", "con_too_many", "too many tasks");
  return messages;
}

// what of the menu a key without modifiers works as
std::string KeyOwner(int key) {
  if (key == SettingsMgr->iMenuOpenKey)
    return GetLang().ReadString("Keys", "keys_open_close", "Open/Close Menu");
  if (key == SettingsMgr->iConsoleKey)
    return GetLang().ReadString("Console", "keys_console", "Lua console");
  if (key == SettingsMgr->iHeroJumpKey)
    return GetLang().ReadString("Keys", "keys_jump", "Jump");
  const int camera[] = {SettingsMgr->iFreeCameraKeyForward, SettingsMgr->iFreeCameraKeyBack,
                        SettingsMgr->iFreeCameraKeyLeft,    SettingsMgr->iFreeCameraKeyRight,
                        SettingsMgr->iFreeCameraKeyUp,      SettingsMgr->iFreeCameraKeyDown};
  for (int moving : camera) {
    if (key == moving)
      return GetLang().ReadString("Keys", "keys_camera", "Camera");
  }
  for (int i = 0; i < HK_COUNT; i++) {
    if (key == SettingsMgr->iHotkeys[i])
      return HotkeyName(i);
  }
  return "";
}

void RegisterNative() {
  LuaNative::Messages messages;
  messages.badType = GetLang().ReadString("Console", "con_bad_type", "unknown type '%s'");
  messages.badConvention = GetLang().ReadString("Console", "con_bad_convention",
                                                "unknown convention '%s', use cdecl, stdcall or thiscall");
  messages.badMemory = GetLang().ReadString("Console", "con_bad_memory", "can't access memory at 0x%08X");
  messages.crashed = GetLang().ReadString("Console", "con_game_crashed",
                                          "game call crashed, save into a new slot and restart the game");
  messages.tooMany = GetLang().ReadString("Console", "con_too_many_args", "too many arguments");
  messages.noThis =
      GetLang().ReadString("Console", "con_no_this", "thiscall needs the object as the first argument");
  // a thing is passed to a call as its address
  LuaNative::Configure([](lua_State *L, int index) -> void * { return LuaThing::Check(L, index); }, messages);
  for (const luaL_Reg *functions : {LuaNative::Functions(), LuaHook::Functions()}) {
    for (int i = 0; functions[i].name; i++)
      Register("native", functions[i].name, functions[i].func);
  }
}

void OpenHooks(lua_State *L) {
  LuaHook::Messages messages;
  messages.badSignature = GetLang().ReadString("Console", "con_hook_signature",
                                               "bad signature '%s', expected like \"i32,ptr->void\"");
  messages.badConvention = GetLang().ReadString("Console", "con_bad_convention",
                                                "unknown convention '%s', use cdecl, stdcall or thiscall");
  messages.noThis =
      GetLang().ReadString("Console", "con_no_this", "thiscall needs the object as the first argument");
  messages.tooMany = GetLang().ReadString("Console", "con_hook_full", "no more than %d hooks");
  messages.taken = GetLang().ReadString("Console", "con_hook_taken", "address 0x%08X is hooked already");
  messages.failed = GetLang().ReadString("Console", "con_hook_failed", "can't hook the address 0x%08X");
  messages.outside =
      GetLang().ReadString("Console", "con_hook_outside", "call_original works only inside a hook handler");
  messages.badCount =
      GetLang().ReadString("Console", "con_hook_count", "call_original takes %d arguments or none");
  messages.badResult = GetLang().ReadString("Console", "con_hook_result",
                                            "the hook handler returned a value of a wrong type");
  messages.crashed = GetLang().ReadString("Console", "con_game_crashed",
                                          "game call crashed, save into a new slot and restart the game");
  LuaHook::Open(
      L, [](lua_State *L, int index) -> void * { return LuaThing::Check(L, index); }, messages);
}

void InstallHelp(lua_State *L) {
  LuaHelp::Messages messages;
  messages.unknown = GetLang().ReadString("Console", "con_no_help", "no help for '%s'");
  messages.modules = GetLang().ReadString("Console", "con_help_modules", "Modules: %s. help(\"name\") shows one");
  LuaHelp::Install(
      L,
      [](const char *key, const char *english) -> std::string {
        return GetLang().ReadString("ConsoleHelp", key, english);
      },
      messages);
}

void KeepNames(float seconds) {
  namesAge += seconds;
  if (namesAge < 1.0f)
    return;
  namesAge = 0;
  std::vector<std::string> read = LuaHelp::Names(state);
  std::lock_guard<std::mutex> lock(queueMutex);
  names.swap(read);
}

void KeepLabels() {
  std::vector<std::string> running = scheduler ? scheduler->Labels() : std::vector<std::string>();
  std::lock_guard<std::mutex> lock(queueMutex);
  labels.swap(running);
}

// the script as a task labelled with its name
void StartScript(const std::string &name) {
  if (!LuaScripts::Load(state, ScriptsDir(), name, ScriptMessages())) {
    Print(LineKind::Error, "%s", lua_tostring(state, -1));
    lua_pop(state, 1);
  } else if (!scheduler->Start(state, 0, name)) {
    Print(LineKind::Error, "%s", ScriptMessages().tooMany.c_str());
  }
}

void Push(CommandKind kind, std::string code, std::string label) {
  if (!running)
    return;
  std::lock_guard<std::mutex> lock(queueMutex);
  queue.push_back({kind, std::move(code), std::move(label), 0});
}

// drops what waits for its handlers, the world it was in is gone
void ForgetUsed() {
  if (state) {
    for (const Used &each : used)
      luaL_unref(state, LUA_REGISTRYINDEX, each.ref);
  }
  used.clear();
}

void EmitUsed() {
  std::vector<Used> waiting;
  waiting.swap(used);
  for (const Used &each : waiting) {
    lua_rawgeti(state, LUA_REGISTRYINDEX, each.ref);
    luaL_unref(state, LUA_REGISTRYINDEX, each.ref);
    lua_pushstring(state, each.use.def.c_str());
    scheduler->EmitUse(each.use, 2);
  }
}

void StopTasks() {
  if (!scheduler)
    return;
  const int count = scheduler->StopAll();
  KeepLabels();
  if (count)
    Print(LineKind::Info,
          GetLang().ReadString("Console", "con_stopped_load", "The game is loading, tasks stopped: %d").c_str(),
          count);
}

std::wstring Wide(const std::string &text) {
  wchar_t wide[MAX_PATH * 2] = {};
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide, MAX_PATH * 2 - 1);
  return wide;
}

} // namespace

void Start() {
  if (state)
    return;
  Register(nullptr, "notify", Notify);
  LuaGame::Register();
  RegisterNative();
  state = LuaSandbox::Open(AddLine, InstructionLimit(),
                           GetLang().ReadString("Console", "con_too_long", "script ran too long without wait()"));
  if (!state) {
    AddLine(LineKind::Error, "Lua: not enough memory");
    return;
  }
  for (const Registered &fn : Functions())
    Install(state, fn);
  LuaThing::Install(state);
  OpenHooks(state);
  InstallHelp(state);
  namesAge = 1.0f;
  scheduler.reset(new LuaTasks::Scheduler(state, Messages()));
  scheduler->OnSubscribe([](const std::string &event) {
    if (event == "use")
      return LuaUse::Install();
    if (event == "death")
      return LuaDeath::Enable(state, *scheduler);
    if (event == "pickup")
      return LuaPickup::Enable(state, *scheduler);
    if (event == "xp")
      return LuaXp::Enable(state, *scheduler);
    return event != "hit" || LuaHit::Enable(state, *scheduler);
  });
  LuaEvents::Forget();
  const std::string scripts = ScriptsDir();
  CreateDirectoryW(Wide(scripts).c_str(), nullptr);
  LuaScripts::Install(state, *scheduler, scripts, ScriptMessages());
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    binds.reset(new LuaBinds::Binds(state, *scheduler, scripts, ScriptMessages(), BindMessages(), KeyOwner));
  }
  running = true;
  Print(LineKind::Info, GetLang().ReadString("Console", "con_ready", "%s is ready.").c_str(), LUA_RELEASE);
  // runs once the world is there
  if (LuaScripts::Exists(scripts, "autoexec"))
    StartScript("autoexec");
}

void Stop() {
  if (!state)
    return;
  running = false;
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    binds.reset();
  }
  LuaHit::Disable();
  LuaDeath::Disable();
  LuaPickup::Disable();
  LuaXp::Disable();
  LuaHook::Close();
  scheduler.reset();
  used.clear();
  LuaSandbox::Close(state);
  state = nullptr;
  std::lock_guard<std::mutex> lock(queueMutex);
  queue.clear();
  labels.clear();
  names.clear();
}

bool Running() { return running; }

void Submit(std::string code, std::string label) { Push(CommandKind::Line, std::move(code), std::move(label)); }
void RunScript(std::string name) { Push(CommandKind::RunScript, std::move(name), ""); }
void StopScript(std::string name) { Push(CommandKind::StopScript, std::move(name), ""); }

bool OnKey(int vk, bool ctrl, bool shift, bool alt) {
  const int flags = (ctrl ? LuaBinds::ctrlFlag : 0) | (shift ? LuaBinds::shiftFlag : 0) |
                    (alt ? LuaBinds::altFlag : 0);
  // a key given to the menu after it was bound stays the menu's
  if (!flags && !KeyOwner(vk).empty())
    return false;
  std::lock_guard<std::mutex> lock(queueMutex);
  if (!binds || !binds->Has(vk | flags))
    return false;
  queue.push_back({CommandKind::Bind, "", "", vk | flags});
  return true;
}

std::string ScriptsDir() { return GetModDirUTF8() + "scripts\\"; }

std::vector<std::string> RunningLabels() {
  std::lock_guard<std::mutex> lock(queueMutex);
  return labels;
}

std::vector<std::string> Names() {
  std::lock_guard<std::mutex> lock(queueMutex);
  return names;
}

void CheckLoad(CWorld *wrld) {
  const bool busy = !wrld || wrld->isLoadSave();
  // another world means another load, even if it went by between two calls
  const bool changed = wrld && lastWorld && wrld != lastWorld;
  if (wrld)
    lastWorld = wrld;
  if ((busy && !loading) || changed) {
    StopTasks();
    ForgetUsed();
    LuaThing::NewWorld();
    LuaEvents::Forget();
  }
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

bool ThingUsed(CThing *thing) {
  // a handful is enough for one frame
  if (!scheduler || loading || !scheduler->Has("use") || used.size() >= 16)
    return false;
  const LuaTasks::Use use = LuaThing::Describe(thing);
  LuaThing::Push(state, thing);
  used.push_back({luaL_ref(state, LUA_REGISTRYINDEX), use});
  return scheduler->UseReplaced(use);
}

void Update(CWorld *wrld) {
  // a hooked function may call into the game loop, the state is busy then
  if (LuaHook::Active())
    return;
  if (SettingsMgr->bDeveloperMode != (state != nullptr)) {
    if (SettingsMgr->bDeveloperMode)
      Start();
    else
      Stop();
  }
  CheckLoad(wrld);
  const float seconds = timer.Step();
  if (state)
    KeepNames(seconds);
  // commands wait for the world
  if (!wrld || wrld->isLoadSave() || wrld->isLoadRegion())
    return;
  const bool loaded = loading;
  loading = false;
  if (!state)
    return;
  // hits, deaths and experience the scripts cause themselves are not told to them
  struct Busy {
    static void Set(bool busy) {
      LuaHit::SetBusy(busy);
      LuaDeath::SetBusy(busy);
      LuaXp::SetBusy(busy);
    }
    Busy() { Set(true); }
    ~Busy() { Set(false); }
  } busy;
  LuaSandbox::SetInstructionLimit(state, InstructionLimit());
  if (loaded)
    Emit("load", 0);
  std::vector<Command> commands;
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    commands.swap(queue);
  }
  for (const Command &command : commands) {
    switch (command.kind) {
    case CommandKind::Line:
      AddLine(LineKind::Input, "> " + command.code);
      scheduler->Run(command.code, command.label);
      break;
    case CommandKind::RunScript:
      StartScript(command.code);
      break;
    case CommandKind::StopScript:
      scheduler->Stop(command.code);
      break;
    case CommandKind::Bind:
      binds->Fire(command.key);
      break;
    }
  }
  EmitUsed();
  LuaEvents::Update(state, *scheduler, seconds);
  scheduler->Update(seconds);
  KeepLabels();
  // a command may have made new names
  if (!commands.empty())
    namesAge = 1.0f;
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

void Register(const char *module, const char *name, lua_CFunction fn) {
  for (Registered &known : Functions()) {
    if (known.name == std::string(name) && (known.module ? std::string(known.module) : "") ==
                                               (module ? std::string(module) : "")) {
      known.fn = fn;
      return;
    }
  }
  Functions().push_back({module, name, fn});
  if (state)
    Install(state, Functions().back());
}

} // namespace LuaHost
