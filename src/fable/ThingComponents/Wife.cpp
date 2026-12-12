#include "Wife.h"
#include "../../core.h"
#include "../Thing.h"
#include "../../gui/log.h"
#include "../../helper/InstallHook.h"

void CTCWife::Marry(bool instance_with_no_cutscene)
{
	CallMethod<0x6D18A0, CTCWife*, bool>(this, instance_with_no_cutscene);
}

void CTCWife::Divorce()
{
	CallMethod<0x6D0180, CTCWife*>(this);
}

void CTCWife::HaveSex()
{
	CallMethod<0x6CF920, CTCWife*>(this);
}

bool CTCWife::IsMarriedToThePlayer()
{
	return CallMethodAndReturn<bool, 0x6CEC80, CTCWife*>(this);
}

using WifeUpdateFn = void(__thiscall *)(CTCWife *);
static WifeUpdateFn originalWifeUpdate = nullptr;

static void __fastcall WifeUpdate(CTCWife *wife, void *)
{
	CThing *thing = *reinterpret_cast<CThing **>(reinterpret_cast<char *>(wife) + 4);
	if (thing && thing->HasTC(TCI_CREATURE_OPINION_OF_HERO))
		originalWifeUpdate(wife);
}

void GuardWifeUpdate()
{
	// CTCWife::FrameUpdate
	constexpr uintptr_t update = 0x6D1E30;
	if (!Memory::MemEquals(update, {0x83, 0xec, 0x2c, 0x53, 0x55, 0x56, 0x8b, 0xf1, 0x8a, 0x46, 0x26}))
	{
		LogWarning("Wife code does not match this Fable.exe");
		return;
	}
	InstallHook("WifeUpdate", reinterpret_cast<void *>(update), reinterpret_cast<void *>(&WifeUpdate),
		reinterpret_cast<void **>(&originalWifeUpdate));
}
