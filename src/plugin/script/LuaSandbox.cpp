#include "LuaSandbox.h"
#include <cstring>

namespace LuaSandbox {

namespace {

struct Context {
  Output out;
  long long limit;
  long long count;
  std::string tooLong;
};

// the hook is called every this many instructions
const int hookStep = 1000;

Context *Get(lua_State *L) { return *static_cast<Context **>(lua_getextraspace(L)); }

void CountHook(lua_State *L, lua_Debug *) {
  Context *context = Get(L);
  context->count += hookStep;
  if (context->limit > 0 && context->count > context->limit) {
    context->count = 0;
    luaL_error(L, "%s", context->tooLong.c_str());
  }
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
  Print(L, LineKind::Output, Join(L, 1));
  return 0;
}

int Traceback(lua_State *L) {
  const char *message = lua_tostring(L, 1);
  if (!message)
    message = luaL_tolstring(L, 1, nullptr);
  luaL_traceback(L, L, message, 1);
  return 1;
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
  *static_cast<Context **>(lua_getextraspace(L)) = new Context{std::move(out), instructionLimit, 0, tooLong};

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
  lua_pushcfunction(L, PrintFunction);
  lua_setglobal(L, "print");

  lua_sethook(L, CountHook, LUA_MASKCOUNT, hookStep);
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

void Print(lua_State *L, LineKind kind, const std::string &text) {
  Context *context = Get(L);
  if (context->out)
    context->out(kind, text);
}

bool Call(lua_State *L, int nargs, int nresults) {
  const int base = lua_gettop(L) - nargs;
  lua_pushcfunction(L, Traceback);
  lua_insert(L, base);
  Get(L)->count = 0;
  const int status = lua_pcall(L, nargs, nresults, base);
  lua_remove(L, base);
  if (status != LUA_OK) {
    const char *message = lua_tostring(L, -1);
    Print(L, LineKind::Error, message ? message : "error");
    lua_pop(L, 1);
    return false;
  }
  return true;
}

void RunLine(lua_State *L, const std::string &line) {
  const int top = lua_gettop(L);
  // an expression first, so that "1+1" prints 2
  const std::string expression = "return " + line;
  if (luaL_loadbufferx(L, expression.c_str(), expression.size(), "=console", "t") != LUA_OK) {
    lua_pop(L, 1);
    if (luaL_loadbufferx(L, line.c_str(), line.size(), "=console", "t") != LUA_OK) {
      Print(L, LineKind::Error, lua_tostring(L, -1));
      lua_settop(L, top);
      return;
    }
  }
  if (Call(L, 0, LUA_MULTRET) && lua_gettop(L) > top) {
    // tostring of a result may fail as well
    lua_pushcfunction(L, [](lua_State *L) -> int {
      lua_pushstring(L, Join(L, 1).c_str());
      return 1;
    });
    lua_insert(L, top + 1);
    if (Call(L, lua_gettop(L) - top - 1, 1))
      Print(L, LineKind::Output, lua_tostring(L, -1));
  }
  lua_settop(L, top);
}

} // namespace LuaSandbox
