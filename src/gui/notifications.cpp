#include "notifications.h"
#include <Windows.h>
#include "imgui\imgui.h"
#include "gui_impl_dx9.h"
#include "dx9hook.h"
#include "..\plugin\Settings.h"

eNotificationManager* Notifications = nullptr;

// fades out at the end, in seconds
static const float fadeTime = 0.5f;

void eNotificationManager::Init()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_bIsNotificationActive = false;
	m_fTimeLeft = 0.0f;
}

void eNotificationManager::Update()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_fTimeLeft -= m_timer.Step();
	if (m_fTimeLeft <= 0.0f)
		m_bIsNotificationActive = false;
}

void eNotificationManager::Draw()
{
	char message[sizeof(szMessageBuffer)];
	float alpha;
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (!m_bIsNotificationActive)
			return;
		memcpy(message, szMessageBuffer, sizeof(message));
		alpha = min(m_fTimeLeft / fadeTime, 1.0f);
	}
	{
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
		ImGui::SetNextWindowPos(ImVec2(5, 10));
		ImGui::SetNextWindowSize(ImVec2(ImGui::GetIO().DisplaySize.x - 15.0f, 0.0f));
		ImGui::Begin("notif", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs
			| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
		ImGui::TextUnformatted(message);
		ImGui::End();
		ImGui::PopStyleVar(1);
	}
}

void eNotificationManager::SetNotificationTime(int time)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_fTimeLeft = time / 1000.0f;
}

void eNotificationManager::PushNotification(const char* format, ...)
{
	char message[sizeof(szMessageBuffer)];
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);

	std::lock_guard<std::mutex> lock(m_mutex);
	memcpy(szMessageBuffer, message, sizeof(message));
	m_bIsNotificationActive = true;
	//if (SettingsMgr->bEnableConsoleWindow)
	//{
	//	printf("Notification | %s\n", szMessageBuffer);
	//}
}
