#include "ThingTransform.h"
#include "../fable/Thing.h"
#include "../fable/ThingComponents/PhysicsBase.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"

namespace ThingTransform {
namespace {

// vtables of CTCPhysicsStandard, CTCPhysicsControlled and CTCPhysicsNavigator
constexpr uintptr_t physicsVtables[] = {0x1265F84, 0x126616C, 0x1266314};
// ResetPosition and ResetRHSet slots: set the value and the one the game
// interpolates from
constexpr size_t resetPosition = 0x7C;
constexpr size_t resetRHSet = 0x80;

bool SlotIs(uintptr_t vtable, size_t slot, uintptr_t function) {
  return Memory::MemEquals(vtable + slot, {(uint8_t)function, (uint8_t)(function >> 8),
                                           (uint8_t)(function >> 16), (uint8_t)(function >> 24)});
}

bool VtablesMatch() {
  static int state = 0;
  if (!state) {
    const bool ok = SlotIs(physicsVtables[0], resetPosition, 0x6B01D0) &&
                    SlotIs(physicsVtables[0], resetRHSet, 0x723980) &&
                    SlotIs(physicsVtables[1], resetPosition, 0x6B01D0) &&
                    SlotIs(physicsVtables[1], resetRHSet, 0x723980) &&
                    SlotIs(physicsVtables[2], resetPosition, 0x726700) &&
                    SlotIs(physicsVtables[2], resetRHSet, 0x723980);
    if (!ok)
      LogWarning("Object gizmo: physics code does not match this Fable.exe");
    state = ok ? 1 : -1;
  }
  return state > 0;
}

CTCPhysicsStandard *Physics(CThing *thing) {
  if (!thing)
    return nullptr;
  return (CTCPhysicsStandard *)thing->GetTC(TCI_PHYSICS);
}

uintptr_t KnownVtable(CTCPhysicsStandard *physics) {
  const uintptr_t vtable = *reinterpret_cast<uintptr_t *>(physics);
  for (uintptr_t known : physicsVtables)
    if (vtable == known)
      return vtable;
  return 0;
}

} // namespace

bool Read(CThing *thing, State &state) {
  CTCPhysicsStandard *physics = Physics(thing);
  if (!physics)
    return false;
  state.position = *physics->GetPosition();
  state.orientation = *physics->GetRHSet();
  return true;
}

bool CanWrite(CThing *thing) {
  CTCPhysicsStandard *physics = Physics(thing);
  return physics && VtablesMatch() && KnownVtable(physics);
}

bool Write(CThing *thing, const State &state) {
  CTCPhysicsStandard *physics = Physics(thing);
  if (!physics || !VtablesMatch())
    return false;
  const uintptr_t vtable = KnownVtable(physics);
  if (!vtable)
    return false;
  using SetPosition = void(__thiscall *)(CTCPhysicsStandard *, const CVector *);
  using SetRHSet = void(__thiscall *)(CTCPhysicsStandard *, const RHSet *);
  const uintptr_t *slots = reinterpret_cast<const uintptr_t *>(vtable);
  reinterpret_cast<SetRHSet>(slots[resetRHSet / 4])(physics, &state.orientation);
  reinterpret_cast<SetPosition>(slots[resetPosition / 4])(physics, &state.position);
  return true;
}

} // namespace ThingTransform
