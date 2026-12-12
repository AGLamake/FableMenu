#pragma once
#include "LuaSandbox.h"

// native.hook: a Lua function in place of any function of the process. The
// handler gets the arguments, calls the original with call_original if it wants
// and returns the result. It runs on the game thread only, calls from other
// threads go straight to the original. Knows nothing about the game.
namespace LuaHook {

// texts shown to the player, the specifiers have to stay
struct Messages {
  std::string badSignature = "bad signature '%s', expected like \"i32,ptr->void\"";
  std::string badConvention = "unknown convention '%s', use cdecl, stdcall or thiscall";
  std::string noThis = "thiscall needs the object as the first argument";
  std::string tooMany = "no more than %d hooks";
  std::string taken = "address 0x%08X is hooked already";
  std::string failed = "can't hook the address 0x%08X";
  std::string badMemory = "can't access memory at 0x%08X";
  std::string outside = "call_original works only inside a hook handler";
  std::string badCount = "call_original takes %d arguments or none";
  std::string badResult = "the hook handler returned a value of a wrong type";
  std::string crashed = "game call crashed, save into a new slot and restart the game";
};

// the address a userdata argument stands for, or a Lua error
using ToPointer = void *(*)(lua_State *, int);

// Adds call_original; the calling thread is the one handlers run on
void Open(lua_State *L, ToPointer toPointer, const Messages &messages);
// Takes every hook off, before the state is closed
void Close();
// A handler is running, the state must not be closed or driven now
bool Active();

// hook and unhook, ends with a null name
const luaL_Reg *Functions();

} // namespace LuaHook
