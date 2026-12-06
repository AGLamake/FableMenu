#include "World.h"
#include "..\core.h"
#include "..\utils\MemoryMgr.h"

int& CWorld::ms_curFrame = *(int*)0x13B89BC;

void CWorld::SetMinimap(bool status)
{
	if (!this) return;
	*(bool*)(this + 221) = status;
}

bool* CWorld::GetMinimap()
{
	if (!this) return nullptr;
	return (bool*)(this + 221);
}

bool CWorld::isLoadRegion()
{
	if (!this) return false;
	return *(bool*)((char*)this + 0x104);
}

bool CWorld::isLoadSave()
{
	if (!this) return false;
	return *(bool*)((char*)this + 0xF8);
}

CPlayer* CWorld::GetPlayer(int id)
{
	if (!this) return nullptr;
	return CallMethodAndReturn<CPlayer*, 0x4498C0, CWorld*, int>(this, id);
}

CBulletTimeManager* CWorld::GetBulletTime()
{
	if (!this) return nullptr;
	return *(CBulletTimeManager**)((int)this + 104);
}

CThingSearchTools* CWorld::GetThingSearchTools()
{
	if (!this) return nullptr;
	return *(CThingSearchTools**)(this + 32);
}

CScriptInfoManager* CWorld::GetScriptInfoManager()
{
	if (!this) return nullptr;
	return *(CScriptInfoManager**)((int)this + 88);
}

CGameScriptInterface* CWorld::GetScriptInterface()
{
	if (!this) return nullptr;
	return *(CGameScriptInterface**)((int)this + 56);
}

void CWorld::TeleportHeroToHSP(CCharString* hsp_name)
{
	if (!this) return;
	CallMethod<0x4A0940, CWorld*, CCharString*>(this, hsp_name);
}

bool CWorld::AutoSave(bool ignore_being_between_start_and_finish_screens)
{
	if (!this) return false;
	return CallMethodAndReturn<bool, 0x4A0AE0, CWorld*, bool>(this, ignore_being_between_start_and_finish_screens);
}

bool CWorld::AutoSaveCheckPoint()
{
	if (!this) return false;
	// It returns the "checkpoint exists" flag at +0x140, which an earlier
	// checkpoint leaves set. Clear it so the result is this save's own.
	if (!Memory::MemEquals(0x4A0CBC, {0xc6, 0x85, 0x40, 0x01, 0, 0, 0x01, 0x8a, 0x85, 0x40, 0x01, 0, 0}))
		return CallMethodAndReturn<bool, 0x4A0BB0, CWorld*>(this);
	bool &exists = *reinterpret_cast<bool*>(reinterpret_cast<char*>(this) + 0x140);
	const bool previous = exists;
	exists = false;
	const bool saved = CallMethodAndReturn<bool, 0x4A0BB0, CWorld*>(this);
	if (!saved)
		exists = previous;
	return saved;
}