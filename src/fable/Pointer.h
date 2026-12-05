#pragma once
#include "Thing.h"

class CIntelligentPointer {
public:
	int  vTable;
	int  Pointer;

	CIntelligentPointer(CThing*);

	void Set(CThing* thing);

	CThing* operator *();
};