#include "eMouse.h"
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

// The editor camera turns only while the right button is held and gives the
// cursor back where it was when the button is released.
static void UpdateEditorMouse()
{
	static EditorCamera::TurnGate gate;
	static POINT before;
	const bool wasTurning = gate.Turning();
	const bool held = IsWindowFocused() && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
	const bool overMenu = GetMenu().m_bIsActive && ImGui::GetIO().WantCaptureMouse;
	eMouse::mouse.Clear();
	if (!gate.Update(held, overMenu))
	{
		if (wasTurning)
			SetCursorPos(before.x, before.y);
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
	eMouse::LockMouse();
	POINT center;
	GetCursorPos(&center);
	eMouse::mouse.deltaX = (point.x - center.x) * SettingsMgr->mouse.sens;
	eMouse::mouse.deltaY = (point.y - center.y) * SettingsMgr->mouse.sens;
}

void eMouse::UpdateMouse()
{
	if (FreeCamera::EditorMode())
	{
		UpdateEditorMouse();
		return;
	}
	if (!GetMenu().m_bIsActive && GetMenu().ms_bFreeCam && GetMenu().m_nFreeCameraMode == FREE_CAMERA_CUSTOM && IsWindowFocused())
	{
		mouse.Clear();
		POINT point;
		GetCursorPos(&point);

		if (!mouse.gotDelta)
		{
			eMouse::LockMouse();
			mouse.gotDelta = true;
		}

		POINT center;
		GetCursorPos(&center);

		mouse.deltaX = point.x - center.x;
		mouse.deltaY = point.y - center.y;
		mouse.deltaX *= SettingsMgr->mouse.sens;
		mouse.deltaY *= SettingsMgr->mouse.sens;
		mouse.gotDelta = false;
	}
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
	if (GUIImplementationDX9::ms_hWindow)
	{
		RECT rect;
		if (!GetClientRect(GUIImplementationDX9::ms_hWindow, &rect))
			return;

		POINT center = {rect.right / 2, rect.bottom / 2};
		ClientToScreen(GUIImplementationDX9::ms_hWindow, &center);
		SetCursorPos(center.x, center.y);
	}
}
