#pragma once
#include "..\Fable.h"
#include <vector>
#include <memory>
#include <atomic>
#include "../helper/eKeyboardMan.h"
#include <map>

#define FABLEMENU_VERSION "0.10.0 (FRC)"
#define NUM_FACTIONS 30
#define NUM_BRAIN_NAMES 113
#define NUM_PARTICLES 1165
#define NUM_BUILTIN_QUESTS 189
#define NUM_EXPRESSION_NAMES 38
#define NUM_PLAYER_MODE_NAMES 48
#define NUM_CREATURE_MODE_NAMES 96
#define NUM_CREATURE_WEAPONS 144
#define NUM_ATTACK_STYLE_NAMES 89
#define NUM_HOLY_SITES 95

enum eMenuSubMenus {
	SM_Settings,
	SM_Creature_List,
	SM_Object_List,
	SM_Particle_List,
	SM_Total
};

enum eFreeCameraType {
	FREE_CAMERA_ORIGINAL,
	FREE_CAMERA_CUSTOM,
	// developer only: the editor camera, see FreeCamera::EditorMode
	FREE_CAMERA_EDITOR,
};

enum EMovementType {
	DEFAULT_MOVEMENT = -1,
	WALK_MOVEMENT = 0x2,
	RUN_MOVEMENT = 0x3,
	JOG_MOVEMENT = 0x4,
};


extern const char* szFactions[NUM_FACTIONS];
extern const char* szBrainNames[NUM_BRAIN_NAMES];
extern const char* szParticleList[NUM_PARTICLES];
extern const char* szBuiltInQuests[NUM_BUILTIN_QUESTS];
extern const char* expressionNames[NUM_EXPRESSION_NAMES];
extern const char* szPlayerModeNames[NUM_PLAYER_MODE_NAMES];
extern const char* szCreatureModeNames[NUM_CREATURE_MODE_NAMES];
extern const char* szCreatureWeapons[NUM_CREATURE_WEAPONS];
extern const char* szAttackStyleNames[NUM_ATTACK_STYLE_NAMES];
extern const char* szHolySites[NUM_HOLY_SITES];

class FableMenu {
public:
	// the window procedure and the game loop both use these two
	std::atomic<bool> m_bIsActive{false};
	bool	 m_bSubmenuActive[SM_Total] = {};
	bool     m_bPressingKey = false;
	// a key is being chosen, in either menu
	bool     WaitingForKey() const;
	std::atomic<bool> m_bIsFocused{true};

	bool	 freezeCam = false;
	bool	 m_bFrozeControls = false;
	bool	 m_bGodMode = false;
	bool	 m_bInfiniteWill = false;
	bool	 m_bMouseControl = false;
	bool     m_bForceLoadRegion = false;

	bool	 m_bNoBodyGuardsLimit = false;

	char szFactionName[128] = {};

	int		m_nFreeCameraMode = FREE_CAMERA_CUSTOM;


	int* m_pCurrentVarToChange = nullptr;
	std::atomic<unsigned> m_nPendingHotkeys{0};

	float  m_fFreeCamSpeed = 300.0f;

	CVector camPos = {};
	CVector headPos = {};

	FableMenu();

	void	 OnActivate();
	void	 OnHotkey(int key);
	// a key bound from Lua: true if it was one
	bool	 OnBindKey(int key);
	// applies hotkeys pressed since the last update; without a world they are dropped
	void	 ProcessHotkeys(CWorld* wrld);
	// takes the camera type saved in user.ini, once
	void	 RestoreCameraMode();

	void	 Draw();
	void	 DrawOldWindow();
	void	 ShowStartupHint();
	// the whole menu on a Fable.exe the mod is not for
	void	 DrawUnsupported();
	void	 Process();

	void	 DrawHeroTab();
	void	 DrawCheatsTab();
	void	 DrawPlayerTab();
	void	 DrawCreaturesTab();
	void	 DrawAppearanceCollapse(CThing* creature);
	void	 DrawActionsCollapse(CThing* creature);

	struct ObjectDataWindow {
		bool isOpen = false;
		int customModelId = 0;
		// had the focus last frame
		bool focused = false;
	};

	void	 DrawObjectData(const char* objectName, CThing* object, ObjectDataWindow& window);
	void	 DrawObjectsTab();
	void	 DrawCameraTab();
	void	 DrawWorldTab();
	void	 DrawQuestTab();
	void	 DrawMiscTab();
	void	 DrawWorldPick();
	// the tabbed window in place of the new menu
	void	 SetOldMenu(bool old);
	void	 DrawNavWalls();
	bool	 m_bShowNavWalls = false;

	struct CreatureDataWindow {
		CThing* creature = nullptr;
		bool isOpen = false;
		// chosen in the lists, empty or -1 while the creature's own is not known
		std::string brainName;
		std::string combatName;
		int factionID = -1;
		// what the creature had last frame, the lists follow it
		const void* brainDef = nullptr;
		const void* combatDef = nullptr;
		const void* faction = nullptr;
		int selectedCarrySlot = 0;
		int selectedWeaponID = 0;
		int customModelId = 0;
		// had the focus last frame
		bool focused = false;
	};

	void	 DrawCreatureData(const char* creatureName, CreatureDataWindow& window);
	void	 TakeActionItem(CThing* creature, char* objectName);
	void	 DrawPhysicsCollapse(CThing* creature);
	void	 DrawOpinionCollapse(CThing* creature);

	void	 DrawSettings();
	void	 DrawCreatureList();
	void	 DrawObjectList();
	void	 DrawParticleList();

	void	 DrawKeyBind(const char* name, int* var);
	void	 KeyBind(int* var, const char* bindName, const char* name);
	void	 GameKeyBind(int* var, const char* bindName, const char* name, EGameAction action);
	void	 HotkeyBind(int* var, const char* bindName, const char* name);

	static bool m_bCustomCameraPos;
	static bool ms_bFreeCam;
	static bool ms_bDisableHUD;
	static bool m_bCustomCameraFOV;
	// degrees, 0 until the game's own is taken over
	static float m_fCameraFov;
	static bool ms_bChangeTime;
	static bool ms_bDisableCreateParticle;
	static float m_fTime;
	// weak pointers: a particle may be gone by the time the menu looks again
	static std::vector<std::unique_ptr<CIntelligentPointer>> m_vCreatedParticles;
	static std::vector<std::unique_ptr<CIntelligentPointer>> m_vAttachedParticles;
	static bool ms_bSlowmotion;
};

FableMenu& GetMenu();
void HookRegularUpdate();
void HookWorldUpdate();
bool InGame();

bool IsWindowFocused();
char* GetUTF8String(wchar_t* name);
void CopyToClipboard(char* name);
void CopyToClipboard(char* name, char* description);
bool SetClipboardText(const char* text);
// false if there is no text on the clipboard
bool GetClipboardText(std::string& text);
bool ButtonAutoSize(const char* text);
bool ButtonAutoSize(const char* text, float extraWidth, float extraHeight);
