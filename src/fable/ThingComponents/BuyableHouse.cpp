#include "BuyableHouse.h"
#include "../../core.h"

void CTCBuyableHouse::Evict()
{
	CallMethod<0x6C0FD0, CTCBuyableHouse*>(this);
}

bool CTCBuyableHouse::HasDummyVillagers()
{
	return CallMethodAndReturn<bool, 0x8D3350, CTCBuyableHouse*>(this);
}

// the starts of SetOwnedByPlayer(bool) and SetRented(bool) in Fable.exe
static bool CodeMatches()
{
	static const bool matches =
		Memory::MemEquals(0x6C17B0, {0x56, 0x57, 0x8B, 0xF1, 0xE8}) &&
		Memory::MemEquals(0x6C1150, {0xA1, 0xA0, 0x86, 0x3B, 0x01, 0x53, 0x56, 0x57, 0x8B, 0xF9});
	return matches;
}

bool CTCBuyableHouse::SetOwnedByPlayer(bool owned)
{
	if (!CodeMatches())
		return false;
	CallMethod<0x6C17B0, CTCBuyableHouse*, bool>(this, owned);
	return true;
}

bool CTCBuyableHouse::isBuildingBeingUsed(bool ignore_homebuilding)
{
	return CallMethodAndReturn<bool,0x6BFB10, CTCBuyableHouse*,bool>(this, ignore_homebuilding);
}

bool CTCBuyableHouse::SetRented(bool rented)
{
	if (!CodeMatches())
		return false;
	CallMethod<0x6C1150, CTCBuyableHouse*, bool>(this, rented);
	return true;
}

void CTCBuyableHouse::CountMoneyBags()
{
	CallMethod<0x6C04D0, CTCBuyableHouse*>(this);
}