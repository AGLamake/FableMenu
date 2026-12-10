#pragma once
#include <mutex>

// Pushed from the game thread, drawn from the D3D thread
class eNotificationManager {
	std::mutex m_mutex;
public:
	char szMessageBuffer[2048] = {};
	bool m_bIsNotificationActive;
	float m_fNotifAlpha;

	void Init();

	void Update();
	void UpdateAlpha();
	void Draw();
	void SetNotificationTime(int time);
	void PushNotification(const char* format, ...);
};

// created in InitializeASI
extern eNotificationManager* Notifications;