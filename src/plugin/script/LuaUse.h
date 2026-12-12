#pragma once

// The hero using a thing, for on("use"): signs, chests, levers and the like
namespace LuaUse {

// Once a handler asks for it. False if this Fable.exe is not the known one
bool Install();

} // namespace LuaUse
