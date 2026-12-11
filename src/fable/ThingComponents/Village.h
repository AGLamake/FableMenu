#pragma once
#include "../FCore.h"

class CThing;

// Guard reinforcements of CVillagePeopleDef: guard type and how many of them
// the village spawns before moving on to the next type.
struct CGuardRespawns {
	int tiers;
	int types[8];
	int quantities[8];
};

class CTCVillage {
public:
	void EnableGuards(bool enable);
	void EnableVillagerDefTypes(bool enable, CCharString*  def_name);
	int GetNumberOfGayVillagers();
	void ClearCrimes();
	void SetVillageLimbo(bool limbo);
	// EScriptVillageAttitude, what SetVillageAttitude sets
	int GetStanceToHero();
	bool IsHeroWanted();
	int GetGuardRespawnCount();
	void SetGuardRespawnCount(int count);
	bool GetGuardRespawns(CGuardRespawns* result);
	bool SetGuardRespawnQuantity(int tier, int quantity);
};