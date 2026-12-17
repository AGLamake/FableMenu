#include "gui_impl_dx9.h"

#include "log.h"
#include "imgui/imgui.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_dx9.h"

#include "../plugin/Menu.h"
#include "../plugin/Settings.h"
#include "../plugin/FreeCamera.h"
#include "../plugin/ItemIcons.h"
#include "../plugin/ui/Theme.h"
#include "../plugin/ui/Themes.h"
#include "../utils/MemoryMgr.h"
#include "../utils/ModPaths.h"
#include "notifications.h"

#include <atomic>

bool  GUIImplementationDX9::ms_bInit = false;
bool  GUIImplementationDX9::ms_bFailed = false;
bool  GUIImplementationDX9::ms_bShouldReloadFonts = false;
bool  GUIImplementationDX9::ms_bShouldReloadTheme = false;
HWND  GUIImplementationDX9::ms_hWindow = 0;
LPDIRECT3DDEVICE9 GUIImplementationDX9::ms_pDevice = nullptr;
WNDPROC GUIImplementationDX9::ms_pWndProc = 0;
bool  GUIImplementationDX9::ms_bWindowed = false;
bool  GUIImplementationDX9::ms_bCursorClipped = false;

// The game takes only the messages of its own window from the queue. Windows
// changes the keyboard layout through hidden windows of the same thread, and
// theirs were left there. Both PeekMessage calls of the loop are made to ask
// for all of them.
static void TakeAllMessages()
{
	static const uintptr_t calls[] = {0x9A4F32, 0x9A4F86};
	// mov eax, [esi+94h], the window of the game
	for (const uintptr_t address : calls)
		if (!Memory::MemEquals(address, {0x8B, 0x86, 0x94, 0x00, 0x00, 0x00}))
		{
			LogWarning("Message loop does not match this Fable.exe, the keyboard layout may not switch");
			return;
		}
	for (const uintptr_t address : calls)
	{
		// xor eax, eax
		Memory::VP::Patch(address, {0x33, 0xC0});
		Memory::VP::Nop(address + 2, 4);
	}
}

// The menu is drawn in the first scene of a frame that goes to the screen.
static bool s_drawn = false;
static bool s_presentSeen = false;
static int  s_scenes = 0;

// Frames in a row with no such scene, after too many any scene will do.
static int  s_missedFrames = 0;
static const int MAX_MISSED_FRAMES = 120;

// ImGui belongs to the thread that draws.
static DWORD s_drawThread = 0;

// Set when Windows may have dropped the cursor clip or it no longer fits.
static std::atomic<bool> s_refreshClip{true};


static void DestroyImGui()
{
	if (!ImGui::GetCurrentContext())
		return;
	if (ImGui::GetIO().BackendRendererUserData)
		ImGui_ImplDX9_Shutdown();
	if (ImGui::GetIO().BackendPlatformUserData)
		ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
}

void GUIImplementationDX9::Shutdown()
{
	if (!ms_bInit)
		return;

	ms_bInit = false;
	ms_bFailed = true;
	GetMenu().m_bIsActive = false;
	UpdateCursorClip(false);

	// someone else may have put their procedure over ours, it still calls us then
	if ((WNDPROC)GetWindowLongPtr(ms_hWindow, GWLP_WNDPROC) == WndProc)
		SetWindowLongPtr(ms_hWindow, GWLP_WNDPROC, (LONG_PTR)ms_pWndProc);
	ms_hWindow = 0;

	if (GetCurrentThreadId() == s_drawThread)
		DestroyImGui();
	LogInfo("Menu closed");
}

bool GUIImplementationDX9::ImGui_Init(LPDIRECT3DDEVICE9 pDevice)
{
	if (!ImGui::CreateContext())
	{
		LogError("Failed to create ImGui context!");
		return false;
	}

	// by default it would be imgui.ini in the game folder
	static const std::string iniPath = GetModDirUTF8() + "imgui.ini";
	ImGui::GetIO().IniFilename = iniPath.c_str();
	s_drawThread = GetCurrentThreadId();

	ImGui::GetIO().ConfigFlags = ImGuiConfigFlags_NoMouseCursorChange;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

	if (!ImGui_ImplWin32_Init(ms_hWindow))
	{
		LogError("Failed to init Win32 Backend!");
		return false;
	}
	
	if (!ImGui_ImplDX9_Init(pDevice))
	{
		LogError("Failed to init DX9 Backend!");
		return false;
	}
	
	// the windowed patch is applied once at startup, so read the setting only here
	ms_bWindowed = SettingsMgr->bUseBuiltInWindowedMode;

	ms_pWndProc = (WNDPROC)SetWindowLongPtr(ms_hWindow, GWLP_WNDPROC, (LONG_PTR)WndProc);
	
	if (!ms_pWndProc)
	{
		LogError("Failed to set Window Procedure! Error code: %d", GetLastError());
		return false;
	}
	
	TakeAllMessages();

	// the pictures of a theme are made on it
	ms_pDevice = pDevice;
	ImGui_SetStyle();
	LogInfo("Init OK");
	return true;
}

void GUIImplementationDX9::ImGui_SetStyle()
{
	Themes::Load(ms_pDevice);
	ApplyMenuColor();
	ImGui_ReloadFont();
}

void GUIImplementationDX9::ApplyMenuColor()
{
	ApplyTheme(AccentColor(), SettingsMgr->fMenuOpacity);
}

void GUIImplementationDX9::ImGui_ReloadFont()
{
	float fMenuScale = min(SettingsMgr->fMenuScale, SettingsMgr->MAX_MENU_SCALE);
	ImGuiIO& io = ImGui::GetIO();
	io.Fonts->Clear();
	LoadFonts(fMenuScale);
	if (!io.Fonts->Build())
	{
		LogWarning("The fonts of the theme can't be built, the standard ones are used");
		Themes::DropFonts();
		io.Fonts->Clear();
		LoadFonts(fMenuScale);
		io.Fonts->Build();
	}

	ImGui_ImplDX9_InvalidateDeviceObjects();

	if (ms_bShouldReloadFonts)
		ms_bShouldReloadFonts = false;
}

static bool DrawsToBackBuffer(LPDIRECT3DDEVICE9 pDevice)
{
	IDirect3DSurface9* target = nullptr;
	IDirect3DSurface9* backBuffer = nullptr;
	pDevice->GetRenderTarget(0, &target);
	pDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
	const bool same = target == backBuffer;
	if (target)
		target->Release();
	if (backBuffer)
		backBuffer->Release();
	return same;
}

static HWND FindDeviceWindow(LPDIRECT3DDEVICE9 pDevice)
{
	D3DDEVICE_CREATION_PARAMETERS params = {};
	pDevice->GetCreationParameters(&params);
	if (params.hFocusWindow)
		return params.hFocusWindow;

	HWND window = nullptr;
	IDirect3DSwapChain9* chain = nullptr;
	if (SUCCEEDED(pDevice->GetSwapChain(0, &chain)))
	{
		D3DPRESENT_PARAMETERS present = {};
		if (SUCCEEDED(chain->GetPresentParameters(&present)))
			window = present.hDeviceWindow;
		chain->Release();
	}
	return window;
}

void GUIImplementationDX9::OnEndScene(LPDIRECT3DDEVICE9 pDevice)
{
	if (ms_bFailed)
		return;

	if (!ms_bInit)
		OnEndScene_GUIStart(pDevice);

	if (!ms_bInit || pDevice != ms_pDevice)
		return;

	s_scenes++;
	if (s_drawn && s_presentSeen)
		return;
	if (s_missedFrames < MAX_MISSED_FRAMES && !DrawsToBackBuffer(pDevice))
		return;

	s_drawn = true;
	ImGui_Process(pDevice);
}

void GUIImplementationDX9::OnPresent(LPDIRECT3DDEVICE9 pDevice)
{
	if (!ms_bInit || pDevice != ms_pDevice)
		return;

	static int lastScenes = -1;
	static int logged = 0;
	if (s_scenes != lastScenes && logged < 20)
	{
		LogDebug("Scenes per frame: %d, menu drawn: %d", s_scenes, s_drawn);
		lastScenes = s_scenes;
		logged++;
	}

	if (s_missedFrames < MAX_MISSED_FRAMES)
	{
		if (s_drawn)
			s_missedFrames = 0;
		else if (s_scenes && ++s_missedFrames == MAX_MISSED_FRAMES)
			LogWarning("No scene goes to the back buffer, drawing the menu in any");
	}

	s_presentSeen = true;
	s_drawn = false;
	s_scenes = 0;
}

void GUIImplementationDX9::RequestFontReload()
{
	ms_bShouldReloadFonts = true;
}

LRESULT WINAPI GUIImplementationDX9::WndProc(const HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// after Shutdown only passes messages on
	if (!ms_bInit)
		return CallWindowProc(ms_pWndProc, hWnd, uMsg, wParam, lParam);

	switch (uMsg)
	{
	case WM_DESTROY:
	{
		const LRESULT result = CallWindowProc(ms_pWndProc, hWnd, uMsg, wParam, lParam);
		Shutdown();
		return result;
	}
	case WM_KILLFOCUS:
		GetMenu().m_bIsFocused = false;
		UpdateCursorClip(false);
		break;
	case WM_SETFOCUS:
		GetMenu().m_bIsFocused = true;
		s_refreshClip = true;
		break;
	case WM_SIZE:
	case WM_MOVE:
	case WM_EXITSIZEMOVE:
	case WM_DISPLAYCHANGE:
		s_refreshClip = true;
		break;
	case WM_KEYDOWN:
	// Alt and F10 come as system keys
	case WM_SYSKEYDOWN:
		// bit 30 is set on auto-repeat while the key is held
		if (lParam & (1 << 30))
			break;
		// bound keys first, the menu keeps its own unmodified ones
		if (GetMenu().OnBindKey((int)wParam))
			break;
		if (wParam == SettingsMgr->iMenuOpenKey)
		{
			// the key may be typed into a text field or be the one to bind
			if (!GetMenu().WaitingForKey() && !(GetMenu().m_bIsActive && ImGui::GetIO().WantTextInput))
				GetMenu().OnActivate();
		}
		else
			GetMenu().OnHotkey((int)wParam);
		break;
	case WM_INPUTLANGCHANGEREQUEST:
		// Alt+Shift, the game's window procedure drops it and the layout stays
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
	case WM_INPUTLANGCHANGE:
		LogDebug("Keyboard layout %08X", static_cast<unsigned>(lParam));
		break;
	case WM_MOUSEWHEEL:
		if (FreeCamera::EditorMode())
			FreeCamera::ms_nWheel += GET_WHEEL_DELTA_WPARAM(wParam);
		break;
	case WM_SETCURSOR:
		// the game and the menu both draw their own cursor
		if (ms_bWindowed && LOWORD(lParam) == HTCLIENT)
		{
			SetCursor(nullptr);
			return TRUE;
		}
		break;
	default:
		break;
	}
	if (GetMenu().m_bIsActive)
	{
		ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);
		// keep input away from the game, window messages (close, focus, size)
		// still go through. So do system keys, Alt+F4 and Alt+Tab come from them,
		// and WM_INPUT: the game doesn't read it and Windows has to free its data
		const bool input = (uMsg >= WM_KEYFIRST && uMsg <= WM_KEYLAST && uMsg != WM_SYSKEYDOWN && uMsg != WM_SYSKEYUP) ||
		                   (uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST);
		if (input)
			return true;
	}


	return CallWindowProc(ms_pWndProc, hWnd, uMsg, wParam, lParam);
}

void GUIImplementationDX9::UpdateCursorClip(bool clip)
{
	if (clip)
	{
		RECT rect;
		if (!GetClientRect(ms_hWindow, &rect))
			return;
		MapWindowPoints(ms_hWindow, nullptr, (LPPOINT)&rect, 2);

		ms_bCursorClipped = ClipCursor(&rect) != FALSE;
	}
	else if (ms_bCursorClipped)
	{
		ClipCursor(nullptr);
		ms_bCursorClipped = false;
	}
}

void GUIImplementationDX9::OnEndScene_GUIStart(LPDIRECT3DDEVICE9 pDevice)
{
	if (ms_bInit)
		return;

	// no window yet, try again in the next scene
	ms_hWindow = FindDeviceWindow(pDevice);
	if (!ms_hWindow)
		return;

	if (!ImGui_Init(pDevice))
	{
		LogError("Menu is disabled");
		DestroyImGui();
		ms_bFailed = true;
		return;
	}
	ms_pDevice = pDevice;
	ms_bInit = true;
}

void GUIImplementationDX9::ImGui_Process(LPDIRECT3DDEVICE9 pDevice)
{
	if (!ms_bInit)
		return;

	if (ms_bShouldReloadTheme)
	{
		ms_bShouldReloadTheme = false;
		ImGui_SetStyle();
	}
	else if (ms_bShouldReloadFonts)
		ImGui_ReloadFont();

	ImGui_ImplDX9_NewFrame();
	ImGui_ImplWin32_NewFrame();

	ImGui::NewFrame();

	GUI_Process();


	ImGui::EndFrame();
	ImGui::Render();

	// saving the device state and filling the buffers costs time even with nothing to draw
	ImDrawData* drawData = ImGui::GetDrawData();
	if (drawData->TotalVtxCount)
		ImGui_ImplDX9_RenderDrawData(drawData);
	// icon textures were held for this draw only
	ItemIcons::EndFrame();
}

void GUIImplementationDX9::GUI_Process()
{
	ImGui::GetIO().MouseDrawCursor = false;

	// keep the cursor inside the window while playing, so a click can't land on the desktop
	if (ms_bWindowed)
	{
		static bool menuWasActive = false;
		const bool menuActive = GetMenu().m_bIsActive;
		if (s_refreshClip.exchange(false) || menuActive != menuWasActive)
			UpdateCursorClip(!menuActive && GetForegroundWindow() == ms_hWindow && !IsIconic(ms_hWindow));
		menuWasActive = menuActive;
	}

	static bool ms_bFirstDraw = true;

	if (ms_bFirstDraw)
	{
		GetMenu().ShowStartupHint();
		ms_bFirstDraw = false;
	}

	Notifications->Update();
	Notifications->Draw();
	GetMenu().Draw();
}

void GUIImplementationDX9::OnBeforeReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters)
{
	if (!ms_bInit || pDevice != ms_pDevice)
		return;

	ImGui_ImplDX9_InvalidateDeviceObjects();
}

void GUIImplementationDX9::OnAfterReset(LPDIRECT3DDEVICE9 pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters)
{
	if (!ms_bInit || pDevice != ms_pDevice)
		return;

	ImGui_ImplDX9_CreateDeviceObjects();
}
