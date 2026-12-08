#pragma once
#include "../FCore.h"

class CTCCombat
{
public:
	void SetCombatType(int* combat_def);
	const void* GetCombatTypeDef();
};