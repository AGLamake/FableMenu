#pragma once
#include <Windows.h>
#include <string>
#include <vector>

struct eLanguageInfo {
	std::string code;
	std::string name;
};

// menu hotkeys, 0 means not assigned
enum eHotkey {
	HK_HERO_GOD_MODE,
	HK_INFINITE_WILL,
	HK_SLOWMOTION,
	HK_TELEPORT_TO_CAMERA,
	HK_TOGGLE_HUD,
	HK_QUICK_SAVE,
	HK_INFINITE_HEALTH,
	HK_HERO_JUMP,
	HK_HERO_SPRINT,
	HK_ENEMY_GOD_MODE,
	HK_KILL_MODE,
	HK_FREE_CAMERA,
	HK_COUNT
};

struct eMouseSettings {
	float sens;
	// the turn speed of the camera of a controlled creature, a part of sens
	float possess_sens;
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
	// fullscreen at the desktop resolution, the frontend is not stretched then
	bool bNativeFullscreen = false;
	// mouse movement from the Windows cursor, see helper/AbsoluteMouse.h
	bool bAbsoluteMouse = false;
	// writes debug messages to FableMenu.log too
	bool bDetailedLog = false;
	// potions are drunk with the animation, as beer is
	bool bDrinkAnimation = false;
	bool bQuickBeer = false;
	// keeps the chosen menu toggles between launches, see RememberedToggles.h
	bool bRememberToggles = false;
	// shows the Player tab, mode lists and manual name inputs
	bool bDeveloperMode = false;
	// creatures and objects marked as crashing the game stand in the lists
	bool bShowCrashing = false;
	// the editor's layout in FableMenu\maps and whether to put it in place
	std::string layoutName;
	bool bApplyLayout = true;
	bool bMarkSelected = false;
	// the tabbed menu instead of the new one
	bool bOldMenu = false;
	// -1 until the player picks a free camera type
	int iCameraMode = -1;
	

	// free camera keys
	int iFreeCameraKeyForward;
	int iFreeCameraKeyBack;
	int iFreeCameraKeyLeft;
	int iFreeCameraKeyRight;
	int iFreeCameraKeyUp;
	int iFreeCameraKeyDown;

	// game action keys
	int iHeroJumpKey;

	int iHotkeys[HK_COUNT] = {};

	// Lua console, developer mode only; 0 = no key
	int iConsoleKey = 0;
	int iLuaInstructionLimit = 10000000;
	int iConsoleHistory = 100;


	eMouseSettings mouse;
	static constexpr float MIN_MENU_SCALE = 0.8f;
	static constexpr float MAX_MENU_SCALE = 4.0f;
	float fMenuScale;
	int iMenuColor = 0;
	float customMenuColor[3] = { 0.78f, 0.60f, 0.21f };
	// the new menu: 0 on the left, 1 on the right
	int iMenuSide = 0;
	// its place and size once moved, see MenuState::PanelRect
	float fPanel[4] = { -1.0f, 0.0f, 0.0f, 0.0f };
	float fMenuOpacity = 0.96f;
	// width of the cards of things, in font heights
	float fCardWidth = 22.4f;
	// values over the game: bits of OverlayRule::Item and its corner
	int iOverlayItems = 0;
	int iOverlayCorner = 2;
	// the shield spell: its looping sound, see ShieldSound.h
	bool bShieldMute = false;
	// the tag of its sound event, empty for the game's own
	std::string sShieldSound;
	int iShieldVolume = 100;
	// share of the damage the shield gives back, percent
	int iShieldThorns = 50;
	// how much of the hero's scars is seen, percent
	int iScarVisibility = 100;
	// where the player left it, and the blocks folded otherwise than usual
	// the folder of the menu theme in FableMenu\themes, empty for the standard one
	std::string sTheme;
	std::string sOpenSection;
	std::string sToggledBlocks;
	std::string sPins;
	std::string sRecent;
	// questions not to be asked again, see ConfirmRule.h: "a,b,c"
	std::string sNoAsk;
	// keys of the menu functions that have no hotkey of their own: "id:key,id:key"
	std::string sFunctionKeys;
	// folder name in FableMenu\lang, "en" is the built-in English
	std::string language;

	void SaveSettings();
	void SaveLanguage();
	void SaveRememberToggles();
	void SaveDrinkAnimation();
	void SaveQuickBeer();
	void SaveDeveloperMode();
	void SaveShowCrashing();
	void SaveMenuState();
	void SavePins();
	void SaveRecent();
	void SaveNoAsk();
	void SaveOverlay();
	void SaveShieldSound();
	void SaveShieldThorns();
	void SaveScarVisibility();
	void SaveMenuScale();
	void SaveTheme();
	void SaveLayout();
	void SaveMarkSelected();
	void SaveOldMenu();
	void SaveCameraMode(int mode);
	void ResetKeys();
	// a hotkey can't share its key with the menu, the free camera, jump or another hotkey
	bool IsHotkeyConflict(int key, const int* var) const;

};

// created in InitializeASI
extern eSettingsManager* SettingsMgr;

// English first, then every FableMenu\lang\<code> that has a lang.ini
std::vector<eLanguageInfo> FindLanguages();
