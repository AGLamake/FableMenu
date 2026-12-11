#pragma once
#include "HeroStats.h"

class CThing;

class CTCWife {
public:
	void Marry(bool instance_with_no_cutscene);
	void Divorce();
	void HaveSex();
	bool IsMarriedToThePlayer();
};

// Call once at the start. The game crashes when it updates a spouse that has no
// opinion of the hero, only the menu can marry such a creature.
void GuardWifeUpdate();
