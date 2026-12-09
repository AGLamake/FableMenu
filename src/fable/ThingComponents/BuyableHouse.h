#pragma once
#include "HeroStats.h"

class CTCBuyableHouse {
public:
	void Evict();
	bool HasDummyVillagers();
	bool isBuildingBeingUsed(bool ignore_homebuilding);
	// false when this Fable.exe does not have the expected code
	bool SetOwnedByPlayer(bool owned);
	bool SetRented(bool rented);
	void CountMoneyBags();
};