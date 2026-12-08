#pragma once
#include "../FCore.h"

class CThing;

class CTCEnemy {
public:
	void RemoveEnemyThing(CThing* creature);
	void SetFaction(CCharString* faction);
	const void* GetFaction();
	void AddAlly(CThing* creature);
	bool IsEnemyOf(CThing* creature);
};