// dllmain.cpp : Defines the entry point for the DLL application.
#include "pch.h"
#include "gui/dx9hook.h"
#include "gui/log.h"
#include "gui/notifications.h"

#include "utils/MemoryMgr.h"

#include "fable/HUD.h"
#include "fable/GameCamera.h"
#include "helper/eMouse.h"


#include "plugin/Menu.h"
#include "plugin/Settings.h"
#include "utils/ModPaths.h"

#include <mutex>



using namespace Memory::VP;
int GenericTrueReturn() { return 1; }
int GenericFalseReturn() { return 0; }
void GenericDummy() { }

// The game opens its fullscreen device at its own 4:3 size and the frontend is
// stretched onto the monitor, the mouse no longer matches the picture. Give it
// the desktop size instead, so the frontend is drawn at the native resolution.
decltype(&Direct3DCreate9) originalDirect3DCreate9 = nullptr;
using CreateDeviceFn = HRESULT(WINAPI *)(IDirect3D9 *, UINT, D3DDEVTYPE, HWND, DWORD,
                                         D3DPRESENT_PARAMETERS *, IDirect3DDevice9 **);
static CreateDeviceFn originalCreateDevice = nullptr;

static HRESULT WINAPI CreateDeviceHook(IDirect3D9 *self, UINT adapter, D3DDEVTYPE type, HWND window,
                                       DWORD flags, D3DPRESENT_PARAMETERS *params, IDirect3DDevice9 **device)
{
	FitFullscreenBackBuffer(self, adapter, params);
	return originalCreateDevice(self, adapter, type, window, flags, params, device);
}

static IDirect3D9 *WINAPI Direct3DCreate9Hook(UINT sdkVersion)
{
	IDirect3D9 *d3d = originalDirect3DCreate9(sdkVersion);
	static std::once_flag hooked;
	if (d3d)
	{
		std::call_once(hooked, [d3d]
		{
			// CreateDevice is slot 16 of IDirect3D9
			void **vtable = *reinterpret_cast<void ***>(d3d);
			if (MH_CreateHook(vtable[16], reinterpret_cast<void *>(&CreateDeviceHook),
			                  reinterpret_cast<void **>(&originalCreateDevice)) == MH_OK)
				MH_EnableHook(vtable[16]);
		});
	}
	return d3d;
}

static void InstallDeviceSizeHook()
{
	HMODULE d3d9 = LoadLibraryW(L"d3d9.dll");
	const MH_STATUS init = MH_Initialize();
	if (!d3d9 || (init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED))
		return;
	FARPROC create = GetProcAddress(d3d9, "Direct3DCreate9");
	if (!create)
		return;
	if (MH_CreateHook(reinterpret_cast<void *>(create), reinterpret_cast<void *>(&Direct3DCreate9Hook),
	                  reinterpret_cast<void **>(&originalDirect3DCreate9)) == MH_OK)
		MH_EnableHook(reinterpret_cast<void *>(create));
}

void Init()
{
	if (SettingsMgr->bNativeFullscreen)
		InstallDeviceSizeHook();

#ifdef _DEBUG
	AllocConsole();
	freopen("CONIN$", "r", stdin);
	freopen("CONOUT$", "w", stdout);
	freopen("CONOUT$", "w", stderr);
#endif // DEBUG

	Notifications->Init();

	InjectHook(0x4162E3, HookRegularUpdate);
	InjectHook(0x4A5DFB, HookWorldUpdate);
	InjectHook(0x69B7F4, &CGameCameraManager::Update);
	InjectHook(0x69EAEE, HUD::Display);
	Patch(0x1237A00, &CInputProcessCameraLookAround::Update);

	if (!(SettingsMgr->iOverwriteConstantFPS == 15))
	{
		static int newUpdate = SettingsMgr->iOverwriteConstantFPS;
		Patch<int>(0x41677B, (int)&newUpdate);
	}

	if (SettingsMgr->bSlowMotionEffectsEverything)
		InjectHook(0x4C9920, GenericTrueReturn, PATCH_JUMP);

	Patch<bool>(0x137544A, SettingsMgr->bUseBuiltInWindowedMode ^ 1);
	Patch<int>(0x137545C, SettingsMgr->iDefaultX);
	Patch<int>(0x1375460, SettingsMgr->iDefaultY);

	InjectHook(0xB5237F, HookEngineWeatherConstructor, PATCH_CALL);
	InitializeWeatherControl();

	// change dinput coop level
	Patch<char>(0xAB5786 + 1, 10);

	HANDLE h = 0;

	h = CreateThread(NULL, 0, DX9Hook_Thread, 0, NULL, 0);

	if (!(h == nullptr)) CloseHandle(h);
}


extern "C"
{
	__declspec(dllexport) void InitializeASI()
	{
		eLog::Initialize(SettingsMgr->bDetailedLog);
		LogInfo("FableMenu %s, files in %s", FABLEMENU_VERSION, GetModDir().c_str());
		LogInfo("Language: %s", SettingsMgr->language.c_str());
		Init();
	}
}


BOOL WINAPI DllMain(HMODULE hMod, DWORD dwReason, LPVOID lpReserved)
{
	switch (dwReason)
	{
	case DLL_PROCESS_ATTACH:
		break;
	case DLL_PROCESS_DETACH:
		GUIImplementationDX9::Shutdown();
		break;
	}
	return TRUE;
}
