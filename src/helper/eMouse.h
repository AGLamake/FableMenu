#pragma once

class eMouse {
public:
	float deltaX;
	float deltaY;

	eMouse();

	void Clear();

	static void UpdateMouse();

	static eMouse mouse;


	static float GetDeltaX();
	static float GetDeltaY();

	static void LockMouse();
};

