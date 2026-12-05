#include "HUD.h"
#include "..\plugin\Menu.h"
#include "..\core.h"

bool __fastcall HUD::Display(int ptr)
{
	if (FableMenu::ms_bDisableHUD)
		return false;
	else
		return *(int*)(ptr + 660) != 1;
}

CHUD* GetHud()
{
	return *(CHUD**)0x13B8790;
}


CMiniMap* CHUD::GetMiniMap()
{
	return CallMethodAndReturn<CMiniMap*, 0x437CE0, CHUD*>(this);
}

void CMiniMap::AddMarker(CThing* thing, int graphic)
{
	CallMethod<0x82A890, CMiniMap*, CThing*, int>(this, thing, graphic);
}

void CMiniMap::RemoveMarker(CThing* thing)
{
	CallMethod<0x82A380, CMiniMap*, CThing*>(this, thing);
}