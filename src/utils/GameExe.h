#pragma once
#include <string>

// All addresses in the mod are for the code of the Steam Fable.exe. If the code
// is different the mod must not touch the game at all.
namespace GameExe {

// Looks at the running exe, call before the first patch
bool Check();

bool Supported();

// why the exe was turned down, for the log and the menu
const std::string& Problem();

}
