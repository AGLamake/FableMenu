#include "ThingTransform.h"
#include "../fable/Thing.h"
#include "../fable/ThingComponents/PhysicsBase.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include "../fable/WorldMap.h"
#include "../core.h"
#include "menu/MenuCommon.h"

namespace ThingTransform {
namespace {

struct Kind {
  uintptr_t vtable;
  uintptr_t resetPosition;
  uintptr_t resetRHSet;
  bool turns;
};
// CTCPhysicsStandard, Controlled, Navigator, Light and RigidBody; the last
// two keep no orientation of their own
constexpr Kind kinds[] = {{0x1265F84, 0x6B01D0, 0x723980, true},
                          {0x126616C, 0x6B01D0, 0x723980, true},
                          {0x1266314, 0x726700, 0x723980, true},
                          {0x1265DFC, 0x723320, 0x6B1070, false},
                          {0x126996C, 0x6B01D0, 0x6B1070, false}};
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
    bool ok = true;
    for (const Kind &kind : kinds)
      ok = ok && SlotIs(kind.vtable, resetPosition, kind.resetPosition) &&
           SlotIs(kind.vtable, resetRHSet, kind.resetRHSet);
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

const Kind *KnownKind(CTCPhysicsStandard *physics) {
  if (!physics)
    return nullptr;
  const uintptr_t vtable = *reinterpret_cast<uintptr_t *>(physics);
  for (const Kind &kind : kinds)
    if (vtable == kind.vtable)
      return &kind;
  return nullptr;
}

} // namespace

bool Read(CThing *thing, State &state) {
  CTCPhysicsStandard *physics = Physics(thing);
  if (!physics)
    return false;
  state.position = *physics->GetPosition();
  const Kind *kind = KnownKind(physics);
  if (kind && kind->turns) {
    state.orientation = *physics->GetRHSet();
  } else {
    state.orientation.Forward = CVector(0, 1, 0);
    state.orientation.Up = CVector(0, 0, 1);
  }
  return true;
}

bool CanWrite(CThing *thing) {
  CTCPhysicsStandard *physics = Physics(thing);
  return VtablesMatch() && KnownKind(physics);
}

bool CanRotate(CThing *thing) {
  const Kind *kind = KnownKind(Physics(thing));
  return kind && kind->turns;
}

bool Write(CThing *thing, const State &state) {
  CTCPhysicsStandard *physics = Physics(thing);
  const Kind *kind = KnownKind(physics);
  if (!kind || !VtablesMatch() || !Valid(state.position) || (kind->turns && !Valid(state)))
    return false;
  using SetPosition = void(__thiscall *)(CTCPhysicsStandard *, const CVector *);
  using SetRHSet = void(__thiscall *)(CTCPhysicsStandard *, const RHSet *);
  const uintptr_t *slots = reinterpret_cast<const uintptr_t *>(kind->vtable);
  if (kind->turns)
    reinterpret_cast<SetRHSet>(slots[resetRHSet / 4])(physics, &state.orientation);
  reinterpret_cast<SetPosition>(slots[resetPosition / 4])(physics, &state.position);
  return true;
}

bool Turn(CThing *thing, const CVector &facing) {
  CTCPhysicsStandard *physics = Physics(thing);
  const Kind *kind = KnownKind(physics);
  if (!kind || !kind->turns || !VtablesMatch() || !Valid(facing))
    return false;
  RHSet orientation = *physics->GetRHSet();
  orientation.Forward = facing;
  orientation.Up = CVector(0, 0, 1);
  using SetRHSet = void(__thiscall *)(CTCPhysicsStandard *, const RHSet *);
  const uintptr_t *slots = reinterpret_cast<const uintptr_t *>(kind->vtable);
  reinterpret_cast<SetRHSet>(slots[resetRHSet / 4])(physics, &orientation);
  return true;
}

namespace {

// 0 where there is no map or this Fable.exe differs
int MapAt(CWorldMap *&map, const CVector &position) {
  // GetMapNumberAt checks the bounds and gives 0 outside every map
  static const bool matches = Memory::MemEquals(0x4FC0C0, {0x53, 0x8B, 0x5C, 0x24, 0x08, 0x56}) &&
                              Memory::MemEquals(0x4FC050, {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x49, 0x20});
  map = matches ? CThing::GetWorldMap() : nullptr;
  return map ? map->GetMapNumberAt(&position) : 0;
}

} // namespace

bool OnAnyMap(const CVector &position) {
  CWorldMap *map = nullptr;
  return MapAt(map, position) > 0;
}

bool MapLoadedAt(const CVector &position) {
  CWorldMap *map = nullptr;
  const int number = MapAt(map, position);
  return number > 0 && map->IsMapLoaded(number);
}

// the game's own move of the hero, it loads the region the point is in
static bool SendHero(CThing *hero, const CVector &position) {
  static const bool matches = Memory::MemEquals(0x89B780, {0x83, 0xec, 0x40, 0xa1, 0xa8, 0xc8, 0x39, 0x01});
  CWorld *world = Game::World();
  // forced region loading breaks the game's teleports
  if (!matches || !OnAnyMap(position) || GetMenu().m_bForceLoadRegion || !world || world->isLoadRegion() || world->isLoadSave())
    return false;
  CGameScriptInterface *script = world->GetScriptInterface();
  if (!script || script->IsInCutscene() || script->IsCameraInScriptedMode())
    return false;
  CBulletTimeManager *bulletTime = world->GetBulletTime();
  if (FableMenu::ms_bSlowmotion && bulletTime)
    bulletTime->m_bActive = 0;
  CVector to = position;
  script->EntityTeleportToPosition(hero, &to, 0.0f);
  return true;
}

bool MoveTo(CThing *thing, const CVector &position) {
  State state;
  if (!thing || !Read(thing, state))
    return false;
  // other things can't go where the map is not loaded
  if (!MapLoadedAt(position))
    return thing == Game::Hero() && SendHero(thing, position);
  state.position = position;
  return Write(thing, state);
}

bool Bounds(CThing *thing, CVector &center, float &radius) {
  CTCPhysicsStandard *physics = Physics(thing);
  if (!KnownKind(physics) || !VtablesMatch())
    return false;
  CallMethod<0x6AF640, CTCPhysicsStandard *, CVector *, float *>(physics, &center, &radius);
  return true;
}

void LogPhysics(CThing *thing) {
  CTCPhysicsStandard *physics = Physics(thing);
  LogDebug("Picked thing physics %08X",
           physics ? *reinterpret_cast<unsigned int *>(physics) : 0);
}

} // namespace ThingTransform
