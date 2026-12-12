#include "notifications.h"
#include "../plugin/ui/Theme.h"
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
		// a note at the bottom middle of the screen, framed with the menu colour
		const ImVec2 screen = ImGui::GetIO().DisplaySize;
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 10.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
		ImGui::PushStyleColor(ImGuiCol_Border, AccentColor());
		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.051f, 0.071f, 0.067f, 0.97f));
		ImGui::SetNextWindowPos(ImVec2(screen.x / 2, screen.y - 26.0f), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
		ImGui::Begin("notif", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs
			| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize);
		// long ones wrap, the window is only as wide as the text
		ImGui::PushTextWrapPos(screen.x * 0.9f);
		ImGui::TextUnformatted(message);
		ImGui::PopTextWrapPos();
		ImGui::End();
		ImGui::PopStyleColor(2);
		ImGui::PopStyleVar(3);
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
