#pragma once
#include <d3d9.h>
#include <assert.h>

class GUIImplementationDX9 {
public:
	static bool							ms_bInit;
	static bool							ms_bFailed;
	static bool							ms_bShouldReloadFonts;
	static bool							ms_bShouldReloadTheme;
	static HWND							ms_hWindow;
	static LPDIRECT3DDEVICE9			ms_pDevice;
	static WNDPROC						ms_pWndProc;
	static bool							ms_bWindowed;
	static bool							ms_bCursorClipped;

	// the game window is going away, the menu stays off after this
	static void Shutdown();
	static bool ImGui_Init(LPDIRECT3DDEVICE9 pDevice);

	static void ImGui_SetStyle();
	static void ApplyMenuColor();
	static void	ImGui_ReloadFont();

	static void OnEndScene(LPDIRECT3DDEVICE9 pDevice);
	static void OnEndScene_GUIStart(LPDIRECT3DDEVICE9 pDevice);
	static void OnPresent(LPDIRECT3DDEVICE9 pDevice);

	static void ImGui_Process(LPDIRECT3DDEVICE9 pDevice);
	static void GUI_Process();

	static void OnBeforeReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters);
	static void OnAfterReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters);


	static void UpdateCursorClip(bool clip);

	static void  RequestFontReload();
	// the theme of the settings is read before the next frame
	static void  RequestThemeReload() { ms_bShouldReloadTheme = true; }

	static LRESULT WINAPI WndProc(const HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
};

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);