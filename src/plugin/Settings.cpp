#include "Settings.h"
#include "OverlayRule.h"
#include "ShieldSoundRule.h"
#include "ShieldThornsRule.h"
#include "ScarRule.h"
#include "../utils/IniReader.h"
#include "ui/FunctionKeys.h"
#include "../utils/ModPaths.h"
#include "../gui/log.h"
#include <algorithm>

eSettingsManager* SettingsMgr = nullptr;

static const char* const hotkeyNames[HK_COUNT] = {
	"iHotkeyHeroGodMode",
	"iHotkeyInfiniteWill",
	"iHotkeySlowMotion",
	"iHotkeyTeleportToCamera",
	"iHotkeyToggleHUD",
	"iHotkeyQuickSave",
	"iHotkeyInfiniteHealth",
	"iHotkeyHeroJump",
	"iHotkeyHeroSprint",
	"iHotkeyEnemyGodMode",
	"iHotkeyKillMode",
	"iHotkeyFreeCamera",
};

static bool LanguageExists(const std::string& code)
{
	return code == "en" || CIniReader((char*)GetLangIniName(code).c_str()).Exists();
}

eSettingsManager::eSettingsManager()
{
	PrepareModFolder();

	CIniReader ini((char*)MOD_INI);
	CIniReader user((char*)MOD_USER_INI);


	iMenuOpenKey = ini.ReadInteger("Settings", "iMenuOpenKey", VK_OEM_3);
	iOverwriteConstantFPS = ini.ReadInteger("Settings", "iOverwriteConstantFPS", 15);
	bSlowMotionEffectsEverything = ini.ReadBoolean("Settings", "bSlowMotionEveywhere", false);
	bUseBuiltInWindowedMode = ini.ReadBoolean("Settings", "bUseBuiltInWindowedMode", false);
	iDefaultX = ini.ReadInteger("Settings", "iDefaultXRes", 1024);
	iDefaultY = ini.ReadInteger("Settings", "iDefaultYRes", 768);
	bDetailedLog = ini.ReadBoolean("Settings", "bDetailedLog", false);
	bNativeFullscreen = ini.ReadBoolean("Settings", "bNativeFullscreen", false);
	// bRemoteMouse is its older name
	bAbsoluteMouse = ini.ReadBoolean("Settings", "bAbsoluteMouse",
		ini.ReadBoolean("Settings", "bRemoteMouse", false));

	iFreeCameraKeyForward = user.ReadInteger("Settings", "iFreeCameraKeyForward", 0xFF);
	if (iFreeCameraKeyForward == 0xFF)
		iFreeCameraKeyForward = ini.ReadInteger("Settings", "iFreeCameraKeyForward", 104);

	iFreeCameraKeyBack = user.ReadInteger("Settings", "iFreeCameraKeyBack", 0xFF);
	if (iFreeCameraKeyBack == 0xFF)
		iFreeCameraKeyBack = ini.ReadInteger("Settings", "iFreeCameraKeyBack", 98);


	iFreeCameraKeyLeft = user.ReadInteger("Settings", "iFreeCameraKeyLeft", 0xFF);
	if (iFreeCameraKeyLeft == 0xFF)
		iFreeCameraKeyLeft = ini.ReadInteger("Settings", "iFreeCameraKeyLeft", 100);

	iFreeCameraKeyRight = user.ReadInteger("Settings", "iFreeCameraKeyRight", 0xFF);
	if (iFreeCameraKeyRight == 0xFF)
		iFreeCameraKeyRight = ini.ReadInteger("Settings", "iFreeCameraKeyRight", 102);

	iFreeCameraKeyUp = user.ReadInteger("Settings", "iFreeCameraKeyUp", 0xFF);
	if (iFreeCameraKeyUp == 0xFF)
		iFreeCameraKeyUp = ini.ReadInteger("Settings", "iFreeCameraKeyUp", 103);

	iFreeCameraKeyDown = user.ReadInteger("Settings", "iFreeCameraKeyDown", 0xFF);
	if (iFreeCameraKeyDown == 0xFF)
		iFreeCameraKeyDown = ini.ReadInteger("Settings", "iFreeCameraKeyDown", 97);

	iHeroJumpKey = user.ReadInteger("Settings", "iHeroJumpKey", 0xFF);
	if (iHeroJumpKey == 0xFF)
		iHeroJumpKey = ini.ReadInteger("Settings", "iHeroJumpKey", 0);

	for (int i = 0; i < HK_COUNT; i++)
	{
		iHotkeys[i] = ini.ReadInteger("Hotkeys", (char*)hotkeyNames[i], 0);
		if (iHotkeys[i] < 0 || iHotkeys[i] >= 0xFF || IsHotkeyConflict(iHotkeys[i], &iHotkeys[i]))
			iHotkeys[i] = 0;
	}

	sFunctionKeys = ini.ReadString("Hotkeys", "sFunctionKeys", "");

	iConsoleKey = ini.ReadInteger("Console", "iConsoleKey", 0);
	if (iConsoleKey < 0 || iConsoleKey >= 0xFF || IsHotkeyConflict(iConsoleKey, &iConsoleKey))
		iConsoleKey = 0;
	iLuaInstructionLimit = ini.ReadInteger("Console", "iLuaInstructionLimit", 10000000);
	if (iLuaInstructionLimit < 100000)
		iLuaInstructionLimit = 10000000;
	iConsoleHistory = ini.ReadInteger("Console", "iConsoleHistory", 100);
	if (iConsoleHistory < 1 || iConsoleHistory > 10000)
		iConsoleHistory = 100;

	fMenuScale = user.ReadFloat("MenuSettings", "fMenuScale", 1.0f);
	sTheme = user.ReadString("MenuSettings", "sTheme", "");
	iMenuColor = user.ReadInteger("MenuSettings", "iMenuColor", 0);
	if (iMenuColor < 0 || iMenuColor > 4)
		iMenuColor = 0;
	customMenuColor[0] = user.ReadFloat("MenuSettings", "fCustomColorR", 0.78f);
	customMenuColor[1] = user.ReadFloat("MenuSettings", "fCustomColorG", 0.60f);
	customMenuColor[2] = user.ReadFloat("MenuSettings", "fCustomColorB", 0.21f);
	for (float& component : customMenuColor)
		if (!(component >= 0.0f && component <= 1.0f)) component = 0.0f;

	iMenuSide = user.ReadInteger("MenuSettings", "iMenuSide", 0) == 1;
	const char *const panelKeys[] = { "fPanelX", "fPanelY", "fPanelWidth", "fPanelHeight" };
	for (int i = 0; i < 4; i++)
	{
		fPanel[i] = user.ReadFloat("MenuSettings", panelKeys[i], i ? 0.0f : -1.0f);
		if (!(fPanel[i] >= 0.0f && fPanel[i] <= 1.0f))
			fPanel[i] = i ? 0.0f : -1.0f;
	}
	fMenuOpacity = user.ReadFloat("MenuSettings", "fMenuOpacity", 0.96f);
	if (!(fMenuOpacity >= 0.6f && fMenuOpacity <= 1.0f))
		fMenuOpacity = 0.96f;
	fCardWidth = user.ReadFloat("MenuSettings", "fCardWidth", 22.4f);
	if (!(fCardWidth >= 16.0f && fCardWidth <= 60.0f))
		fCardWidth = 22.4f;
	sOpenSection = user.ReadString("MenuSettings", "sOpenSection", "");
	sToggledBlocks = user.ReadString("MenuSettings", "sToggledBlocks", "");
	sPins = user.ReadString("MenuSettings", "sPins", "inf_hp,inf_will,god,sprint,jump,slowmo,freecam,itemlimit");
	sRecent = user.ReadString("MenuSettings", "sRecent", "");
	sNoAsk = user.ReadString("MenuSettings", "sNoAsk", "");
	bShieldMute = user.ReadBoolean("MenuSettings", "bShieldMute", false);
	sShieldSound = ShieldSoundRule::Saved(user.ReadString("MenuSettings", "sShieldSound", ""),
	                                      user.ReadInteger("MenuSettings", "iShieldSound", 0));
	iShieldVolume = ShieldSoundRule::Volume(user.ReadInteger("MenuSettings", "iShieldVolume", ShieldSoundRule::fullVolume));
	iShieldThorns = ShieldThornsRule::Percent(user.ReadInteger("MenuSettings", "iShieldThorns", ShieldThornsRule::defaultPercent));
	iScarVisibility = ScarRule::Percent(user.ReadInteger("MenuSettings", "iScarVisibility", ScarRule::gamePercent));
	iOverlayItems = user.ReadInteger("MenuSettings", "iOverlayItems", 0) & OverlayRule::allItems;
	iOverlayCorner = user.ReadInteger("MenuSettings", "iOverlayCorner", OverlayRule::BottomLeft);
	if (iOverlayCorner < 0 || iOverlayCorner >= OverlayRule::CornerCount)
		iOverlayCorner = OverlayRule::BottomLeft;

	bRememberToggles = user.ReadBoolean("MenuSettings", "bRememberToggles", false);
	bDrinkAnimation = user.ReadBoolean("MenuSettings", "bDrinkAnimation", false);
	bQuickBeer = user.ReadBoolean("MenuSettings", "bQuickBeer", false);
	bDeveloperMode = user.ReadBoolean("MenuSettings", "bDeveloperMode", false);
	bShowCrashing = user.ReadBoolean("MenuSettings", "bShowCrashing", false);
	layoutName = user.ReadString("Editor", "sLayout", "");
	bApplyLayout = user.ReadBoolean("Editor", "bApplyLayout", true);
	bMarkSelected = user.ReadBoolean("Editor", "bMarkSelected", false);
	bOldMenu = user.ReadBoolean("MenuSettings", "bOldMenu", false);
	iCameraMode = user.ReadInteger("Editor", "iCameraMode", -1);

	// bad values in the ini are brought back to what the game and the menu can take
	if (!(fMenuScale >= MIN_MENU_SCALE))
		fMenuScale = 1.0f;
	else if (fMenuScale > MAX_MENU_SCALE)
		fMenuScale = MAX_MENU_SCALE;
	if (iMenuOpenKey < 1 || iMenuOpenKey >= 0xFF)
		iMenuOpenKey = VK_OEM_3;
	if (iOverwriteConstantFPS < 1 || iOverwriteConstantFPS > 240)
		iOverwriteConstantFPS = 15;
	if (iDefaultX < 320 || iDefaultX > 16384)
		iDefaultX = 1024;
	if (iDefaultY < 240 || iDefaultY > 16384)
		iDefaultY = 768;


	mouse.sens = user.ReadFloat("Mouse", "Sensitivity", 2.0f);
	if (!(mouse.sens >= 0.0f && mouse.sens <= 10.0f))
		mouse.sens = 2.0f;
	mouse.possess_sens = user.ReadFloat("Mouse", "PossessSensitivity", 0.5f);
	if (!(mouse.possess_sens >= 0.05f && mouse.possess_sens <= 2.0f))
		mouse.possess_sens = 0.5f;
	mouse.invert_y = user.ReadBoolean("Mouse", "InvertY", true);
	mouse.invert_x = user.ReadBoolean("Mouse", "InvertX", false);

	// Russian by default when its folder is there, English if the chosen one is gone
	language = user.ReadString("Settings", "Language", "");
	if (language.empty())
		language = LanguageExists("ru") ? "ru" : "en";
	else if (!LanguageExists(language))
	{
		LogWarning("Language folder %s has no lang.ini, using English", language.c_str());
		language = "en";
	}
	LogDebug("Menu key 0x%X, menu scale %.2f", iMenuOpenKey, fMenuScale);
}

void eSettingsManager::SaveSettings()
{
	CIniReader ini((char*)MOD_INI);
	CIniReader user((char*)MOD_USER_INI);

	ini.WriteInteger("Settings", "iMenuOpenKey", iMenuOpenKey);
	ini.WriteInteger("Settings", "iOverwriteConstantFPS", iOverwriteConstantFPS);
	ini.WriteBoolean("Settings", "bSlowMotionEveywhere", bSlowMotionEffectsEverything);
	ini.WriteBoolean("Settings", "bUseBuiltInWindowedMode", bUseBuiltInWindowedMode);
	ini.WriteInteger("Settings", "iDefaultXRes", iDefaultX);
	ini.WriteInteger("Settings", "iDefaultYRes", iDefaultY);
	ini.WriteBoolean("Settings", "bDetailedLog", bDetailedLog);
	ini.WriteBoolean("Settings", "bNativeFullscreen", bNativeFullscreen);
	ini.WriteBoolean("Settings", "bAbsoluteMouse", bAbsoluteMouse);
	for (int i = 0; i < HK_COUNT; i++)
		ini.WriteInteger("Hotkeys", (char*)hotkeyNames[i], iHotkeys[i]);
	ini.WriteString("Hotkeys", "sFunctionKeys", sFunctionKeys.c_str());
	ini.WriteInteger("Console", "iConsoleKey", iConsoleKey);

	user.WriteFloat("MenuSettings", "fMenuScale", fMenuScale);
	user.WriteInteger("MenuSettings", "iMenuColor", iMenuColor);
	user.WriteFloat("MenuSettings", "fCustomColorR", customMenuColor[0]);
	user.WriteFloat("MenuSettings", "fCustomColorG", customMenuColor[1]);
	user.WriteFloat("MenuSettings", "fCustomColorB", customMenuColor[2]);
	user.WriteInteger("MenuSettings", "iMenuSide", iMenuSide);
	user.WriteFloat("MenuSettings", "fMenuOpacity", fMenuOpacity);
	user.WriteFloat("MenuSettings", "fPanelX", fPanel[0]);
	user.WriteFloat("MenuSettings", "fPanelY", fPanel[1]);
	user.WriteFloat("MenuSettings", "fPanelWidth", fPanel[2]);
	user.WriteFloat("MenuSettings", "fPanelHeight", fPanel[3]);
	user.WriteInteger("Settings", "iFreeCameraKeyForward", iFreeCameraKeyForward);
	user.WriteInteger("Settings", "iFreeCameraKeyBack", iFreeCameraKeyBack);
	user.WriteInteger("Settings", "iFreeCameraKeyLeft", iFreeCameraKeyLeft);
	user.WriteInteger("Settings", "iFreeCameraKeyRight", iFreeCameraKeyRight);
	user.WriteInteger("Settings", "iFreeCameraKeyUp", iFreeCameraKeyUp);
	user.WriteInteger("Settings", "iFreeCameraKeyDown", iFreeCameraKeyDown);
	user.WriteInteger("Settings", "iHeroJumpKey", iHeroJumpKey);
	user.WriteFloat("Mouse", "Sensitivity", mouse.sens);
	user.WriteFloat("Mouse", "PossessSensitivity", mouse.possess_sens);
	user.WriteBoolean("Mouse", "InvertY", mouse.invert_y);
	user.WriteBoolean("Mouse", "InvertX", mouse.invert_x);
	user.WriteString("Settings", "Language", (char*)language.c_str());
	eLog::SetDetailed(bDetailedLog);
	LogInfo("Settings saved");
}

void eSettingsManager::SaveLanguage()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteString("Settings", "Language", (char*)language.c_str());
}

void eSettingsManager::SaveRememberToggles()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("MenuSettings", "bRememberToggles", bRememberToggles);
}

void eSettingsManager::SaveDrinkAnimation()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("MenuSettings", "bDrinkAnimation", bDrinkAnimation);
}

void eSettingsManager::SaveQuickBeer()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("MenuSettings", "bQuickBeer", bQuickBeer);
}

void eSettingsManager::SaveShowCrashing()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("MenuSettings", "bShowCrashing", bShowCrashing);
}

void eSettingsManager::SaveDeveloperMode()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("MenuSettings", "bDeveloperMode", bDeveloperMode);
}

void eSettingsManager::SaveMenuState()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteString("MenuSettings", "sOpenSection", sOpenSection.c_str());
	user.WriteString("MenuSettings", "sToggledBlocks", sToggledBlocks.c_str());
	user.WriteFloat("MenuSettings", "fCardWidth", fCardWidth);
}

void eSettingsManager::SavePins()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteString("MenuSettings", "sPins", sPins.c_str());
}

void eSettingsManager::SaveNoAsk()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteString("MenuSettings", "sNoAsk", sNoAsk.c_str());
}

void eSettingsManager::SaveRecent()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteString("MenuSettings", "sRecent", sRecent.c_str());
}

void eSettingsManager::SaveOverlay()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteInteger("MenuSettings", "iOverlayItems", iOverlayItems);
	user.WriteInteger("MenuSettings", "iOverlayCorner", iOverlayCorner);
}

void eSettingsManager::SaveShieldSound()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("MenuSettings", "bShieldMute", bShieldMute);
	user.WriteString("MenuSettings", "sShieldSound", sShieldSound.c_str());
	// the number of the earlier versions would bring its sound back
	user.WriteInteger("MenuSettings", "iShieldSound", 0);
	user.WriteInteger("MenuSettings", "iShieldVolume", iShieldVolume);
}

void eSettingsManager::SaveShieldThorns()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteInteger("MenuSettings", "iShieldThorns", iShieldThorns);
}

void eSettingsManager::SaveScarVisibility()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteInteger("MenuSettings", "iScarVisibility", iScarVisibility);
}

void eSettingsManager::SaveTheme()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteString("MenuSettings", "sTheme", sTheme.c_str());
}

void eSettingsManager::SaveMenuScale()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteFloat("MenuSettings", "fMenuScale", fMenuScale);
}

void eSettingsManager::SaveOldMenu()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("MenuSettings", "bOldMenu", bOldMenu);
}

void eSettingsManager::SaveMarkSelected()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteBoolean("Editor", "bMarkSelected", bMarkSelected);
}

void eSettingsManager::SaveCameraMode(int mode)
{
	iCameraMode = mode;
	CIniReader user((char*)MOD_USER_INI);
	user.WriteInteger("Editor", "iCameraMode", mode);
}

void eSettingsManager::SaveLayout()
{
	CIniReader user((char*)MOD_USER_INI);
	user.WriteString("Editor", "sLayout", (char*)layoutName.c_str());
	user.WriteBoolean("Editor", "bApplyLayout", bApplyLayout);
}

std::vector<eLanguageInfo> FindLanguages()
{
	std::vector<eLanguageInfo> languages;
	WIN32_FIND_DATAA data;
	HANDLE find = FindFirstFileA((GetModDir() + "lang\\*").c_str(), &data);
	if (find != INVALID_HANDLE_VALUE)
	{
		do
		{
			std::string code = data.cFileName;
			if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || code == "." || code == ".." || code == "en")
				continue;
			CIniReader lang((char*)GetLangIniName(code).c_str());
			if (lang.Exists())
				languages.push_back({ code, lang.ReadString("Info", "name", code.c_str()) });
		} while (FindNextFileA(find, &data));
		FindClose(find);
	}
	std::sort(languages.begin(), languages.end(),
		[](const eLanguageInfo& a, const eLanguageInfo& b) { return a.code < b.code; });
	languages.insert(languages.begin(), { "en", "English" });
	return languages;
}

void eSettingsManager::ResetKeys()
{
	iMenuOpenKey = VK_OEM_3;
	iFreeCameraKeyForward = 104;
	iFreeCameraKeyBack = 98;
	iFreeCameraKeyLeft = 100;
	iFreeCameraKeyRight = 102;
	iFreeCameraKeyUp = 103;
	iFreeCameraKeyDown = 97;
	for (int& key : iHotkeys)
		key = 0;
}

bool eSettingsManager::IsHotkeyConflict(int key, const int* var) const
{
	if (!key)
		return false;

	// no var: a function of the menu, which has to keep off the keys below
	if (var && FunctionKeys::Uses(key))
		return true;
	for (const int& hotkey : iHotkeys)
		if (&hotkey != var && hotkey == key)
			return true;
	if (var != &iConsoleKey && iConsoleKey == key)
		return true;
	if (var && (var < iHotkeys || var >= iHotkeys + HK_COUNT) && var != &iConsoleKey)
		return false;

	const int* others[] = { &iMenuOpenKey, &iFreeCameraKeyForward, &iFreeCameraKeyBack,
		&iFreeCameraKeyLeft, &iFreeCameraKeyRight, &iFreeCameraKeyUp, &iFreeCameraKeyDown,
		&iHeroJumpKey };
	for (const int* other : others)
		if (other != var && *other == key)
			return true;
	return false;
}
