#pragma once
#include <functional>
#include <string>

// Lua is built as C++ here, so its headers are included without extern "C"
#include "../../lua/lua.h"
#include "../../lua/lauxlib.h"
#include "../../lua/lualib.h"

// A Lua state with only what a script needs: base, string, table, math,
// coroutine, utf8 and os.clock/time/date. No files, programs, libraries or
// compiled chunks. Knows nothing about the game.
namespace LuaSandbox {

enum class LineKind { Input, Output, Error, Info };
using Output = std::function<void(LineKind, const std::string &)>;

// tooLong is the error text when a run passes instructionLimit
lua_State *Open(Output out, long long instructionLimit, const std::string &tooLong);
void Close(lua_State *L);
void SetInstructionLimit(lua_State *L, long long limit);

// One line of the console: printed back as an expression if it is one,
// otherwise run as a statement. Errors come with a traceback.
void RunLine(lua_State *L, const std::string &line);
// Calls the function on top of the stack with nargs below it, under the
// instruction limit; false and the error printed if it fails
bool Call(lua_State *L, int nargs, int nresults);

void Print(lua_State *L, LineKind kind, const std::string &text);

} // namespace LuaSandbox
