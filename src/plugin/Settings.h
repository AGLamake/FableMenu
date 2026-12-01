#pragma once
#include <Windows.h>

enum eLanguage {
	MENU_LANG_EN,
	MENU_LANG_RU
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
	int iLanguage;

	void SaveSettings();
	void SaveLanguage();
	void ResetKeys();

};

extern eSettingsManager* SettingsMgr;