#include "RemoteMouse.h"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <cstdlib>
#include <string>
#include "../gui/log.h"
#include "../minhook/include/MinHook.h"
#include "../plugin/Settings.h"

#pragma comment(lib, "dxguid.lib")

namespace RemoteMouse {

void Tracker::Take(long &x, long &y)
{
	POINT point;
	x = 0;
	y = 0;
	if (!GetCursorPos(&point))
		return;
	if (valid)
	{
		x = point.x - last.x;
		y = point.y - last.y;
	}
	last = point;
	valid = true;
}

namespace {

using GetDeviceStateFn = HRESULT(WINAPI *)(void *, DWORD, void *);
using GetDeviceDataFn = HRESULT(WINAPI *)(void *, DWORD, DIDEVICEOBJECTDATA *, DWORD *, DWORD);

// ANSI and Unicode devices have their own functions
GetDeviceStateFn originalState[2];
GetDeviceDataFn originalData[2];

Tracker tracker;
long pendingX = 0;
long pendingY = 0;

bool IsMouse(void *device)
{
	DIDEVCAPS caps = {};
	caps.dwSize = sizeof(caps);
	return SUCCEEDED(static_cast<IDirectInputDevice8A *>(device)->GetCapabilities(&caps)) &&
		LOBYTE(caps.dwDevType) == DI8DEVTYPE_MOUSE;
}

// detailed log only: how far DirectInput and the cursor went in the last second
void Compare(long inputX, long inputY, long cursorX, long cursorY)
{
	static long input = 0, cursor = 0;
	static DWORD since = 0;
	input += labs(inputX) + labs(inputY);
	cursor += labs(cursorX) + labs(cursorY);
	if (GetTickCount() - since < 1000)
		return;
	if (input || cursor)
		LogDebug("Mouse moved: DirectInput %ld, cursor %ld", input, cursor);
	input = cursor = 0;
	since = GetTickCount();
}

void Collect()
{
	long x, y;
	tracker.Take(x, y);
	pendingX += x;
	pendingY += y;
}

template <int N>
HRESULT WINAPI StateHook(void *device, DWORD size, void *data)
{
	const HRESULT result = originalState[N](device, size, data);
	if (FAILED(result) || !SettingsMgr->bRemoteMouse || !data ||
		(size != sizeof(DIMOUSESTATE) && size != sizeof(DIMOUSESTATE2)))
		return result;

	DIMOUSESTATE *state = static_cast<DIMOUSESTATE *>(data);
	Collect();
	Compare(state->lX, state->lY, pendingX, pendingY);
	state->lX = pendingX;
	state->lY = pendingY;
	pendingX = pendingY = 0;
	return result;
}

template <int N>
HRESULT WINAPI DataHook(void *device, DWORD size, DIDEVICEOBJECTDATA *data, DWORD *count, DWORD flags)
{
	const HRESULT result = originalData[N](device, size, data, count, flags);
	if (FAILED(result) || !SettingsMgr->bRemoteMouse || !data || !count || (flags & DIGDD_PEEK) ||
		!IsMouse(device))
		return result;

	Collect();
	const long cursorX = pendingX, cursorY = pendingY;
	long inputX = 0, inputY = 0;
	char *item = reinterpret_cast<char *>(data);
	for (DWORD i = 0; i < *count; i++, item += size)
	{
		DIDEVICEOBJECTDATA *event = reinterpret_cast<DIDEVICEOBJECTDATA *>(item);
		if (event->dwOfs == DIMOFS_X)
		{
			inputX += static_cast<long>(event->dwData);
			event->dwData = static_cast<DWORD>(pendingX);
			pendingX = 0;
		}
		else if (event->dwOfs == DIMOFS_Y)
		{
			inputY += static_cast<long>(event->dwData);
			event->dwData = static_cast<DWORD>(pendingY);
			pendingY = 0;
		}
	}
	Compare(inputX, inputY, cursorX - pendingX, cursorY - pendingY);
	return result;
}

template <int N>
void HookDevice(IUnknown *device)
{
	void **vtable = *reinterpret_cast<void ***>(device);
	// GetDeviceState and GetDeviceData
	if (MH_CreateHook(vtable[9], reinterpret_cast<void *>(&StateHook<N>),
		reinterpret_cast<void **>(&originalState[N])) == MH_OK)
		MH_EnableHook(vtable[9]);
	if (MH_CreateHook(vtable[10], reinterpret_cast<void *>(&DataHook<N>),
		reinterpret_cast<void **>(&originalData[N])) == MH_OK)
		MH_EnableHook(vtable[10]);
}

template <class Input, class Device, int N>
bool HookInput(FARPROC create, REFIID id)
{
	using CreateFn = HRESULT(WINAPI *)(HINSTANCE, DWORD, REFIID, void **, IUnknown *);
	Input *input = nullptr;
	if (FAILED(reinterpret_cast<CreateFn>(create)(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, id,
		reinterpret_cast<void **>(&input), nullptr)))
		return false;
	Device *device = nullptr;
	const bool created = SUCCEEDED(input->CreateDevice(GUID_SysMouse, &device, nullptr));
	if (created)
	{
		HookDevice<N>(device);
		device->Release();
	}
	input->Release();
	return created;
}

}

void Install()
{
	// the system library, the one in the game folder is the plugin loader
	char path[MAX_PATH] = {};
	GetSystemDirectoryA(path, MAX_PATH);
	HMODULE dinput = LoadLibraryA((std::string(path) + "\\dinput8.dll").c_str());
	FARPROC create = dinput ? GetProcAddress(dinput, "DirectInput8Create") : nullptr;
	if (!create)
	{
		LogWarning("Remote mouse: no DirectInput");
		return;
	}
	const bool ansi = HookInput<IDirectInput8A, IDirectInputDevice8A, 0>(create, IID_IDirectInput8A);
	const bool wide = HookInput<IDirectInput8W, IDirectInputDevice8W, 1>(create, IID_IDirectInput8W);
	LogInfo("Remote mouse: hooked (ansi %d, unicode %d)", ansi, wide);
}

}
