#pragma once

// game.*: the functions of CGameScriptInterface for Lua. Every one of them was
// matched with the Steam Fable.exe by its place in the class table and the size
// of its arguments.
namespace LuaGame {

// Adds them to the functions of LuaHost
void Register();

} // namespace LuaGame
