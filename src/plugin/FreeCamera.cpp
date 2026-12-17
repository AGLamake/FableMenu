#include "FreeCamera.h"
#include "../helper/StepTimer.h"
#include "..\Fable.h"
#include "..\helper\eMouse.h"
#include "..\gui\gui_impl_dx9.h"
#include <math.h>
#include <Windows.h>
#include "Settings.h"
#include "Menu.h"
#include "EditorCamera.h"
#include "menu/MenuCommon.h"

std::atomic<int> FreeCamera::ms_nWheel{0};

static float round_angle(float angle)
{
	if (angle < 0.0f || angle >= 1.0f)
	{
		angle = fmodf(angle, 1.0f);
		if (angle < 0.0f)
			angle = angle + 1.0f;
	}
	return angle;
}

bool FreeCamera::EditorMode()
{
	return GetMenu().ms_bFreeCam &&
		GetMenu().m_nFreeCameraMode == FREE_CAMERA_EDITOR;
}

void FreeCamera::Update()
{
	UpdateMovement();
	UpdateRotation();
	TheCamera->pos = GetMenu().camPos;
}

void FreeCamera::UpdateRotation()
{
	float xy = TheCamera->GetXY();
	float yz = TheCamera->GetYZ();

	CVector pos = TheCamera->pos;

	float x_rot = eMouse::GetDeltaX() / 360.0f / 2.0f + xy;

	float y_rot = yz - (eMouse::GetDeltaY() / 360.0f / 2.0f);

	x_rot = round_angle(x_rot);
	y_rot = round_angle(y_rot);

	x_rot *= M_PI * 2.0f;
	y_rot *= M_PI * 2.0f;

	CVector newRot;
	float magnitude = 40.0f;

	float cos_yz = cos(y_rot);
	newRot.X = sin(x_rot) * (magnitude * cos_yz);
	newRot.Y = cos(x_rot) * (magnitude * cos_yz);
	newRot.Z = sin(y_rot) * magnitude;

	CVector result = pos + newRot;

	TheCamera->PointAt(&result);
}

static bool KeyDown(int key)
{
	return key > 0 && (GetAsyncKeyState(key) & 0x8000) != 0;
}

void FreeCamera::UpdateMovement()
{
	static StepTimer timer;
	const float delta = timer.Step();

	// keys pressed in another window, or typed into a text field, are not for the camera
	if (!IsWindowFocused() || (GetMenu().m_bIsActive && ImGui::GetIO().WantTextInput))
		return;

	CVector fwd = TheCamera->forward;
	float right[3];
	EditorCamera::Right(fwd.X, fwd.Y, right);
	CVector strafe(right[0], right[1], right[2]);
	// straight up and down, the camera's own up leans forward when it looks down
	CVector up(0.0f, 0.0f, 1.0f);

	float speed = GetMenu().m_fFreeCamSpeed;

	if (EditorMode())
	{
		const bool menuOpen = GetMenu().m_bIsActive;
		const int wheel = ms_nWheel.exchange(0);
		// the wheel scrolls the menu when the cursor is over it
		if (wheel && !(menuOpen && ImGui::GetIO().WantCaptureMouse))
			GetMenu().m_fFreeCamSpeed = speed = EditorCamera::WheelSpeed(speed, wheel);
		speed = EditorCamera::MoveSpeed(speed, KeyDown(VK_SHIFT));
	}

	if (KeyDown(SettingsMgr->iFreeCameraKeyForward))
		GetMenu().camPos += fwd * speed * delta * 1;
	if (KeyDown(SettingsMgr->iFreeCameraKeyBack))
		GetMenu().camPos += fwd * speed * delta * -1;

	if (KeyDown(SettingsMgr->iFreeCameraKeyLeft))
		GetMenu().camPos += strafe * speed * delta * -1;
	if (KeyDown(SettingsMgr->iFreeCameraKeyRight))
		GetMenu().camPos += strafe * speed * delta * 1;

	if (KeyDown(SettingsMgr->iFreeCameraKeyUp))
		GetMenu().camPos += up * speed * delta * 1;
	if (KeyDown(SettingsMgr->iFreeCameraKeyDown))
		GetMenu().camPos += up * speed * delta * -1;
}
