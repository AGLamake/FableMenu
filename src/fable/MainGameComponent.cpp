#include "MainGameComponent.h"

CMainGameComponent* CMainGameComponent::Get()
{
    return *(CMainGameComponent**)(0x13B86A0);
}

CWorld* CMainGameComponent::GetWorld()
{
    return *(CWorld**)((char*)this + 36);
}

CPlayerManager* CMainGameComponent::GetPlayerManager()
{
    return *(CPlayerManager**)((char*)this + 28);
}
