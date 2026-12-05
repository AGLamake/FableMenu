#pragma once
#include <Windows.h>
#include <string>
#include <vector>

struct eLanguageInfo {
	std::string code;
	std::string name;
};

struct eMouseSettings {
	float sens;
	bool invert_y;
	bool invert_x;
};


class eSettingsManager {
public:
	eSettingsManager();

	int iMenuOpenKey = VK_OEM_3;
	int iOverwriteConstantFPS = 15;
	int  iDefaultX;
	int  iDefaultY;
	bool bSlowMotionEffectsEverything = false;
	bool bUseBuiltInWindowedMode = false;
	// writes debug messages to FableMenu.log too
	bool bDetailedLog = false;
	// keeps the chosen menu toggles between launches, see RememberedToggles.h
	bool bRememberToggles = false;
	// shows the Player tab, mode lists and manual name inputs
	bool bDeveloperMode = false;
	

	// free camera keys
	int iFreeCameraKeyForward;
	int iFreeCameraKeyBack;
	int iFreeCameraKeyLeft;
	int iFreeCameraKeyRight;
	int iFreeCameraKeyUp;
	int iFreeCameraKeyDown;

	// game action keys
	int iHeroJumpKey;


	eMouseSettings mouse;
	float fMenuScale;
	int iMenuColor = 0;
	float customMenuColor[3] = { 0.78f, 0.60f, 0.21f };
	// folder name in FableMenu\lang, "en" is the built-in English
	std::string language;

	void SaveSettings();
	void SaveLanguage();
	void SaveRememberToggles();
	void SaveDeveloperMode();
	void ResetKeys();

};

extern eSettingsManager* SettingsMgr;

// English first, then every FableMenu\lang\<code> that has a lang.ini
std::vector<eLanguageInfo> FindLanguages();
