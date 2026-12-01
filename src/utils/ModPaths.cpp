#include "ModPaths.h"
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

std::string GetLangIniName(const std::string& code) {
	return MOD_FOLDER "lang\\" + code + "\\lang.ini";
}

void PrepareModFolder() {
	std::string plugin = GetPluginDir();
	CreateDirectoryA(GetModDir().c_str(), NULL);

	// older versions kept these next to the plugin
	CopyFileA((plugin + "FableMenu.ini").c_str(), (plugin + MOD_INI).c_str(), TRUE);
	CopyFileA((plugin + "fablemenu_user.ini").c_str(), (plugin + MOD_USER_INI).c_str(), TRUE);
}
