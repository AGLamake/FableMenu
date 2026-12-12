#pragma once
#include "LuaSandbox.h"

// native.read, native.write and native.call: any memory and any function of
// the process. A bad address or a crash in a call is a Lua error. Knows
// nothing about the game.
namespace LuaNative {

// texts shown to the player, the specifiers have to stay
struct Messages {
  std::string badType = "unknown type '%s'";
  std::string badConvention = "unknown convention '%s', use cdecl, stdcall or thiscall";
  std::string badMemory = "can't access memory at 0x%08X";
  std::string crashed = "game call crashed, save into a new slot and restart the game";
  std::string tooMany = "too many arguments";
  std::string noThis = "thiscall needs the object as the first argument";
};

// the address a userdata argument stands for, or a Lua error
using ToPointer = void *(*)(lua_State *, int);

void Configure(ToPointer toPointer, const Messages &messages);

// read, write and call, ends with a null name
const luaL_Reg *Functions();

} // namespace LuaNative
