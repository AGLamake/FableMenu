#include "Enemy.h"
#include "../../core.h"

void CTCEnemy::RemoveEnemyThing(CThing* creature)
{
	CallMethod<0x76CC00, CTCEnemy*, CThing*>(this,creature);
}

void CTCEnemy::SetFaction(CCharString* str)
{
	CallMethod<0x76C810, CTCEnemy*, CCharString*>(this, str);
}

const void* CTCEnemy::GetFaction()
{
	return *(const void**)((char*)this + 0x18);
}

void CTCEnemy::AddAlly(CThing* creature)
{
	CallMethod<0x76D270, CTCEnemy*, CThing*>(this, creature);
}

void CTCEnemy::RemoveAlly(CThing* creature)
{
	CallMethod<0x76C850, CTCEnemy*, CThing*>(this, creature);
}

void CTCEnemy::AddEnemy(CThing* creature)
{
	CallMethod<0x76D1B0, CTCEnemy*, CThing*>(this, creature);
}

bool CTCEnemy::IsEnemyOf(CThing* creature)
{
	return CallMethodAndReturn<bool, 0x76CCE0, CTCEnemy*, CThing*>(this, creature);
}

bool CTCEnemy::AreThingsAllies(const CThing* first, const CThing* second)
{
	typedef bool(__fastcall* Allies)(const CThing*, const CThing*);
	return ((Allies)0x76D4F0)(first, second);
}
