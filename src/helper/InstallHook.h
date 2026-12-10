#pragma once

// Puts a MinHook hook in place and turns it on, what went wrong goes to the log.
// On failure original is left null.
bool InstallHook(const char* name, void* target, void* detour, void** original);
