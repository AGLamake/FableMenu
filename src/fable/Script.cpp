#include "Script.h"
#include "..\core.h"

void SetScriptStatus(CCharString* name, EScriptStatus status)
{
	FASTCall<0xCBFAB8, CCharString*, int>(name, status);
}

EScriptStatus GetScriptStatus(CCharString* name)
{
	int script = CallMethodAndReturn<int, 0xCD39B1, int, CCharString*>(0x143E910, name);
	if (script)
		return (EScriptStatus)(*(int*)script);
	return Script_Ignored;
}

void CScriptInfoManager::AddScript(CScriptInfo* info, CCharString* str)
{
	CallMethod<0xCB5C90, CScriptInfoManager*, CScriptInfo*, CCharString*>(this, info, str);
}

