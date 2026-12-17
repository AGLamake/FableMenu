#include "ShieldThorns.h"

#include "Bodyguards.h"
#include "Settings.h"
#include "ShieldThornsRule.h"
#include "WorldActions.h"
#include "menu/MakeParts.h"
#include "menu/MenuCommon.h"
#include "../fable/GameAccess.h"
#include "../gui/log.h"
#include <atomic>

namespace ShieldThorns {

namespace {

// CTCCombat::SetStruck gives the hit to the shield here
constexpr uintptr_t takeDamageCall = 0x734D9C;
// CTCPhysicalShieldSpell::TakeDamage
constexpr uintptr_t takeDamage = 0x79E250;
// CTCEnemy::AreThingsAllies
constexpr uintptr_t areAllies = 0x76D4F0;
// CThingPhysical::ModifyHealth, it minds those who can't be hurt or killed
constexpr uintptr_t modifyHealth = 0x6A68F0;
// CHitParameters
constexpr int thingHitting = 0x50;

using AreAlliesFn = bool(__fastcall *)(CThing *, CThing *);
using ModifyHealthFn = void(__thiscall *)(CThing *, float, bool);

std::atomic<bool> enabled{false};
bool installed = false;

// shows who the damage went back to
void Flash(CThing *thing) {
  CVector chest = *thing->GetPosition();
  chest.Z += 1.0f;
  bool known = false;
  CreateEffectNow("PHYSICAL_SHIELD_1_HIT", chest, known);
}

// the shield and the hit are only looked at, the game goes on with both
void __stdcall OnShieldHit(unsigned char *shield, unsigned char *params, float taken) {
  CThing *hero = Game::Hero();
  if (!enabled || !hero || *reinterpret_cast<CThing **>(shield + 4) != hero)
    return;
  CThing *attacker = CallMethodAndReturn<CThing *, 0xA01B50, unsigned char *>(params + thingHitting);
  const float loss = ShieldThornsRule::Loss(taken, SettingsMgr->iShieldThorns);
  // a living creature that is not the hero's
  if (loss == 0 || !attacker || attacker == hero || !Bodyguards::Can(attacker) || Bodyguards::Is(attacker) ||
      reinterpret_cast<AreAlliesFn>(areAllies)(hero, attacker))
    return;
  reinterpret_cast<ModifyHealthFn>(modifyHealth)(attacker, loss, true);
  // the hit is still being dealt with, the rest waits for the next world update
  WorldActions::QueueOnThing(attacker, [](CWorld *, CThing *thing) {
    Flash(thing);
    // the health alone kills nobody
    if (thing->m_fHealth <= 0 && thing->CanBeKilled())
      thing->Kill(true);
  });
}

// ebx holds the hit parameters; TakeDamage takes the damage off the stack itself
__declspec(naked) void TakeDamageStub() {
  __asm {
    push ecx
    push dword ptr [esp + 8]
    push ebx
    push ecx
    call OnShieldHit
    pop ecx
    mov eax, takeDamage
    jmp eax
  }
}

} // namespace

bool Available() {
  static const bool matches =
      Memory::MemEquals(takeDamageCall, {0xE8, 0xAF, 0x94, 0x06, 0x00}) &&
      Memory::MemEquals(areAllies, {0x83, 0xEC, 0x10, 0x53, 0x56, 0x8B, 0xF2}) &&
      Memory::MemEquals(modifyHealth, {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0xD9, 0x45, 0x08});
  return installed || matches;
}

bool Enabled() { return enabled; }

void Set(bool on) { enabled = on && Available(); }

void Update() {
  if (installed || !enabled)
    return;
  Memory::VP::InjectHook(takeDamageCall, TakeDamageStub);
  installed = true;
}

} // namespace ShieldThorns
