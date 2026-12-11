#include "ThingSearchTools.h"
#include "../core.h"

FableList* CThingSearchTools::PeekTypeList(int type)
{
	return CallMethodAndReturn<FableList*, 0x49C780, CThingSearchTools*, int>(this, type);
}

FableList* CThingSearchTools::PeekClassList()
{
    return CallMethodAndReturn<FableList*, 0x49C770, CThingSearchTools*>(this);
}
