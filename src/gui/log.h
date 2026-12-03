#pragma once
#include <Windows.h>
#define LOGNAME L"FableMenu\\FableMenu.log"

enum eLogLevel {
	LOG_ERROR,
	LOG_WARNING,
	LOG_INFO,
	// only written when bDetailedLog is on in FableMenu.ini
	LOG_DEBUG
};

class eLog {
public:
	static wchar_t path[MAX_PATH];

	// opens the log and writes what was logged before it was open
	static void Initialize(bool detailed);
	static void SetDetailed(bool detailed);
	static void Write(eLogLevel level, const char* function, const char* format, ...);
};

#define LogError(...) eLog::Write(LOG_ERROR, __FUNCTION__, __VA_ARGS__)
#define LogWarning(...) eLog::Write(LOG_WARNING, __FUNCTION__, __VA_ARGS__)
#define LogInfo(...) eLog::Write(LOG_INFO, __FUNCTION__, __VA_ARGS__)
#define LogDebug(...) eLog::Write(LOG_DEBUG, __FUNCTION__, __VA_ARGS__)
