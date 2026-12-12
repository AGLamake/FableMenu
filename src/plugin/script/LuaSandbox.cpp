#include "LuaSandbox.h"
#include <cstring>

namespace LuaSandbox {

namespace {

struct Context {
  Output out;
  long long limit;
  long long count;
  std::string tooLong;
  // calls and resumes that are under way
  int running;
};

// the hook is called every this many instructions
const int hookStep = 1000;
// a printed line goes to the log, so it counts as this many
const int slowCost = 1000;

// print and pcall under the limit, and no finalizers: they run without the hook
const char *const prelude = R"(
local pcall, pack, unpack = pcall, table.pack, table.unpack
function xpcall(f, handler, ...)
  local r = pack(pcall(f, ...))
  if r[1] then return unpack(r, 1, r.n) end
  return false, handler(r[2])
end
)";

Context *Get(lua_State *L) { return *static_cast<Context **>(lua_getextraspace(L)); }

void CountHook(lua_State *L, lua_Debug *);

// Adds to what the run has used. Past the limit every next instruction fails
// too, so a protected call in a loop can't keep it going.
void Spend(lua_State *L, int cost) {
  Context *context = Get(L);
  context->count += cost;
  if (context->limit > 0 && context->count > context->limit) {
    lua_sethook(L, CountHook, LUA_MASKCOUNT, 1);
    luaL_error(L, "%s", context->tooLong.c_str());
  }
}

void CountHook(lua_State *L, lua_Debug *) { Spend(L, hookStep); }

void Rearm(lua_State *L) {
  Get(L)->count = 0;
  lua_sethook(L, CountHook, LUA_MASKCOUNT, hookStep);
}

struct Running {
  explicit Running(lua_State *L) : context(Get(L)) { context->running++; }
  ~Running() { context->running--; }
  Context *context;
};

bool Protected(lua_State *L, int nargs, int nresults) {
  const int base = lua_gettop(L) - nargs;
  lua_pushcfunction(L, [](lua_State *L) -> int {
    const char *message = lua_tostring(L, 1);
    if (!message)
      message = luaL_tolstring(L, 1, nullptr);
    luaL_traceback(L, L, message, 1);
    return 1;
  });
  lua_insert(L, base);
  int status;
  {
    Running running(L);
    status = lua_pcall(L, nargs, nresults, base);
  }
  lua_remove(L, base);
  if (status != LUA_OK) {
    const char *message = lua_tostring(L, -1);
    Print(L, LineKind::Error, message ? message : "error");
    lua_pop(L, 1);
    return false;
  }
  return true;
}

// the values from index 'first' to the top, as print shows them
std::string Join(lua_State *L, int first) {
  std::string text;
  const int top = lua_gettop(L);
  for (int i = first; i <= top; i++) {
    if (i > first)
      text += '\t';
    size_t length;
    const char *value = luaL_tolstring(L, i, &length);
    text.append(value, length);
    lua_pop(L, 1);
  }
  return text;
}

int PrintFunction(lua_State *L) {
  Spend(L, slowCost);
  Print(L, LineKind::Output, Join(L, 1));
  return 0;
}

// load with text chunks only: a compiled chunk can break the state
int LoadText(lua_State *L) {
  lua_settop(L, 4);
  lua_pushliteral(L, "t");
  lua_replace(L, 3);
  lua_pushvalue(L, lua_upvalueindex(1));
  lua_insert(L, 1);
  lua_call(L, 4, LUA_MULTRET);
  return lua_gettop(L);
}

int SetMetatable(lua_State *L) {
  if (lua_istable(L, 2)) {
    lua_pushliteral(L, "__gc");
    if (lua_rawget(L, 2) != LUA_TNIL)
      return luaL_argerror(L, 2, "__gc is not allowed");
    lua_pop(L, 1);
  }
  lua_settop(L, 2);
  lua_pushvalue(L, lua_upvalueindex(1));
  lua_insert(L, 1);
  lua_call(L, 2, 1);
  return 1;
}

void Require(lua_State *L, const char *name, lua_CFunction open) {
  luaL_requiref(L, name, open, 1);
  lua_pop(L, 1);
}

void KeepOnly(lua_State *L, const char *library, const char *const *keep) {
  lua_getglobal(L, library);
  lua_newtable(L);
  for (const char *const *name = keep; *name; name++) {
    lua_getfield(L, -2, *name);
    lua_setfield(L, -2, *name);
  }
  lua_setglobal(L, library);
  lua_pop(L, 1);
}

} // namespace

lua_State *Open(Output out, long long instructionLimit, const std::string &tooLong) {
  lua_State *L = luaL_newstate();
  if (!L)
    return nullptr;
  *static_cast<Context **>(lua_getextraspace(L)) = new Context{std::move(out), instructionLimit, 0, tooLong, 0};

  Require(L, LUA_GNAME, luaopen_base);
  Require(L, LUA_STRLIBNAME, luaopen_string);
  Require(L, LUA_TABLIBNAME, luaopen_table);
  Require(L, LUA_MATHLIBNAME, luaopen_math);
  Require(L, LUA_COLIBNAME, luaopen_coroutine);
  Require(L, LUA_UTF8LIBNAME, luaopen_utf8);
  Require(L, LUA_OSLIBNAME, luaopen_os);
  static const char *const osKept[] = {"clock", "time", "date", nullptr};
  KeepOnly(L, LUA_OSLIBNAME, osKept);
  // luaL_requiref also keeps them in package.loaded
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);

  for (const char *gone : {"dofile", "loadfile"}) {
    lua_pushnil(L);
    lua_setglobal(L, gone);
  }
  lua_getglobal(L, "load");
  lua_pushcclosure(L, LoadText, 1);
  lua_setglobal(L, "load");
  lua_getglobal(L, "setmetatable");
  lua_pushcclosure(L, SetMetatable, 1);
  lua_setglobal(L, "setmetatable");
  lua_pushcfunction(L, PrintFunction);
  lua_setglobal(L, "print");
  if (luaL_loadbufferx(L, prelude, strlen(prelude), "=sandbox", "t") != LUA_OK || lua_pcall(L, 0, 0, 0) != LUA_OK)
    lua_pop(L, 1);

  Rearm(L);
  return L;
}

void Close(lua_State *L) {
  if (!L)
    return;
  Context *context = Get(L);
  lua_close(L);
  delete context;
}

void SetInstructionLimit(lua_State *L, long long limit) { Get(L)->limit = limit; }

void Charge(lua_State *L) { Spend(L, slowCost); }

void Print(lua_State *L, LineKind kind, const std::string &text) {
  Context *context = Get(L);
  if (context->out)
    context->out(kind, text);
}

bool Call(lua_State *L, int nargs, int nresults) {
  Rearm(L);
  return Protected(L, nargs, nresults);
}

bool CallInside(lua_State *L, int nargs, int nresults) {
  if (!Get(L)->running)
    return Call(L, nargs, nresults);
  lua_sethook(L, CountHook, LUA_MASKCOUNT, hookStep);
  return Protected(L, nargs, nresults);
}

bool Compile(lua_State *L, const std::string &line) {
  // an expression first, so that "1+1" prints 2
  const std::string expression = "return " + line;
  if (luaL_loadbufferx(L, expression.c_str(), expression.size(), "=console", "t") == LUA_OK)
    return true;
  lua_pop(L, 1);
  if (luaL_loadbufferx(L, line.c_str(), line.size(), "=console", "t") == LUA_OK)
    return true;
  Print(L, LineKind::Error, lua_tostring(L, -1));
  lua_pop(L, 1);
  return false;
}

void PrintValues(lua_State *L, int count) {
  if (count <= 0)
    return;
  // tostring of a value may fail as well
  lua_pushcfunction(L, [](lua_State *L) -> int {
    lua_pushstring(L, Join(L, 1).c_str());
    return 1;
  });
  lua_insert(L, lua_gettop(L) - count);
  if (Call(L, count, 1)) {
    Print(L, LineKind::Output, lua_tostring(L, -1));
    lua_pop(L, 1);
  }
}

int Resume(lua_State *thread, lua_State *from, int nargs, int *nresults) {
  Rearm(thread);
  Running running(thread);
  return lua_resume(thread, from, nargs, nresults);
}

} // namespace LuaSandbox
