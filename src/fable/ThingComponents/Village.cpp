#include "Village.h"
#include "../Thing.h"
#include "../../core.h"

void CTCVillage::EnableGuards(bool enable)
{
	CallMethod<0x65C45A, CTCVillage*, bool>(this, enable);
}

void CTCVillage::EnableVillagerDefTypes(bool enable, CCharString* def_name)
{
	CallMethod<0x65B142, CTCVillage*, bool, CCharString*>(this, enable, def_name);
}

void CTCVillage::ClearCrimes()
{
	CallMethod<0x65C2D0, CTCVillage*>(this);
}

int CTCVillage::GetNumberOfGayVillagers()
{
	return CallMethodAndReturn<int, 0x658F41, CTCVillage*>(this);
}

void CTCVillage::SetVillageLimbo(bool limbo)
{
	CallMethod<0x65C36E, CTCVillage*, bool>(this, limbo);
}

// Offsets below are taken from the retail exe, they don't match the PDB.
int CTCVillage::GetStanceToHero()
{
	return *(int*)((int)this + 0x98);
}

// The game's own answer from its last check for a fine to pay, the check itself isn't repeated.
bool CTCVillage::IsHeroWanted()
{
	return *(bool*)((int)this + 0xE4);
}

int CTCVillage::GetGuardRespawnCount()
{
	return *(int*)((int)this + 0xA4);
}

void CTCVillage::SetGuardRespawnCount(int count)
{
	*(int*)((int)this + 0xA4) = count;
}

// Returns CVillagePeopleDef of the village with an extra reference, see ReleaseDef.
static int AcquirePeopleDef(CTCVillage* village)
{
	int thing = *(int*)((int)village + 4);
	if (!thing)
		return 0;
	int def = *(int*)(thing + 0x70);
	if (!def)
		return 0;

	int peopleDef = 0;
	if (!CallMethodAndReturn<bool, 0x512FE0, int, int*>(def, &peopleDef))
		return 0;
	return peopleDef;
}

static void ReleaseDef(int def)
{
	if (def && --*(int*)(def + 4) == 0)
		(*(void(__thiscall**)(int))(*(int*)def + 4))(def);
}

static int GetRespawnTiers(int peopleDef)
{
	int* types = *(int**)(peopleDef + 0xA8);
	int* typesEnd = *(int**)(peopleDef + 0xAC);
	int* quantities = *(int**)(peopleDef + 0xB4);
	int* quantitiesEnd = *(int**)(peopleDef + 0xB8);
	if (!types || !quantities || typesEnd < types)
		return 0;
	int tiers = typesEnd - types;
	// the game ignores the list when the two vectors differ in size
	if (quantitiesEnd - quantities != tiers || tiers > 8)
		return 0;
	return tiers;
}

bool CTCVillage::GetGuardRespawns(CGuardRespawns* result)
{
	result->tiers = 0;
	int def = AcquirePeopleDef(this);
	if (!def)
		return false;

	int tiers = GetRespawnTiers(def);
	int* types = *(int**)(def + 0xA8);
	int* quantities = *(int**)(def + 0xB4);
	for (int i = 0; i < tiers; i++)
	{
		result->types[i] = types[i];
		result->quantities[i] = quantities[i];
	}
	result->tiers = tiers;
	ReleaseDef(def);
	return tiers > 0;
}

// Changes the shared def, so every village built from it is affected until the game restarts.
bool CTCVillage::SetGuardRespawnQuantity(int tier, int quantity)
{
	int def = AcquirePeopleDef(this);
	if (!def)
		return false;

	bool changed = tier >= 0 && tier < GetRespawnTiers(def);
	if (changed)
		(*(int**)(def + 0xB4))[tier] = quantity;
	ReleaseDef(def);
	return changed;
}

namespace {

// the thing a CIntelligentPointer holds, null once it is gone
CThing* Held(const char* pointer)
{
	void* const* reference = *(void* const* const*)(pointer + 4);
	CThing* thing = reference ? (CThing*)*reference : nullptr;
	return thing && !(((const unsigned char*)thing)[0x91] & 1) ? thing : nullptr;
}

}

// The list the game walks in EnableVillagerDefTypes: dummy villager things,
// their component has the kind at 0xC, the villager at 0x30, enabled at 0x48
void CTCVillage::GetVillagerPlaces(std::vector<CVillagerPlace>& result)
{
	result.clear();
	const char* head = *(const char* const*)((const char*)this + 0x74);
	if (!head)
		return;
	int left = 4096;
	for (const char* node = *(const char* const*)head; node && node != head && left-- > 0; node = *(const char* const*)node) {
		CThing* dummy = Held(node + 8);
		if (!dummy || !dummy->HasTC(TCI_DUMMY_VILLAGER))
			continue;
		const char* place = (const char*)dummy->GetTC(TCI_DUMMY_VILLAGER);
		result.push_back({ *(const int*)(place + 0xC), *(const bool*)(place + 0x48), Held(place + 0x30) });
	}
}
