#pragma once
#include "../minhook/include/MinHook.h"
#include <d3d9.h>
#include "gui_impl_dx9.h"
#include "log.h"
#include <assert.h>

class DX9Hook {
private:
	DX9Hook();
	~DX9Hook();

	uintptr_t endScenePtr;
	uintptr_t resetPtr;
	uintptr_t presentPtr;

	uintptr_t endSceneOriginalPtr;
	uintptr_t resetOriginalPtr;
	uintptr_t presentOriginalPtr;

public:
	bool Initialize();
	bool Enable();

	static DX9Hook* Get();

	uintptr_t GetEndSceneAddress();
	uintptr_t GetResetAddress();
	uintptr_t GetPresentAddress();

	void OnEndScene(LPDIRECT3DDEVICE9 pDevice);
	void OnBeforeReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters);
	void OnAfterReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters);

	static HRESULT WINAPI EndScene(LPDIRECT3DDEVICE9 pDevice);
	static HRESULT WINAPI Reset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters);
	static HRESULT WINAPI Present(LPDIRECT3DDEVICE9 pDevice, const RECT* pSourceRect, const RECT* pDestRect, HWND hDestWindow, const RGNDATA* pDirtyRegion);
};

DWORD WINAPI DX9Hook_Thread(LPVOID param);

// The real Direct3DCreate9 when dllmain has hooked it, null otherwise.
extern decltype(&Direct3DCreate9) originalDirect3DCreate9;

// Fullscreen only: the game asks for its own 4:3 backbuffer on creating the
// device and on every reset, the picture is then stretched onto the monitor.
void FitFullscreenBackBuffer(IDirect3D9* d3d, UINT adapter, D3DPRESENT_PARAMETERS* params);
