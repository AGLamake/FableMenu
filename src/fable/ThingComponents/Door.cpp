#include "Door.h"
#include "../../core.h"

void CTCDoor::Open(bool set_physics_mesh)
{
	CallMethod<0x730C00, CTCDoor*, bool>(this, set_physics_mesh);
}

void CTCDoor::Close()
{
	CallMethod<0x730DD0, CTCDoor*>(this);
}

bool CTCDoor::IsLockableByOwner()
{
	return CallMethodAndReturn<bool, 0x730610, CTCDoor*>(this);
}

bool CTCDoor::IsScriptTriggered() const
{
	const unsigned char* def = *reinterpret_cast<unsigned char* const*>(reinterpret_cast<const char*>(this) + 0x20);
	return def && *reinterpret_cast<const int*>(def + 0x28) == 1;
}

bool CTCDoor::WantsOpen() const
{
	return reinterpret_cast<const unsigned char*>(this)[0x10] != 0;
}
