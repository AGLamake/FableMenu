#pragma once
#include "../core.h"

class CAProgressDisplay;

namespace NProgressDisplay
{
	static CAProgressDisplay* PProgressDisplay = (CAProgressDisplay*)0x13CAA38;
	// the game's static object (CAProgressDisplay ends past +0x20C), set up once at start
	static CAProgressDisplay* const Instance = (CAProgressDisplay*)0x13B83D0;

	inline static void InitialiseProgressDisplay(CAProgressDisplay* progressDisplay)
	{
		CallMethod<0x413120, CAProgressDisplay*>(progressDisplay);
	}
};