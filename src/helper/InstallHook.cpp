#include "InstallHook.h"
#include "../gui/log.h"
#include "../minhook/include/MinHook.h"

bool InstallHook(const char* name, void* target, void* detour, void** original)
{
	MH_STATUS s = MH_Initialize();
	if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED)
	{
		LogError("Failed to initialize MinHook! Error code: (MH)%d", s);
		return false;
	}

	s = target ? MH_CreateHook(target, detour, original) : MH_ERROR_NOT_EXECUTABLE;
	if (s == MH_OK)
	{
		s = MH_EnableHook(target);
		if (s != MH_OK)
		{
			MH_RemoveHook(target);
			*original = nullptr;
		}
	}

	if (s != MH_OK)
	{
		LogError("Failed to hook %s! Error code: (MH)%d", name, s);
		return false;
	}

	LogInfo("%s hooked!", name);
	return true;
}
