#include "log.h"
#include <Windows.h>
#include <time.h>
#include <string>
#include <utility>
#include <vector>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

static bool s_open = false;
static FILE* s_file = nullptr;
static eLogLevel s_maxLevel = LOG_INFO;

// Settings are read before the log is opened, what they log waits here.
static std::vector<std::pair<eLogLevel, std::string>>& Pending()
{
	static std::vector<std::pair<eLogLevel, std::string>> pending;
	return pending;
}

static const size_t MAX_PENDING = 200;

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
	if (s_file)
	{
		fprintf(s_file, "%s\n", line.c_str());
		// the last lines matter most if the game crashes
		fflush(s_file);
	}
#ifdef _DEBUG
	printf("%s\n", line.c_str());
#endif
}

// Next to the other mod files, not in the game folder. Empty if the path is too long.
static std::wstring LogPath()
{
	wchar_t path[MAX_PATH] = {};
	const DWORD length = GetModuleFileNameW((HMODULE)&__ImageBase, path, MAX_PATH);
	if (length == 0 || length >= MAX_PATH)
		return L"";

	wchar_t* end = wcsrchr(path, L'\\');
	if (end)
		end[1] = 0x00;
	return std::wstring(path) + LOGNAME;
}

void eLog::Initialize(bool detailed)
{
	EnterCriticalSection(&Lock());

	s_maxLevel = detailed ? LOG_DEBUG : LOG_INFO;
	const std::wstring path = LogPath();
	if (!path.empty() && !s_file)
		s_file = _wfopen(path.c_str(), L"w");
	if (s_file)
	{
		time_t ttime = time(0);
		fprintf(s_file, "Logging Started - %s", ctime(&ttime));
		fprintf(s_file, "Detailed log: %s\n", detailed ? "on" : "off");
		fflush(s_file);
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
	else if (Pending().size() < MAX_PENDING)
		Pending().emplace_back(level, line);
	LeaveCriticalSection(&Lock());
}
