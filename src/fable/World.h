#pragma once
#include "Player.h"
#include "BulletTime.h"
#include "Script.h"
#include "ScriptInterface.h"
#include "ThingSearchTools.h"

class CWorld {
public:
	bool isLoadRegion();
	bool isLoadSave();
	bool* GetMinimap();
	void SetMinimap(bool status);
	void TeleportHeroToHSP(CCharString* hsp_name);
	bool AutoSave(bool ignore_being_between_start_and_finish_screens);
	bool AutoSaveCheckPoint();

	CPlayer* GetPlayer(int id);
	CBulletTimeManager* GetBulletTime();
	// time of day from 0 to 1, null without a game clock
	float* GetDayTime();
	CThingSearchTools* GetThingSearchTools();
	CScriptInfoManager* GetScriptInfoManager();
	CGameScriptInterface* GetScriptInterface();

	static int& ms_curFrame;
};