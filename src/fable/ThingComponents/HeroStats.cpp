#include "HeroStats.h"
#include "../../core.h"

void CTCHeroStats::CheckForNewExpressions()
{
	CallMethod<0x57BE71, CTCHeroStats*>(this);
}

void CTCHeroStats::ForceRenownLevelTo(int level)
{
	CallMethod<0x57CB00, CTCHeroStats*, int>(this, level);
}

int CTCHeroStats::GetMoralityMax()
{
	return CallMethodAndReturn<int, 0x57A67E, CTCHeroStats*>(this);
}