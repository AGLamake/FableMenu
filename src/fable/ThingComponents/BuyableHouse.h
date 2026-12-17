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
	bool IsOwnedByPlayer() const { return reinterpret_cast<const unsigned char*>(this)[0x11] != 0; }
	void CountMoneyBags();
};