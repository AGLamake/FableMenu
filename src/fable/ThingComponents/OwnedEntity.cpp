#include "OwnedEntity.h"
#include "../../core.h"

void CTCOwnedEntity::SetPOwner(int owner)
{
	CallMethod<0x7E8590, CTCOwnedEntity*, int>(this,owner);
}