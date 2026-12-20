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

static float &DrunkField(CTCHeroStats *stats, int offset)
{
	return *(float *)((char *)stats + offset);
}

float CTCHeroStats::GetDrunkenness()
{
	return DrunkField(this, 0x19C);
}

float CTCHeroStats::GetMaxDrunkenness()
{
	return CallMethodAndReturn<float, 0x57A89D, CTCHeroStats*>(this);
}

void CTCHeroStats::SetDrunkenness(float level)
{
	if (level <= 0.0f) {
		CallMethod<0x57A5BE, CTCHeroStats*>(this);
		return;
	}
	DrunkField(this, 0x19C) = level;
	// the beer still to be absorbed would add to it again
	DrunkField(this, 0x1A0) = 0.0f;
	*((char *)this + 0x1B8) = 1;
}
