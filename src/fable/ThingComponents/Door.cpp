#include "Door.h"
#include "../../core.h"

void CTCDoor::Open(bool set_physics_mesh)
{
	CallMethod<0x730C00, CTCDoor*, bool>(this, set_physics_mesh);
}