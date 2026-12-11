#pragma once
#include <mutex>
#include "../helper/StepTimer.h"

// Pushed from the game thread, drawn from the D3D thread
class eNotificationManager {
	std::mutex m_mutex;
	StepTimer m_timer;
public:
	char szMessageBuffer[2048] = {};
	bool m_bIsNotificationActive;
	// seconds left on screen
	float m_fTimeLeft;

	void Init();

	void Update();
	void Draw();
	// in milliseconds
	void SetNotificationTime(int time);
	void PushNotification(const char* format, ...);
};

// created in InitializeASI
extern eNotificationManager* Notifications;