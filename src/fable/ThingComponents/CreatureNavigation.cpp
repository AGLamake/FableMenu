#include "CreatureNavigation.h"
#include "../../core.h"

float CTCCreatureNavigation::FindPosZAt(const CVector* pos)
{
	return CallMethodAndReturn<float, 0x6CB6C0, CTCCreatureNavigation*, const CVector*>(this, pos);
}
