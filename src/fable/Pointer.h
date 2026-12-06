#pragma once
#include "Thing.h"

class CIntelligentPointer {
public:
	int  vTable;
	int  Pointer;

	CIntelligentPointer(CThing*);
	// drops the reference the game counts for this pointer
	~CIntelligentPointer() { Set(nullptr); }
	CIntelligentPointer(const CIntelligentPointer&) = delete;
	CIntelligentPointer& operator=(const CIntelligentPointer&) = delete;

	void Set(CThing* thing);

	CThing* operator *();
};