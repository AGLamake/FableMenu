#include "eMouse.h"
#include "RemoteMouse.h"
#include <Windows.h>
#include <iostream>
#include "../gui/gui_impl_dx9.h"
#include "../plugin/Menu.h"
#include "../plugin/Settings.h"
#include "../plugin/FreeCamera.h"
#include "../plugin/EditorCamera.h"
#include "../gui/imgui/imgui.h"


eMouse eMouse::mouse;

eMouse::eMouse()
{
	Clear();
}

void eMouse::Clear()
{
	x = 0;
	y = 0;
	deltaX = 0;
	deltaY = 0;
	gotDelta = false;
}

// Middle of the game window in screen coordinates
static bool WindowCenter(POINT &center)
{
	RECT rect;
	if (!GUIImplementationDX9::ms_hWindow || !GetClientRect(GUIImplementationDX9::ms_hWindow, &rect))
		return false;
	center = {rect.right / 2, rect.bottom / 2};
	return ClientToScreen(GUIImplementationDX9::ms_hWindow, &center) != FALSE;
}

// The cursor is put back in the middle every frame and the move is taken from
// that known point. Reading the position right after SetCursorPos gives stale
// values in a remote session, and the camera jumps. A single frame's move is
// capped, so a jump from the remote input can't spin the camera.
static float TurnDelta(long pixels)
{
	constexpr long limit = 150;
	if (pixels > limit)
		pixels = limit;
	else if (pixels < -limit)
		pixels = -limit;
	return static_cast<float>(pixels) * SettingsMgr->mouse.sens;
}

// The editor camera turns only while the right button is held and gives the
// cursor back where it was when the button is released.
static void UpdateEditorMouse()
{
	static EditorCamera::TurnGate gate;
	static POINT before;
	static RemoteMouse::Tracker remote;
	const bool wasTurning = gate.Turning();
	const bool held = IsWindowFocused() && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
	const bool overMenu = GetMenu().m_bIsActive && ImGui::GetIO().WantCaptureMouse;
	eMouse::mouse.Clear();
	if (!gate.Update(held, overMenu))
	{
		remote.valid = false;
		if (wasTurning && !SettingsMgr->bRemoteMouse)
			SetCursorPos(before.x, before.y);
		return;
	}
	if (SettingsMgr->bRemoteMouse)
	{
		long x, y;
		remote.Take(x, y);
		eMouse::mouse.deltaX = TurnDelta(x);
		eMouse::mouse.deltaY = TurnDelta(y);
		return;
	}
	POINT point;
	GetCursorPos(&point);
	if (!wasTurning)
	{
		before = point;
		eMouse::LockMouse();
		return;
	}
	POINT center;
	if (!WindowCenter(center))
		return;
	eMouse::LockMouse();
	eMouse::mouse.deltaX = TurnDelta(point.x - center.x);
	eMouse::mouse.deltaY = TurnDelta(point.y - center.y);
}

void eMouse::UpdateMouse()
{
	if (FreeCamera::EditorMode())
	{
		UpdateEditorMouse();
		return;
	}
	static RemoteMouse::Tracker remote;
	if (!GetMenu().m_bIsActive && GetMenu().ms_bFreeCam && GetMenu().m_nFreeCameraMode == FREE_CAMERA_CUSTOM && IsWindowFocused())
	{
		mouse.Clear();
		if (SettingsMgr->bRemoteMouse)
		{
			long x, y;
			remote.Take(x, y);
			mouse.deltaX = TurnDelta(x);
			mouse.deltaY = TurnDelta(y);
			return;
		}
		POINT point;
		POINT center;
		if (!GetCursorPos(&point) || !WindowCenter(center))
			return;
		eMouse::LockMouse();
		mouse.deltaX = TurnDelta(point.x - center.x);
		mouse.deltaY = TurnDelta(point.y - center.y);
	}
	else
		remote.valid = false;
}


int eMouse::GetDeltaX()
{
	return SettingsMgr->mouse.invert_x ? -mouse.deltaX : mouse.deltaX;
}

int eMouse::GetDeltaY()
{
	return SettingsMgr->mouse.invert_y ? mouse.deltaY : -mouse.deltaY;
}

void eMouse::LockMouse()
{
	POINT center;
	if (WindowCenter(center))
		SetCursorPos(center.x, center.y);
}
