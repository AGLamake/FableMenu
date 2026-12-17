#include "GameCamera.h"
#include "..\plugin\Menu.h"
#include "..\plugin\CameraFovRule.h"
#include "..\plugin\FirstPerson.h"
#include "..\plugin\Possession.h"
#include "..\core.h"

CCamera* TheCamera = nullptr;

static void ApplyFov(CCamera* cam)
{
	static CameraFovRule::Override fov;
	if (FableMenu::m_bCustomCameraFOV && FableMenu::m_fCameraFov <= 0.0f)
		FableMenu::m_fCameraFov = CameraFovRule::Start(cam->FOV);
	cam->FOV = fov.Frame(cam->FOV, FableMenu::m_bCustomCameraFOV,
	                     CameraFovRule::Turns(FableMenu::m_fCameraFov));
}

void CGameCameraManager::Update()
{
	// without the camera object the pointer is only the offset
	const int camera = *(int*)(this + 64);
	if (!camera)
	{
		TheCamera = nullptr;
		CallMethod<0x84DC10, CGameCameraManager*>(this);
		return;
	}
	CCamera* cam = (CCamera*)(camera + 4);
	TheCamera = cam;

	if (FableMenu::m_bCustomCameraPos && !FableMenu::ms_bFreeCam)
		cam->pos = GetMenu().camPos;
	else
		GetMenu().camPos = cam->pos;

	if (FableMenu::m_bCustomCameraPos || FableMenu::ms_bFreeCam)
	{
		ApplyFov(cam);
		return;
	}

	Possession::Restore(cam);
	FirstPerson::Restore(cam);
	CallMethod<0x84DC10, CGameCameraManager*>(this);
	FirstPerson::Place(cam);
	Possession::Place(cam);
	ApplyFov(cam);
}

Matrix CCamera::GetMatrix()
{
	return Matrix(up, forward);
}

float CCamera::GetXY()
{
	float v1, v3, result;

	v1 = atan2f(this->forward.X, this->forward.Y) * 0.15915494f;
	v3 = v1;
	if (v1 >= 0.0f && v3 < 1.0f)
		return v3;
	result = fmodf(v3, 1.0f);
	if (result < 0.0f)
		result = result + 1.0f;
	return result;
}

float CCamera::GetYZ()
{
	float v1, v3, result;

	v1 = atan2f(this->forward.Z, sqrtf(this->forward.X * this->forward.X + this->forward.Y * this->forward.Y)) * 0.15915494f;
	v3 = v1;
	if (v1 >= 0.0f && v3 < 1.0f)
		return v3;
	result = fmodf(v3, 1.0f);
	if (result < 0.0f)
		result = result + 1.0f;
	return result;
}

void CCamera::PointAt(CVector* pos)
{
	CallMethod<0xA0C2B0, CCamera*, CVector*>(this, pos);
}