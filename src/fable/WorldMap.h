#pragma once
#include "FCore.h"

class CWorldMap {
public:
	// ground cells are 1x1 m
	bool IsPosPassable(int x, int y);
	float GetGroundZ(const CVector* pos);
	enum ELoadType 
	{
		WAIT_FOR_LOAD,
		DONT_WAIT_FOR_LOAD
	};

	void ReloadCurrentRegion();
	bool IsLoadingAnyMap();
	bool IsMapLoaded(int index);
	// 0 where there is no map
	int GetMapNumberAt(const CVector* pos);
	void LoadRegion(int index, ELoadType load_type, bool load_navigation);
	void UnloadRegion(int index, bool save_things);
	void SetPlayerPos(int player, CVector* pos, ELoadType load_type);
};