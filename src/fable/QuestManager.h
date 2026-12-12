#pragma once
#include "FCore.h"
#include <string>
#include <vector>

class CThing;

class CQuestManager
{
public:
	static CQuestManager* Get();

	bool ActivateQuest(CCharString* name, bool game, bool load_resources);
	bool IsQuestActive(CCharString* name);
	// false on a different Fable.exe
	bool IsQuestCompleted(CCharString* name);
	bool IsQuestCardActive(CCharString* name);
	bool IsAnyQuestActive();
	// always false with GEnableRegionLockingSaveSystem off
	bool IsBetweenQuestStartAndFinishScreens();
	void DeactivateQuest(CCharString* active_quest, int flags);
	
	bool SetQuestAsCompleted(CCharString* script_name, int display_screen, bool auto_save, int force_regular_auto_save);
	CThing* GetActiveQuestCardFromScriptName(CCharString* script_name);
	int GetIndexFromRegisteredQuest(CCharString* name);

	void DeactivateAllQuests();
	bool GetActiveQuestNames(std::vector<std::string>& names);
};