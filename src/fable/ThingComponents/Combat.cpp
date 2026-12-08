#include "Combat.h"
#include "../../core.h"

const void* CTCCombat::GetCombatTypeDef()
{
	return *(const void**)((char*)this + 0x28);
}

void CTCCombat::SetCombatType(int* combat_def)
{
	CallMethod<0x7355F0, CTCCombat*, int*>(this, combat_def);
}