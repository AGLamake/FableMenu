#include "PlayerManager.h"
#include "..\core.h"

CPlayer* CPlayerManager::GetMainPlayer()
{
	if (!this) return nullptr;
	return CallMethodAndReturn<CPlayer*, 0x449970, CPlayerManager*>(this);
}
