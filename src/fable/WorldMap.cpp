#include "WorldMap.h"
#include "../core.h"

bool CWorldMap::IsPosPassable(int x, int y)
{
	const int cell[2] = { x, y };
	return CallMethodAndReturn<bool, 0x4FCBD0, CWorldMap*, const int*>(this, cell);
}

float CWorldMap::GetGroundZ(const CVector* pos)
{
	return CallMethodAndReturn<float, 0x63A300, CWorldMap*, const CVector*>(this, pos);
}

void CWorldMap::ReloadCurrentRegion()
{
	CallMethod<0x5025B0, CWorldMap*>(this);
}

bool CWorldMap::IsLoadingAnyMap()
{
	return CallMethodAndReturn<bool, 0x4FB4A0, CWorldMap*>(this);
}

bool CWorldMap::IsMapLoaded(int index)
{
	return CallMethodAndReturn<bool, 0x4FC050, CWorldMap*, int>(this, index);
}

int CWorldMap::GetMapNumberAt(const CVector* pos)
{
	return CallMethodAndReturn<int, 0x4FC0C0, CWorldMap*, const CVector*>(this, pos);
}

void CWorldMap::LoadRegion(int index, ELoadType load_type, bool load_navigation)
{
	CallMethod<0x500540, CWorldMap*, int, ELoadType, bool>(this, index, load_type, load_navigation);
}

void CWorldMap::UnloadRegion(int index, bool save_things)
{
	CallMethod<0x4FEEC0, CWorldMap*, int, bool>(this, index, save_things);
}

void CWorldMap::SetPlayerPos(int player, CVector* pos, ELoadType load_type)
{
	CallMethod<0x5063E0, CWorldMap*, int, CVector*, ELoadType>(this, player, pos, load_type);
}