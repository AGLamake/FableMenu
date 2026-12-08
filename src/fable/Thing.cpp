#include "Thing.h"
#include "..\core.h"
#include "..\utils\MemoryMgr.h"

CThingManager* CThing::GetCurrentThingManager()
{
    return *(CThingManager**)0x13B8A1C;
}

const CPlayer* CThing::PeekPlayer()
{
	if (!this) return nullptr;
    return CallMethodAndReturn<const CPlayer*, 0x4C7A10, CThing*>(this);
}

CTCBase* CThing::AddTC(CCharString* name, int voverride, int pparams_base)
{
	if (!this) return nullptr;
    return CallMethodAndReturn<CTCBase*, 0x4C9D60, CThing*, CCharString*, int, int>(this, name, voverride, pparams_base);
}

CTCBase* CThing::GetTC(ETCInterfaceType id)
{
	if (!this) return nullptr;
    if (!HasTC(id)) return nullptr;

    // Components are a sorted vector of {id, component} pairs at +0x44 (first) and +0x48 (last).
    // Offsets are in bytes: this + 72 on a CThing* used to read 72 * sizeof(CThing) away.
    int v29 = id;
    int v5 = CallMethodAndReturn<int, 0x40F020, int, int*>((int)this + 68, &v29);
    int last = *(int*)((char*)this + 72);
    if (!v5 || v5 == last || *(int*)v5 != id)
        return nullptr;
    return *(CTCBase**)(v5 + 4);
}

bool CThing::HasTC(ETCInterfaceType id)
{
	if (!this) return false;
    return CallMethodAndReturn<bool, 0x4118C0, CThing*, ETCInterfaceType>(this, id);
}

void CThing::RemoveTC(ETCInterfaceType id)
{
	if (!this) return;
    CallMethod<0x4C9840, CThing*, ETCInterfaceType>(this, id);
}

CVector* CThing::GetPosition()
{
	if (!this) return nullptr;
    return CallMethodAndReturn<CVector*, 0x4C73D0, CThing*>(this);
}

CThing* __fastcall CreateThing(int id, CVector* pos, int plr, int unk, int unk2, char* name)
{
    CCharString tmp(name);
    return FASTCallAndReturn<CThing*, 0x703210, int, CVector*, int, int, int, CCharString*>(id, pos, plr, unk, unk2, &tmp);
}

int GetThingID(char* name)
{
    int id = -1;
    int manager = CallAndReturn<int, 0x44C6B0>();
    if (manager)
    {
        CCharString str(name);
        id = CallMethodAndReturn<int, 0x9AD410, int, CCharString*>(manager, &str);
    }
    return id;
}

CThing* __fastcall CreateCreature(int id, CVector* pos, int plr)
{
    CreatureAI ai = {};
    ai.IsPlayer = false;
    ai.Draw = true;
    ai.unk[0] = true;

    return FASTCallAndReturn<CThing*, 0x833800, int, CVector*, int, CreatureAI*>(id, pos, plr, &ai);
}

ECreatureType CThing::GetCreatureType()
{
	if (!this) return static_cast<ECreatureType>(0);
    return CallMethodAndReturn<ECreatureType, 0x662000, CThing*>(this);
}

ECreatureProperty CThing::GetCreatureProperty()
{
	if (!this) return static_cast<ECreatureProperty>(0);
    return CallMethodAndReturn<ECreatureProperty, 0x662010, CThing*>(this);
}

int CThing::GetActionID()
{
	if (!this) return 0;
    return CallMethodAndReturn<int, 0x692620, CThing*>(this);
}

void CThing::LockAllDoors(bool lock, bool avoid_hero)
{
	if (!this) return;
    CallMethod<0x82DB00, CThing*, bool, bool>(this, lock, avoid_hero);
}

void CThing::Kill(bool perform)
{
	if (!this) return;
    CallMethod<0x4C9B80, CThing*, bool>(this, perform);
}

bool CThing::CanBeKilled() const
{
    constexpr unsigned char damageable = 0x01;
    constexpr unsigned char killable = 0x02;
    const auto flags = reinterpret_cast<const unsigned char*>(this)[0xBC];
    return (flags & (damageable | killable)) == (damageable | killable);
}

// The creature's death code tests this bit before scattering the orbs
bool CThing::CanSetExperienceOrbs()
{
    static const bool matches = Memory::MemEquals(0x6642E7, { 0xF6, 0x86, 0x5C, 0x01, 0x00, 0x00, 0x20 });
    return matches;
}

bool CThing::LeavesExperienceOrbs() const
{
    return (reinterpret_cast<const unsigned char*>(this)[0x15C] & 0x20) != 0;
}

void CThing::SetLeavesExperienceOrbs(bool leave)
{
    if (!this || !CanSetExperienceOrbs()) return;
    unsigned char& flags = reinterpret_cast<unsigned char*>(this)[0x15C];
    flags = leave ? flags | 0x20 : flags & ~0x20;
}

bool CThing::isThingAlive()
{
	if (!this) return false;
    return CallMethodAndReturn<bool, 0x4CC340, CThing*>(this);
}

void CThing::SetInLimbo(bool on)
{
	if (!this) return;
    CallMethod<0x4C8CF0, CThing*, int>(this, on);
}

bool CThing::SetCurrentAction(CTCBase* action)
{
	if (!this) return false;
    return CallMethodAndReturn<bool, 0x6644F0, CThing*, CTCBase*>(this, action);
}

bool CThing::IsFreeToPerformAction(CTCBase* action)
{
	if (!this) return false;
    return CallMethodAndReturn<bool, 0x662210, CThing*, CTCBase*>(this, action);
}

bool CThing::HasPrecedingAction()
{
	if (!this) return false;
    return CallMethodAndReturn<bool, 0x692EC0, CThing*>(this);
}

bool CThing::IsChild()
{
	if (!this) return false;
    return CallMethodAndReturn<bool, 0x661F70, CThing*>(this);
}

void CThing::SetNewBrain(int brain_def)
{
	if (!this) return;
    CallMethod<0x833010, CThing*, int>(this, brain_def);
}

void CThing::LearnAbility(EHeroAbility ability, bool learn, int quick_access_slot, bool silent)
{
	if (!this) return;
    CallMethod<0x6AC690, CThing*, EHeroAbility, int, int, int>(this, ability, learn, quick_access_slot, silent);
}

void CThing::LearnExpression(CCharString* expression_name, int quick_access_slot, bool silent)
{
	if (!this) return;
    CallMethod<0x6AC430, CThing*, CCharString*, int, bool>(this, expression_name, quick_access_slot, silent);
}

bool CThing::IsExpressionAvailable(CCharString* expression_name)
{
	if (!this) return false;
    return CallMethodAndReturn<bool, 0x6AC390, CThing*, CCharString*>(this, expression_name);
}

CWorldMap* CThing::GetWorldMap()
{
    return CallAndReturn<CWorldMap*, 0x4C79D0>();
}

CThingSearchTools* CThing::GetThingSearchTools()
{
	if (!this) return nullptr;
    return CallMethodAndReturn<CThingSearchTools*, 0x686D80, CThing*>(this);
}

CDefString CThing::GetDefName()
{
    CDefString def;
    if (this)
        CallMethod<0x4C7CC0, CThing*, CDefString*>(this, &def);
    return def;
}

int CThing::GetDefIndex() const
{
    return *reinterpret_cast<const unsigned short*>(reinterpret_cast<const char*>(this) + 0x8C);
}

// the game looks the name up without checking the index and crashes on an empty entry
bool CThing::HasDefinition() const
{
    const char* component = *reinterpret_cast<char**>(0x13B8A1C);
    const char* defs = component ? *reinterpret_cast<char* const*>(component + 0x20) : nullptr;
    if (!defs)
        return false;

    void** begin = *reinterpret_cast<void** const*>(defs + 0xA4);
    void** end = *reinterpret_cast<void** const*>(defs + 0xA8);
    const int index = GetDefIndex();
    return begin && index < end - begin && begin[index];
}

void CThing::ClearQueuedActions()
{
	if (!this) return;
    CallMethod<0x663600, CThing*>(this);
}

void CThing::FinishCurrentAction()
{
	if (!this) return;
    CallMethod<0x662650, CThing*>(this);
}

int CThing::GetThingID(char* name)
{
    int id = -1;
    int manager = CallAndReturn<int, 0x44C6B0>();
    if (manager)
    {
        CCharString str(name);
        id = CallMethodAndReturn<int, 0x9AD410, int, CCharString*>(manager, &str);
    }
    return id;
}