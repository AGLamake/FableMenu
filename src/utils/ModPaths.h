#pragma once
#include <string>

// Everything except FableMenu.asi lives in the FableMenu folder next to it.
// Relative paths below are for CIniReader, which adds the plugin folder.
#define MOD_FOLDER "FableMenu\\"
#define MOD_INI MOD_FOLDER "FableMenu.ini"
#define MOD_USER_INI MOD_FOLDER "user.ini"

// folder of FableMenu.asi, with a trailing backslash
std::string GetPluginDir();
// GetPluginDir() + MOD_FOLDER
std::string GetModDir();
// the same in UTF-8, for ImGui
std::string GetModDirUTF8();
// lang.ini of a language, relative to the plugin folder
std::string GetLangIniName(const std::string &code);

// Creates the FableMenu folder and copies the settings of an older version
// that kept them next to the plugin. Existing files are never overwritten.
void PrepareModFolder();
