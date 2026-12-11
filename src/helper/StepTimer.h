#pragma once
#include <Windows.h>

// Real time between two calls
class StepTimer {
	LONGLONG m_last = 0;

public:
	// In seconds. Nothing on the first call, and a long pause (loading, the
	// camera was off) counts as a short one.
	float Step()
	{
		LARGE_INTEGER now, frequency;
		QueryPerformanceCounter(&now);
		QueryPerformanceFrequency(&frequency);
		const double step = m_last ? double(now.QuadPart - m_last) / frequency.QuadPart : 0.0;
		m_last = now.QuadPart;
		return step < 0.25 ? (float)step : 0.25f;
	}
};
