#include "LuaTasks.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace LuaTasks {

using LuaSandbox::LineKind;

namespace {

// a script that spawns in a loop should not eat the memory
const int maxTasks = 256;

const char *const events[] = {"load",  "region", "hour", "hero_death",
                              "quest", "combat", "hit",  "use",
                              "death", "pickup", "xp"};

std::string currentSource;

// puts the source back when the code it was set for is over
class SourceScope {
public:
  explicit SourceScope(const std::string &source) : before(currentSource) { currentSource = source; }
  ~SourceScope() { currentSource = before; }

private:
  std::string before;
};

std::string Format(const std::string &format, double value) {
  char text[256];
  snprintf(text, sizeof(text), format.c_str(), value);
  return text;
}

std::string Format(const std::string &format, int value) {
  char text[256];
  snprintf(text, sizeof(text), format.c_str(), value);
  return text;
}

bool SameName(const std::string &a, const std::string &b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return toupper((unsigned char)x) == toupper((unsigned char)y);
         });
}

} // namespace

const std::string &CurrentSource() { return currentSource; }

bool Matches(const UseTarget &target, const Use &use) {
  if (!target.def.empty())
    return SameName(target.def, use.def);
  if (!target.place)
    return true;
  if (!target.region.empty() && !SameName(target.region, use.region))
    return false;
  const float x = use.x - target.x, y = use.y - target.y, z = use.z - target.z;
  return x * x + y * y + z * z <= target.radius * target.radius;
}

Scheduler::Scheduler(lua_State *state, Messages texts) : main(state), messages(std::move(texts)) {
  const luaL_Reg functions[] = {{"wait", LuaWait},   {"wait_frames", LuaWaitFrames}, {"spawn", LuaSpawn},
                                {"tasks", LuaTaskList}, {"stop", LuaStop},           {"stopall", LuaStopAll},
                                {"on", LuaOn},       {"off", LuaOff}};
  for (const luaL_Reg &function : functions) {
    lua_pushlightuserdata(main, this);
    lua_pushcclosure(main, function.func, 1);
    lua_setglobal(main, function.name);
  }
}

Scheduler &Scheduler::Self(lua_State *L) {
  return *static_cast<Scheduler *>(lua_touserdata(L, lua_upvalueindex(1)));
}

Scheduler::Task *Scheduler::Add(lua_State *L, int nargs, const std::string &label) {
  if (Count() >= maxTasks) {
    lua_pop(L, nargs + 1);
    return nullptr;
  }
  lua_State *thread = lua_newthread(L);
  const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
  if (!lua_checkstack(thread, nargs + 1)) {
    luaL_unref(L, LUA_REGISTRYINDEX, ref);
    lua_pop(L, nargs + 1);
    return nullptr;
  }
  lua_xmove(L, thread, nargs + 1);
  // starts at the next update
  list.emplace_back(new Task{++lastId, label, thread, ref, false, false, nargs, 1, 0});
  return list.back().get();
}

void Scheduler::Run(const std::string &line, const std::string &label) {
  if (!LuaSandbox::Compile(main, line))
    return;
  if (Task *task = Add(main, 0, label))
    task->print = true;
  else
    LuaSandbox::Print(main, LineKind::Error, messages.tooMany);
}

int Scheduler::Spawn(int functionRef, const std::string &label) {
  lua_rawgeti(main, LUA_REGISTRYINDEX, functionRef);
  luaL_unref(main, LUA_REGISTRYINDEX, functionRef);
  return Start(main, 0, label);
}

int Scheduler::Start(lua_State *L, int nargs, const std::string &label) {
  const Task *task = Add(L, nargs, label);
  return task ? task->id : 0;
}

std::vector<std::string> Scheduler::Labels() const {
  std::vector<std::string> labels;
  for (const auto &task : list) {
    if (!task->stopped)
      labels.push_back(task->label);
  }
  return labels;
}

void Scheduler::Resume(Task &task) {
  // what a bare coroutine.yield waits for
  task.frames = 1;
  task.seconds = 0;
  running = &task;
  const SourceScope source(task.label);
  int count = 0;
  const int nargs = task.nargs;
  task.nargs = 0;
  const int status = LuaSandbox::Resume(task.thread, main, nargs, &count);
  running = nullptr;
  if (status == LUA_YIELD) {
    lua_pop(task.thread, count);
    return;
  }
  task.stopped = true;
  if (status == LUA_OK) {
    if (task.print && lua_checkstack(main, count + 2)) {
      lua_xmove(task.thread, main, count);
      LuaSandbox::PrintValues(main, count);
    }
    return;
  }
  // no tostring here: it would run outside a protected call
  // an error of the API is a table with its text, read without calls
  if (lua_type(task.thread, -1) == LUA_TTABLE) {
    lua_pushliteral(task.thread, "text");
    if (lua_rawget(task.thread, -2) != LUA_TSTRING)
      lua_pop(task.thread, 1);
  }
  const char *message = lua_type(task.thread, -1) == LUA_TSTRING
                            ? lua_tostring(task.thread, -1)
                            : lua_pushfstring(task.thread, "error object is a %s", luaL_typename(task.thread, -1));
  luaL_traceback(main, task.thread, message, 0);
  LuaSandbox::Print(main, LineKind::Error, lua_tostring(main, -1));
  lua_pop(main, 1);
}

void Scheduler::Update(float seconds) {
  // tasks spawned on the way wait for the next update
  const size_t count = list.size();
  for (size_t i = 0; i < count; i++) {
    Task &task = *list[i];
    if (task.stopped)
      continue;
    if (task.frames > 0) {
      if (--task.frames > 0)
        continue;
    } else {
      task.seconds -= seconds;
      if (task.seconds > 0.0001f)
        continue;
    }
    Resume(task);
  }
  Sweep();
}

void Scheduler::Sweep() {
  for (const auto &task : list) {
    if (task->stopped)
      luaL_unref(main, LUA_REGISTRYINDEX, task->ref);
  }
  list.erase(std::remove_if(list.begin(), list.end(), [](const std::unique_ptr<Task> &task) { return task->stopped; }),
             list.end());
}

int Scheduler::Count() const {
  return static_cast<int>(
      std::count_if(list.begin(), list.end(), [](const std::unique_ptr<Task> &task) { return !task->stopped; }));
}

int Scheduler::StopAll() {
  int count = 0;
  for (const auto &task : list) {
    if (!task->stopped) {
      task->stopped = true;
      count++;
    }
  }
  Sweep();
  return count;
}

void Scheduler::Stop(const std::string &label) {
  for (const auto &task : list) {
    if (task->label == label)
      task->stopped = true;
  }
  Sweep();
}

bool Scheduler::Has(const char *event) const {
  return std::any_of(handlers.begin(), handlers.end(),
                     [event](const Handler &handler) { return handler.event == event; });
}

int Scheduler::Listeners(const char *event) const {
  return (int)std::count_if(handlers.begin(), handlers.end(),
                            [event](const Handler &handler) { return handler.event == event; });
}

bool Scheduler::Emit(const char *event, int nargs) { return Call(event, nullptr, nargs); }

void Scheduler::EmitUse(const Use &use, int nargs) { Call("use", &use, nargs); }

bool Scheduler::UseReplaced(const Use &use) const {
  return std::any_of(handlers.begin(), handlers.end(), [&use](const Handler &handler) {
    return handler.event == "use" && handler.target.instead && Matches(handler.target, use);
  });
}

bool Scheduler::Call(const char *event, const Use *use, int nargs) {
  const int base = lua_gettop(main) - nargs;
  std::vector<int> ids;
  for (const Handler &handler : handlers) {
    if (handler.event == event && (!use || Matches(handler.target, *use)))
      ids.push_back(handler.id);
  }
  // wait() in a handler is an error
  Task *interrupted = running;
  running = nullptr;
  bool done = true;
  for (int id : ids) {
    // a handler may remove the others
    const auto found = std::find_if(handlers.begin(), handlers.end(),
                                    [id](const Handler &handler) { return handler.id == id; });
    if (found == handlers.end())
      continue;
    lua_rawgeti(main, LUA_REGISTRYINDEX, found->ref);
    for (int i = 1; i <= nargs; i++)
      lua_pushvalue(main, base + i);
    // the lines of a handler come from the script that set it
    const SourceScope source(found->owner + " on(" + event + ")");
    done = LuaSandbox::Call(main, nargs, 0) && done;
  }
  running = interrupted;
  lua_settop(main, base);
  return done;
}

int Scheduler::Wait(lua_State *L, int frames, float seconds) {
  // inside a coroutine of the script the yield would not reach the scheduler
  if (!running || running->thread != L || !lua_isyieldable(L))
    return luaL_error(L, "%s", messages.waitOutside.c_str());
  running->frames = frames;
  running->seconds = seconds;
  return lua_yield(L, 0);
}

int Scheduler::LuaWait(lua_State *L) {
  const float seconds = static_cast<float>(luaL_checknumber(L, 1));
  // nothing to wait still lets a frame pass
  return Self(L).Wait(L, seconds > 0 ? 0 : 1, seconds);
}

int Scheduler::LuaWaitFrames(lua_State *L) {
  const lua_Integer frames = luaL_optinteger(L, 1, 1);
  return Self(L).Wait(L, static_cast<int>(std::max<lua_Integer>(1, frames)), 0);
}

int Scheduler::LuaSpawn(lua_State *L) {
  Scheduler &self = Self(L);
  luaL_checktype(L, 1, LUA_TFUNCTION);
  lua_pushvalue(L, 1);
  const Task *task = self.Add(L, 0, self.running ? self.running->label : "event");
  if (!task)
    return luaL_error(L, "%s", self.messages.tooMany.c_str());
  lua_pushinteger(L, task->id);
  return 1;
}

int Scheduler::LuaTaskList(lua_State *L) {
  Scheduler &self = Self(L);
  bool any = false;
  for (const auto &task : self.list) {
    if (task->stopped || task.get() == self.running)
      continue;
    any = true;
    const std::string waits = task->frames > 0 ? Format(self.messages.waitFrames, task->frames)
                                                : Format(self.messages.waitSeconds, task->seconds);
    LuaSandbox::Print(L, LineKind::Output, std::to_string(task->id) + "  " + task->label + "  " + waits);
  }
  if (!any)
    LuaSandbox::Print(L, LineKind::Output, self.messages.noTasks);
  return 0;
}

// by id, by label or, with neither, every task but the one running
int Scheduler::Stop(lua_State *L, int id, const char *label) {
  int count = 0;
  bool self = false;
  for (const auto &task : list) {
    const bool wanted = label ? task->label == label : id ? task->id == id : task.get() != running;
    if (task->stopped || !wanted)
      continue;
    task->stopped = true;
    count++;
    self = self || task.get() == running;
  }
  // a task stopping itself goes no further
  if (self && running->thread == L && lua_isyieldable(L))
    return lua_yield(L, 0);
  lua_pushinteger(L, count);
  return 1;
}

int Scheduler::LuaStop(lua_State *L) {
  if (lua_type(L, 1) == LUA_TSTRING)
    return Self(L).Stop(L, 0, lua_tostring(L, 1));
  const int id = static_cast<int>(luaL_checkinteger(L, 1));
  // no task has the number 0
  return Self(L).Stop(L, id ? id : -1, nullptr);
}

int Scheduler::LuaStopAll(lua_State *L) { return Self(L).Stop(L, 0, nullptr); }

// the second argument of on("use"), no objects with destructors may be alive
// while it is checked: a Lua error would skip them
UseTarget Scheduler::CheckTarget(lua_State *L) {
  bool good = false;
  float point[3] = {};
  float radius = UseTarget().radius;
  const char *name = nullptr;
  const char *region = nullptr;
  if (lua_type(L, 2) == LUA_TSTRING) {
    name = lua_tostring(L, 2);
    good = *name != 0;
  } else if (lua_istable(L, 2)) {
    good = true;
    for (int i = 0; i < 3; i++) {
      const char *axis = i == 0 ? "x" : i == 1 ? "y" : "z";
      if (lua_getfield(L, 2, axis) == LUA_TNIL) {
        lua_pop(L, 1);
        lua_geti(L, 2, i + 1);
      }
      good = good && lua_type(L, -1) == LUA_TNUMBER;
      point[i] = static_cast<float>(lua_tonumber(L, -1));
      good = good && std::isfinite(point[i]);
      lua_pop(L, 1);
    }
    if (lua_getfield(L, 2, "radius") != LUA_TNIL) {
      radius = static_cast<float>(lua_tonumber(L, -1));
      good = good && lua_type(L, -1) == LUA_TNUMBER && std::isfinite(radius) && radius > 0;
    }
    lua_pop(L, 1);
    // stays on the stack while it is used
    if (lua_getfield(L, 2, "region") == LUA_TSTRING)
      region = lua_tostring(L, -1);
  }
  if (!good)
    luaL_error(L, "%s", messages.badTarget.c_str());
  UseTarget target;
  if (name) {
    target.def = name;
  } else {
    target.place = true;
    target.x = point[0];
    target.y = point[1];
    target.z = point[2];
    target.radius = radius;
    if (region)
      target.region = region;
  }
  return target;
}

int Scheduler::LuaOn(lua_State *L) {
  Scheduler &self = Self(L);
  const char *event = luaL_checkstring(L, 1);
  const bool known = std::any_of(std::begin(events), std::end(events),
                                 [event](const char *name) { return std::string(name) == event; });
  if (!known) {
    char text[256];
    snprintf(text, sizeof(text), self.messages.unknownEvent.c_str(), event);
    return luaL_error(L, "%s", text);
  }
  UseTarget target;
  // on("use", what, fn [, instead])
  if (std::string(event) == "use" && !lua_isfunction(L, 2)) {
    // the check leaves values above these
    lua_settop(L, 4);
    target = self.CheckTarget(L);
    luaL_checktype(L, 3, LUA_TFUNCTION);
    target.instead = lua_toboolean(L, 4) != 0;
    lua_settop(L, 3);
  } else {
    luaL_checktype(L, 2, LUA_TFUNCTION);
    // without a target nothing may replace the game
    if (std::string(event) == "use" && lua_toboolean(L, 3))
      return luaL_error(L, "%s", self.messages.badTarget.c_str());
    lua_settop(L, 2);
  }
  if (self.subscribe && !self.Has(event) && !self.subscribe(event)) {
    lua_pushnil(L);
    lua_pushstring(L, self.messages.noEvent.c_str());
    return 2;
  }
  const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
  self.handlers.push_back({++self.lastHandler, event, ref, target, self.running ? self.running->label : "event"});
  lua_pushinteger(L, self.lastHandler);
  return 1;
}

int Scheduler::LuaOff(lua_State *L) {
  Scheduler &self = Self(L);
  const lua_Integer id = luaL_checkinteger(L, 1);
  for (auto it = self.handlers.begin(); it != self.handlers.end(); ++it) {
    if (it->id == id) {
      luaL_unref(L, LUA_REGISTRYINDEX, it->ref);
      self.handlers.erase(it);
      break;
    }
  }
  return 0;
}

} // namespace LuaTasks
