#pragma once

// Calls into the game that may crash it
namespace LuaGuard {

// False if the call ran into a hardware fault, such as a bad pointer. C++
// exceptions, Lua errors among them, pass through. The game may be left half
// changed after a fault.
bool Run(void (*call)(void *), void *data);

} // namespace LuaGuard
