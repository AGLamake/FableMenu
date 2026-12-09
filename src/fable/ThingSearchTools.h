#pragma once
#include "FCore.h"

class CThing;

using FableList = GameList<CThing*>;

class CThingSearchTools {
public:
	FableList* PeekTypeList(int type);
	FableList* PeekClassList();
};