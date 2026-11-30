#include "MainGameComponent.h"

CMainGameComponent* CMainGameComponent::Get()
{
    return *(CMainGameComponent**)(0x13B86A0);
}

CWorld* CMainGameComponent::GetWorld()
{
	if (!this) return nullptr;
    return *(CWorld**)(this + 36);
}

CPlayerManager* CMainGameComponent::GetPlayerManager()
{
	if (!this) return nullptr;
    return *(CPlayerManager**)(this + 28);
}
