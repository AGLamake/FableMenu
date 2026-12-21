#include "BuildGhost.h"
#include <memory>
#include "../fable/GameDefinitionManager.h"
#include "../fable/GameAccess.h"
#include "../fable/Pointer.h"
#include "../fable/ScriptInterface.h"
#include "../fable/Thing.h"
#include "../fable/World.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"

namespace BuildGhost {
namespace {

// a weak pointer: the preview may break or leave with its region
std::unique_ptr<CIntelligentPointer> ghost;
int ghostDef = 0;
bool ghostCreature = false;

// CThing::IsLevelPersistent reads the flags KeepOutOfSave changes
bool CodeMatches() {
  static const bool matches = Memory::MemEquals(0x4C82A0, {0x51, 0x56, 0x8B, 0xF1, 0x8A, 0x46, 0x38, 0x84});
  if (!matches)
    LogWarning("Building: thing code does not match this Fable.exe");
  return matches;
}

void KeepOutOfSave(CThing *thing) {
  unsigned char *bytes = reinterpret_cast<unsigned char *>(thing);
  bytes[0x38] |= 0x80; // never persistent
  bytes[0x92] &= ~0x30; // level and game persistent
}

CThing *Create(int def, bool creature, CVector position) {
  if (creature)
    return CreateCreature(def, &position, 0);
  // "NULL" is no script name, a named thing would always be saved
  return CreateThing(def, &position, 0, 0, 0, (char *)"NULL");
}

// A previewed creature must not walk off, fight or die
void Freeze(CThing *creature) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  CCharString brainName((char *)"BRAIN_NULL");
  const int index = defs ? defs->GetDefGlobalIndexFromName(&brainName) : 0;
  int brain = 0;
  if (index > 0)
    defs->GetOpinionPersonalitDef(index, &brain);
  if (brain)
    creature->SetNewBrain(brain);

  CWorld *world = Game::World();
  if (CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr)
    script->EntitySetAsKillable(creature, false);
}

int DefIndex(const std::string &name) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs || !CodeMatches())
    return 0;
  CCharString defName((char *)name.c_str());
  return defs->GetDefGlobalIndexFromName(&defName);
}

CThing *Spawn(int def, bool creature, const ThingTransform::State &state) {
  CThing *thing = Create(def, creature, state.position);
  if (thing) {
    // the flag also makes a creature ignore hits, so it can never die; a placed one is a real creature
    if (!creature)
      KeepOutOfSave(thing);
    ThingTransform::Write(thing, state);
  }
  return thing;
}

} // namespace

CThing *Throwaway(const std::string &name, bool creature, const CVector &position) {
  const int def = DefIndex(name);
  if (def <= 0)
    return nullptr;
  LogDebug("Preview of %s (%d)", name.c_str(), def);
  CThing *thing = Create(def, creature, position);
  if (!thing)
    return nullptr;
  KeepOutOfSave(thing);
  if (creature)
    Freeze(thing);
  return thing;
}

bool Start(const std::string &name, bool creature, const CVector &position) {
  Cancel();
  CThing *thing = Throwaway(name, creature, position);
  if (!thing)
    return false;
  ghost.reset(new CIntelligentPointer(thing));
  ghostDef = DefIndex(name);
  ghostCreature = creature;
  return true;
}

CThing *Thing() {
  CThing *thing = ghost ? **ghost : nullptr;
  return thing && thing->isThingAlive() ? thing : nullptr;
}

bool IsCreature() { return ghostCreature; }

void Cancel() {
  if (CThing *thing = ghost ? **ghost : nullptr)
    thing->Kill(false);
  ghost.reset();
}

CThing *Place(const ThingTransform::State &state) {
  if (!Thing())
    return nullptr;
  Cancel();
  CThing *thing = Spawn(ghostDef, ghostCreature, state);
  LogInfo("Placed thing %d at %.2f %.2f %.2f%s", ghostDef, state.position.X, state.position.Y,
          state.position.Z, thing ? "" : ": failed");
  return thing;
}

CThing *Spawn(const std::string &name, bool creature, const ThingTransform::State &state) {
  const int def = DefIndex(name);
  return def > 0 ? Spawn(def, creature, state) : nullptr;
}

void Forget() { ghost.reset(); }

} // namespace BuildGhost
