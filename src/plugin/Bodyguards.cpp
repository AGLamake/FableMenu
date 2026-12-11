#include "Bodyguards.h"

#include "menu/MenuCommon.h"
#include "BodyguardBrain.h"
#include "../fable/GameAccess.h"
#include "../gui/log.h"
#include <map>

namespace Bodyguards {

namespace {

// CTCFollowed::IsFollower, CTCRegionFollower::IsRegionFollower
constexpr uintptr_t isFollower = 0x6D4D70;
constexpr uintptr_t isRegionFollower = 0x6AEB60;
// CTCEnemy::RemoveAllyThing
constexpr uintptr_t removeAlly = 0x76C850;
// CThing::SetAsGameStatePersisted, IsUnderScriptSupervision
constexpr uintptr_t setPersisted = 0x4C7880;
constexpr uintptr_t hasScript = 0x4C7E90;
// CCharString::operator=
constexpr uintptr_t assignString = 0x99EFB0;
// the call of IsChild in CTCRegionFollower::IsCreatureFollowingHeroAcrossRegions
constexpr uintptr_t childStaysCall = 0x6AEEAB;

// CThing
constexpr int thingType = 0x10;
constexpr int thingUid = 0x18;
constexpr int thingDead = 0x91;
constexpr int thingPersisted = 0x92;
// CThingAICreature: the definition, "goes through teleporters with the hero",
// and the brain the game keeps in the save instead of the definition's own
constexpr int creatureDef = 0xE0;
constexpr int creatureTeleports = 0x15C;
constexpr int creatureBrainName = 0x190;
// CThingCreatureDef
constexpr int defBrain = 0xE8;

constexpr unsigned char aiCreature = 1;
constexpr unsigned char persistedBit = 0x20;
constexpr unsigned char teleportsBit = 0x40;

// what the creature was before, until the game is closed
struct Original {
  std::string brain;
  std::string savedBrain;
  bool persisted;
  bool teleports;
};
std::map<unsigned __int64, Original> originals;

template <typename T> T &Field(CThing *thing, int offset) {
  return *reinterpret_cast<T *>(reinterpret_cast<char *>(thing) + offset);
}

bool CodeMatches() {
  static const bool matches =
      Memory::MemEquals(isFollower, {0x53, 0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x47, 0x0c}) &&
      Memory::MemEquals(isRegionFollower, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x85, 0xdb, 0x56}) &&
      Memory::MemEquals(removeAlly, {0x83, 0xec, 0x08, 0x56, 0x8b, 0xf1, 0x8d, 0x4c, 0x24, 0x04}) &&
      Memory::MemEquals(setPersisted, {0x8a, 0x44, 0x24, 0x04, 0x8a, 0x91, 0x92}) &&
      Memory::MemEquals(hasScript, {0x83, 0xec, 0x14, 0xa1, 0xfc, 0x89, 0x3b, 0x01}) &&
      Memory::MemEquals(assignString, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1});
  return matches;
}

template <typename T> T *Component(CThing *thing, ETCInterfaceType type) {
  return thing && thing->HasTC(type) ? reinterpret_cast<T *>(thing->GetTC(type)) : nullptr;
}

bool InCompany(CTCFollowed *company, CThing *thing) {
  return CallMethodAndReturn<bool, isFollower, CTCFollowed *, CThing *>(company, thing);
}

std::string SavedBrain(CThing *creature) {
  const char *name = Field<CCharString>(creature, creatureBrainName).GetStringData();
  return name ? name : "";
}

void SetSavedBrain(CThing *creature, const std::string &brain) {
  CCharString name((char *)brain.c_str());
  CallMethod<assignString, CCharString *, CCharString *>(&Field<CCharString>(creature, creatureBrainName), &name);
}

void SetTeleports(CThing *creature, bool teleports) {
  auto &flags = Field<unsigned char>(creature, creatureTeleports);
  flags = teleports ? flags | teleportsBit : flags & ~teleportsBit;
}

// the one its kind has
void SetOwnBrain(CThing *creature) {
  auto *def = Field<unsigned char *>(creature, creatureDef);
  const int index = def ? *reinterpret_cast<int *>(def + defBrain) : 0;
  int brain = 0;
  if (HasDefIndex(index))
    CGameDefinitionManager::GetDefinitionManager()->GetOpinionPersonalitDef(index, &brain);
  if (brain)
    creature->SetNewBrain(brain);
}

void MakeAlly(CThing *creature, CThing *hero) {
  if (!creature->HasTC(TCI_ENEMY)) {
    CCharString name((char *)"CTCEnemy");
    creature->AddTC(&name, 0, 0);
  }
  if (auto *enemy = Component<CTCEnemy>(creature, TCI_ENEMY)) {
    enemy->RemoveEnemyThing(hero);
    // it would be in the list twice
    CallMethod<removeAlly, CTCEnemy *, CThing *>(enemy, hero);
    enemy->AddAlly(hero);
  }
  if (auto *enemy = Component<CTCEnemy>(hero, TCI_ENEMY))
    enemy->RemoveEnemyThing(creature);
}

// the game leaves children behind when the hero goes to another region
bool __fastcall ChildStays(CThing *creature) {
  return creature->IsChild() && !BodyguardBrain::Is(SavedBrain(creature).c_str());
}

void LetChildrenTravel() {
  static bool done = false;
  if (done)
    return;
  done = true;
  if (Memory::MemEquals(childStaysCall, {0xe8, 0xc0, 0x30, 0xfb, 0xff}))
    Memory::VP::InjectHook(childStaysCall, &ChildStays);
  else
    LogWarning("Children can't follow the hero to other regions: the game code is different");
}

void RestoreBrains(CThing *hero) {
  auto *company = Component<CTCFollowed>(hero, TCI_FOLLOWED);
  if (!company)
    return;
  for (CThing *creature : company->GetFollowers()) {
    if (!Can(creature))
      continue;
    const std::string brain = SavedBrain(creature);
    if (!BodyguardBrain::Is(brain.c_str()))
      continue;
    if (CreatureBrain(creature) != brain)
      SetBrain(creature, brain.c_str());
    MakeAlly(creature, hero);
    SetTeleports(creature, true);
  }
}

} // namespace

bool Can(CThing *thing) {
  return thing && CodeMatches() && Field<unsigned char>(thing, thingType) == aiCreature &&
         !(Field<unsigned char>(thing, thingDead) & 1);
}

bool Is(CThing *thing) {
  auto *company = CodeMatches() ? Component<CTCFollowed>(Game::Hero(), TCI_FOLLOWED) : nullptr;
  if (!company || !Can(thing))
    return false;
  return InCompany(company, thing) || BodyguardBrain::Is(SavedBrain(thing).c_str());
}

bool HasScript(CThing *thing) {
  return thing && CodeMatches() && CallMethodAndReturn<bool, hasScript, CThing *>(thing);
}

bool Add(CThing *creature) {
  CThing *hero = Game::Hero();
  auto *company = Component<CTCFollowed>(hero, TCI_FOLLOWED);
  auto *region = Component<CTCRegionFollower>(hero, TCI_REGION_FOLLOWER);
  if (!company || !region || !Can(creature)) {
    LogWarning("The creature can't be a bodyguard");
    return false;
  }

  const std::string own = CreatureBrain(creature);
  originals[Field<unsigned __int64>(creature, thingUid)] = {
      own, SavedBrain(creature), (Field<unsigned char>(creature, thingPersisted) & persistedBit) != 0,
      (Field<unsigned char>(creature, creatureTeleports) & teleportsBit) != 0};

  MakeAlly(creature, hero);
  // not as an AI follower: the game drops those that have no opinion of the hero or a bad one
  if (!InCompany(company, creature))
    company->AddFollower(creature, false);
  if (!CallMethodAndReturn<bool, isRegionFollower, CTCRegionFollower *, CThing *>(region, creature))
    region->AddFollower(creature);
  CallMethod<setPersisted, CThing *, bool>(creature, true);
  SetTeleports(creature, true);

  creature->ClearQueuedActions();
  creature->FinishCurrentAction();
  const char *brain = BodyguardBrain::Pick(own.c_str(), creature->GetCreatureType() != NOT_HUMAN,
                                           creature->HasTC(TCI_TARGETING));
  if (brain && SetBrain(creature, brain))
    SetSavedBrain(creature, brain);
  LogInfo("Bodyguard: %s instead of %s", brain ? brain : "own brain", own.c_str());
  return true;
}

void Dismiss(CThing *creature) {
  CThing *hero = Game::Hero();
  auto *company = Component<CTCFollowed>(hero, TCI_FOLLOWED);
  if (!company || !Is(creature))
    return;
  if (InCompany(company, creature))
    company->RemoveFollower(creature);
  if (auto *region = Component<CTCRegionFollower>(hero, TCI_REGION_FOLLOWER))
    region->RemoveFollower(creature);
  if (auto *enemy = Component<CTCEnemy>(creature, TCI_ENEMY))
    CallMethod<removeAlly, CTCEnemy *, CThing *>(enemy, hero);

  creature->ClearQueuedActions();
  creature->FinishCurrentAction();
  const auto found = originals.find(Field<unsigned __int64>(creature, thingUid));
  if (found != originals.end()) {
    const Original &original = found->second;
    SetSavedBrain(creature, original.savedBrain);
    SetTeleports(creature, original.teleports);
    CallMethod<setPersisted, CThing *, bool>(creature, original.persisted);
    if (original.brain.empty() || !SetBrain(creature, original.brain.c_str()))
      SetOwnBrain(creature);
    originals.erase(found);
  } else if (BodyguardBrain::Is(SavedBrain(creature).c_str())) {
    // made one before the game was loaded
    SetSavedBrain(creature, "");
    SetTeleports(creature, false);
    SetOwnBrain(creature);
  }
  LogInfo("Bodyguard dismissed");
}

void Update(CWorld *wrld) {
  static bool pending = true;
  if (!wrld || wrld->isLoadSave() || wrld->isLoadRegion()) {
    pending = true;
    return;
  }
  CThing *hero = Game::Hero();
  if (!pending || !hero || !CodeMatches())
    return;
  pending = false;
  LetChildrenTravel();
  RestoreBrains(hero);
}

} // namespace Bodyguards
