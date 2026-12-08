#pragma once
#define M_PI           3.14159265358979323846f
#include <atomic>

class FreeCamera {
public:
	// wheel turned while the editor camera is on, in WHEEL_DELTA units
	static std::atomic<int> ms_nWheel;

	static bool EditorMode();
	static void Update();
	static void UpdateRotation();
	static void UpdateMovement();
};