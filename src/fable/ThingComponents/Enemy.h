#pragma once
#include "../FCore.h"

class CThing;

class CTCEnemy {
public:
	void RemoveEnemyThing(CThing* creature);
	void SetFaction(CCharString* faction);
	const void* GetFaction();
	void AddAlly(CThing* creature);
	void RemoveAlly(CThing* creature);
	void AddEnemy(CThing* creature);
	bool IsEnemyOf(CThing* creature);
	static bool AreThingsAllies(const CThing* first, const CThing* second);
};