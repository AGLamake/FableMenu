#include "ModPaths.h"
#include "../gui/log.h"
#include <Windows.h>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

std::string GetPluginDir() {
	char path[MAX_PATH] = {};
	GetModuleFileNameA((HMODULE)&__ImageBase, path, MAX_PATH);
	char* lastSlash = strrchr(path, '\\');
	if (lastSlash)
		lastSlash[1] = '\0';
	return path;
}

std::string GetModDir() {
	return GetPluginDir() + MOD_FOLDER;
}

std::string GetModDirUTF8() {
	wchar_t path[MAX_PATH] = {};
	GetModuleFileNameW((HMODULE)&__ImageBase, path, MAX_PATH);
	wchar_t* lastSlash = wcsrchr(path, L'\\');
	if (lastSlash)
		lastSlash[1] = L'\0';
	char utf8[MAX_PATH * 3] = {};
	WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof(utf8), NULL, NULL);
	return std::string(utf8) + MOD_FOLDER;
}

std::string GetLangIniName(const std::string& code) {
	return MOD_FOLDER "lang\\" + code + "\\lang.ini";
}

void PrepareModFolder() {
	std::string plugin = GetPluginDir();
	CreateDirectoryA(GetModDir().c_str(), NULL);

	// older versions kept these next to the plugin
	const char* moved[][2] = {
		{ "FableMenu.ini", MOD_INI },
		{ "fablemenu_user.ini", MOD_USER_INI },
	};
	for (auto& file : moved)
	{
		if (CopyFileA((plugin + file[0]).c_str(), (plugin + file[1]).c_str(), TRUE))
			LogInfo("Copied %s from an older version to %s", file[0], file[1]);
	}
}
