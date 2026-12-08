#pragma once
#include "Base.h"
#include "../FCore.h"

// TCI_NAVIGATION of a creature
class CTCCreatureNavigation : public CTCBase {
public:
	float FindPosZAt(const CVector* pos);
};
