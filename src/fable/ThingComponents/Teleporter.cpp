#include "Teleporter.h"
#include "../../core.h"

void CTCTeleporter::SetAsActive(bool active)
{
	CallMethod<0x7DFEB0, CTCTeleporter*, bool>(this, active);
}
