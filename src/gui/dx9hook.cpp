#include "dx9hook.h"
#include "../helper/InstallHook.h"
#include "../helper/AbsoluteMouse.h"
#include "../plugin/Settings.h"

// Device used only to read the vtable, everything goes away with it.
struct ProbeDevice
{
	IDirect3D9* d3d9 = nullptr;
	IDirect3DDevice9* device = nullptr;
	HWND window = nullptr;
	ATOM windowClass = 0;

	~ProbeDevice()
	{
		if (device)
			device->Release();
		if (d3d9)
			d3d9->Release();
		if (window)
			DestroyWindow(window);
		if (windowClass)
			UnregisterClassW((LPCWSTR)windowClass, GetModuleHandleW(nullptr));
	}
};

DX9Hook::DX9Hook()
{
	resetPtr = 0;
	resetOriginalPtr = 0;
	endScenePtr = 0;
	endSceneOriginalPtr = 0;
	presentPtr = 0;
	presentOriginalPtr = 0;
}

DX9Hook::~DX9Hook()
{
	MH_DisableHook((void*)resetPtr);
	MH_DisableHook((void*)endScenePtr);
	MH_DisableHook((void*)presentPtr);
}

bool DX9Hook::Initialize()
{
	LogInfo("Init");
	HWND hWnd = GetDesktopWindow();
	ProbeDevice probe;

	auto create = originalDirect3DCreate9;
	if (!create)
	{
		HMODULE hDX9 = LoadLibraryW(L"d3d9.dll");
		if (!hDX9)
		{
			LogError("Failed to obtain d3d9.dll! Error code: %d", GetLastError());
			return false;
		}

		create = (decltype(create))GetProcAddress(hDX9, "Direct3DCreate9");
		if (!create)
		{
			LogError("Failed to obtain Direct3DCreate9! Error code: %d", GetLastError());
			return false;
		}
	}

	probe.d3d9 = create(D3D_SDK_VERSION);
	if (!probe.d3d9)
	{
		LogError("Failed to create D3D9.");
		return false;
	}

	D3DPRESENT_PARAMETERS params;
	ZeroMemory(&params, sizeof(D3DPRESENT_PARAMETERS));

	params.BackBufferFormat = D3DFMT_UNKNOWN;
	params.BackBufferCount = 1;
	params.MultiSampleType = D3DMULTISAMPLE_NONE;
	params.MultiSampleQuality = NULL;
	params.SwapEffect = D3DSWAPEFFECT_DISCARD;
	params.hDeviceWindow = hWnd;
	params.Windowed = TRUE;
	params.EnableAutoDepthStencil = 0;
	params.AutoDepthStencilFormat = D3DFMT_UNKNOWN;
	params.Flags = NULL;
	params.FullScreen_RefreshRateInHz = 0;
	params.PresentationInterval = 0;

	HRESULT hResult = probe.d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, hWnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT, &params, &probe.device);

	// wrappers such as dgVoodoo2 have no null device, a real one on a hidden window gives the same vtable
	if (FAILED(hResult))
	{
		LogWarning("No NULLREF device (0x%X), trying HAL", hResult);
		WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
		wc.lpfnWndProc = DefWindowProcW;
		wc.hInstance = GetModuleHandleW(nullptr);
		wc.lpszClassName = L"FableMenuDX9Probe";
		probe.windowClass = RegisterClassExW(&wc);
		probe.window = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
		if (probe.window)
		{
			params.hDeviceWindow = probe.window;
			hResult = probe.d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, probe.window, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT, &params, &probe.device);
		}
	}

	if (FAILED(hResult) || !probe.device)
	{
		LogError("Failed to create D3D9 device. Error code: 0x%X", hResult);
		return false;
	}

	uintptr_t* vTable = *(uintptr_t**)(probe.device);

	if (vTable == nullptr)
	{
		LogError("Could not obtain D3D9 vTable!");
		return false;
	}

	resetPtr = vTable[16];
	presentPtr = vTable[17];
	endScenePtr = vTable[42];

	LogDebug("D3D9 vTable: 0x%p", vTable);
	LogDebug("D3D9 EndScene: 0x%p", endScenePtr);
	LogDebug("D3D9 Reset: 0x%p", resetPtr);
	LogDebug("D3D9 Present: 0x%p", presentPtr);

	if (!endScenePtr || !resetPtr)
	{
		LogError("Empty D3D9 vTable!");
		return false;
	}

	LogInfo("Finished");
	return true;
}

bool DX9Hook::Enable()
{
	LogInfo("Init");

	// Reset goes first, a reset must not miss what the menu creates in EndScene
	if (!InstallHook("Reset", (void*)resetPtr, Reset, (void**)&resetOriginalPtr))
		return false;

	if (!InstallHook("EndScene", (void*)endScenePtr, EndScene, (void**)&endSceneOriginalPtr))
		return false;

	// only tells where a frame ends, the menu works without it
	InstallHook("Present", (void*)presentPtr, Present, (void**)&presentOriginalPtr);

	LogInfo("Finished");
	return true;
}

DX9Hook* DX9Hook::Get()
{
	// both the hook thread and the game come here
	static DX9Hook* gD3D9Hook = new DX9Hook();

	return gD3D9Hook;
}

uintptr_t DX9Hook::GetEndSceneAddress()
{
	return endSceneOriginalPtr;
}

uintptr_t DX9Hook::GetResetAddress()
{
	return resetOriginalPtr;
}

uintptr_t DX9Hook::GetPresentAddress()
{
	return presentOriginalPtr;
}

void DX9Hook::OnEndScene(LPDIRECT3DDEVICE9 pDevice)
{
	GUIImplementationDX9::OnEndScene(pDevice);
}

static bool HasDisplayMode(IDirect3D9* d3d, UINT adapter, D3DFORMAT format, UINT width, UINT height, UINT rate)
{
	const UINT count = d3d->GetAdapterModeCount(adapter, format);
	for (UINT i = 0; i < count; i++)
	{
		D3DDISPLAYMODE mode;
		if (SUCCEEDED(d3d->EnumAdapterModes(adapter, format, i, &mode)) &&
		    mode.Width == width && mode.Height == height && mode.RefreshRate == rate)
			return true;
	}
	return false;
}

static void LogDeviceParams(IDirect3D9* d3d, UINT adapter, D3DPRESENT_PARAMETERS* params)
{
	D3DDISPLAYMODE mode = {};
	d3d->GetAdapterDisplayMode(adapter, &mode);
	RECT client = {};
	if (params->hDeviceWindow)
		GetClientRect(params->hDeviceWindow, &client);
	LogInfo("Device: windowed %d, backbuffer %ux%u, adapter mode %ux%u, window client %ldx%ld",
	        params->Windowed, params->BackBufferWidth, params->BackBufferHeight, mode.Width, mode.Height,
	        client.right - client.left, client.bottom - client.top);
}

void FitFullscreenBackBuffer(IDirect3D9* d3d, UINT adapter, D3DPRESENT_PARAMETERS* params)
{
	if (params)
		LogDeviceParams(d3d, adapter, params);
	if (!SettingsMgr->bNativeFullscreen || !params)
		return;

	// windowed: the frontend asks for 1024x768 on a reset, keep the window's size
	if (params->Windowed)
	{
		const UINT width = SettingsMgr->iDefaultX, height = SettingsMgr->iDefaultY;
		if (width && height && (params->BackBufferWidth != width || params->BackBufferHeight != height))
		{
			params->BackBufferWidth = width;
			params->BackBufferHeight = height;
			LogInfo("Windowed backbuffer set to %ux%u", width, height);
		}
		return;
	}

	// the display mode is in real pixels, GetSystemMetrics is scaled by DPI
	D3DDISPLAYMODE mode;
	if (FAILED(d3d->GetAdapterDisplayMode(adapter, &mode)))
		return;

	// the rate was picked for the game's own size, this one may not have it
	const UINT rate = params->FullScreen_RefreshRateInHz;
	if (rate && !HasDisplayMode(d3d, adapter, mode.Format, mode.Width, mode.Height, rate))
	{
		params->FullScreen_RefreshRateInHz = D3DPRESENT_RATE_DEFAULT;
		LogInfo("No %u Hz at %ux%u, using the default rate", rate, mode.Width, mode.Height);
	}

	if (params->BackBufferWidth == mode.Width && params->BackBufferHeight == mode.Height)
		return;
	params->BackBufferWidth = mode.Width;
	params->BackBufferHeight = mode.Height;
	LogInfo("Fullscreen backbuffer set to %ux%u", mode.Width, mode.Height);
}

void DX9Hook::OnBeforeReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters)
{
	IDirect3D9* d3d9 = nullptr;
	if (SUCCEEDED(pDevice->GetDirect3D(&d3d9)))
	{
		D3DDEVICE_CREATION_PARAMETERS creation = {};
		pDevice->GetCreationParameters(&creation);
		FitFullscreenBackBuffer(d3d9, creation.AdapterOrdinal, pPresentationParameters);
		d3d9->Release();
	}
	GUIImplementationDX9::OnBeforeReset(pDevice, pPresentationParameters);
}

void DX9Hook::OnAfterReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters)
{
	GUIImplementationDX9::OnAfterReset(pDevice, pPresentationParameters);
}

HRESULT __stdcall DX9Hook::EndScene(LPDIRECT3DDEVICE9 pDevice)
{
	uintptr_t addr = DX9Hook::Get()->GetEndSceneAddress();
	assert(addr != 0);

	DX9Hook::Get()->OnEndScene(pDevice);

	return ((HRESULT(WINAPI*)(PDIRECT3DDEVICE9))addr)(pDevice);
}

HRESULT __stdcall DX9Hook::Reset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters)
{
	uintptr_t addr = DX9Hook::Get()->GetResetAddress();
	assert(addr != 0);

	DX9Hook::Get()->OnBeforeReset(pDevice, pPresentationParameters);
	HRESULT hr = ((HRESULT(WINAPI*)(PDIRECT3DDEVICE9, D3DPRESENT_PARAMETERS*))addr)(pDevice, pPresentationParameters);
	// a lost device fails here until the game may reset it
	if (SUCCEEDED(hr))
		DX9Hook::Get()->OnAfterReset(pDevice, pPresentationParameters);
	else
		LogDebug("Reset failed: 0x%X", hr);
	return hr;
}

HRESULT __stdcall DX9Hook::Present(LPDIRECT3DDEVICE9 pDevice, const RECT* pSourceRect, const RECT* pDestRect, HWND hDestWindow, const RGNDATA* pDirtyRegion)
{
	uintptr_t addr = DX9Hook::Get()->GetPresentAddress();
	assert(addr != 0);

	GUIImplementationDX9::OnPresent(pDevice);

	return ((HRESULT(WINAPI*)(PDIRECT3DDEVICE9, const RECT*, const RECT*, HWND, const RGNDATA*))addr)(pDevice, pSourceRect, pDestRect, hDestWindow, pDirtyRegion);
}

DWORD __stdcall DX9Hook_Thread(LPVOID)
{
	if (!DX9Hook::Get()->Initialize())
	{
		LogError("Failed to initialize DX9Hook\n");
		return FALSE;
	}

	if (!DX9Hook::Get()->Enable())
	{
		LogError("Failed to enable DX9Hook\n");
		return FALSE;
	}

	LogInfo("DX9Hook initialized OK");

	if (SettingsMgr->bAbsoluteMouse)
		AbsoluteMouse::Install();

	return TRUE;
}
