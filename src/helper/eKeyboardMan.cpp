#include "eKeyboardMan.h"
#include <Windows.h>

eVKKeyCode eKeyboardMan::GetLastKey()
{
	eVKKeyCode key = VK_KEY_NULL;
	for (int i = 0; i < VK_KEY_MAX; i++)
	{
		if (GetKeyState(i) & 0x8000)
		{
			key = (eVKKeyCode)i;
			break;
		}
	}
	return key;
}

// The code GetKeyNameText takes. Extended keys share scan codes with the number
// pad, without the flag Insert would be called "Num 0".
static LONG KeyNameCode(int code)
{
	const LONG extended = 1 << 24;
	switch (code)
	{
	case VK_SNAPSHOT:
		return (0x37 << 16) | extended;
	case VK_PAUSE:
		return 0x45 << 16;
	case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
	case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT:
	case VK_NUMLOCK: case VK_DIVIDE: case VK_RCONTROL: case VK_RMENU:
	case VK_LWIN: case VK_RWIN: case VK_APPS:
		return (MapVirtualKey(code, MAPVK_VK_TO_VSC) << 16) | extended;
	default:
		return MapVirtualKey(code, MAPVK_VK_TO_VSC) << 16;
	}
}

std::string eKeyboardMan::KeyToString(int code)
{
	wchar_t name[128] = {};
	char utf8[512] = {};
	if (!GetKeyNameTextW(KeyNameCode(code), name, _countof(name)) ||
	    !WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, sizeof(utf8), NULL, NULL))
		return "Unknown";
	return utf8;
}

EInputKey eKeyboardMan::GetInputFromVKKeyCode(int code)
{
	for (int i = 0; i < (int)_countof(gameKeyCodes); i++)
	{
		if (gameKeyCodes[i] == code)
		{
			return (EInputKey)i;
		}
	}

	return KB_NULL;
}