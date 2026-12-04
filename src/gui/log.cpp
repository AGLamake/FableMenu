#include "log.h"
#include <iostream>
#include <Windows.h>
#include <time.h>
#include <string>
#include <utility>
#include <vector>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

wchar_t eLog::path[MAX_PATH];

static bool s_open = false;
static eLogLevel s_maxLevel = LOG_INFO;

// Settings are read by a static constructor before the log is opened, so these
// are created on first use rather than in static initialization order.
static std::vector<std::pair<eLogLevel, std::string>>& Pending()
{
	static std::vector<std::pair<eLogLevel, std::string>> pending;
	return pending;
}

static CRITICAL_SECTION& Lock()
{
	struct Section {
		CRITICAL_SECTION cs;
		Section() { InitializeCriticalSection(&cs); }
	};
	static Section section;
	return section.cs;
}

static const char* LevelName(eLogLevel level)
{
	switch (level)
	{
	case LOG_ERROR: return "ERROR";
	case LOG_WARNING: return "WARN ";
	case LOG_INFO: return "INFO ";
	default: return "DEBUG";
	}
}

static void Append(const std::string& line)
{
	FILE* log = _wfopen(eLog::path, L"a+");
	if (log)
	{
		fprintf(log, "%s\n", line.c_str());
		fclose(log);
	}
	printf("%s\n", line.c_str());
}

void eLog::Initialize(bool detailed)
{
	EnterCriticalSection(&Lock());

	// next to the other mod files, not in the game folder
	GetModuleFileNameW((HMODULE)&__ImageBase, path, MAX_PATH);

	wchar_t* end = wcsrchr(path, L'\\');
	if (end)
		end[1] = 0x00;
	wcscat_s(path, LOGNAME);

	s_maxLevel = detailed ? LOG_DEBUG : LOG_INFO;
	FILE* log = _wfopen(path, L"w");
	if (log)
	{
		time_t ttime = time(0);
		fprintf(log, "Logging Started - %s", ctime(&ttime));
		fprintf(log, "Detailed log: %s\n", detailed ? "on" : "off");
		fclose(log);
	}
	s_open = true;

	for (const auto& message : Pending())
	{
		if (message.first <= s_maxLevel)
			Append(message.second);
	}
	Pending().clear();

	LeaveCriticalSection(&Lock());
}

void eLog::SetDetailed(bool detailed)
{
    EnterCriticalSection(&Lock());
    s_maxLevel = detailed ? LOG_DEBUG : LOG_INFO;
    LeaveCriticalSection(&Lock());
}

void eLog::Write(eLogLevel level, const char* function, const char* format, ...)
{
	char msg[2048];
	va_list args;
	va_start(args, format);
	vsnprintf(msg, sizeof(msg), format, args);
	va_end(args);

	SYSTEMTIME now;
	GetLocalTime(&now);
	char line[2300];
	snprintf(line, sizeof(line), "%02d:%02d:%02d.%03d %s %s | %s", now.wHour, now.wMinute, now.wSecond,
		now.wMilliseconds, LevelName(level), function, msg);

	EnterCriticalSection(&Lock());
	if (s_open)
	{
		if (level <= s_maxLevel)
			Append(line);
	}
	else
		Pending().emplace_back(level, line);
	LeaveCriticalSection(&Lock());
}
