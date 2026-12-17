#include "GhostCreatures.h"

#include "BodyguardBrain.h"
#include "menu/MenuCommon.h"
#include "../fable/GameAccess.h"
#include "../fable/Pointer.h"
#include "../gui/log.h"
#include <atomic>

namespace GhostCreatures {
namespace {

// where CTCGhostSword::AddSword calls CThingAICreature::Create
constexpr uintptr_t createCall = 0x7C58E9;
using CreateFn = CThing *(__fastcall *)(int def, const CVector *position, int player, void *init);
const CreateFn create = reinterpret_cast<CreateFn>(0x833800);
// CTCPhysicsNavigator::SetAsAbleToMoveThroughSolidObjects
constexpr uintptr_t throughSolid = 0x6CB9D0;
constexpr ETCInterfaceType navigator = (ETCInterfaceType)7;

// the swords of CTCGhostSword, from begin to end
constexpr int swords = 0x10;

// what the Summon spell of the game makes of these
const struct {
  const char *def;
  const char *brain;
} brains[] = {
    {"CREATURE_BALVERINE_01", "BRAIN_SUMMONED_BALVERINE"},
    {"CREATURE_NW_BALVERINE_01", "BRAIN_SUMMONED_BALVERINE"},
    {"CREATURE_BANDIT_GRUNT_LEVEL2", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_BANDIT_GRUNT_LEVEL3", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_BANDIT_ARCHER_LEVEL3", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_BANDIT_LEADER_LEVEL3", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_ASSASSIN", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_HOBBE_GRUNT", "BRAIN_SUMMONNED_HOBBE_GRUNT"},
    {"CREATURE_HOBBE_SPELLCASTER", "BRAIN_SUMMONNED_HOBBE_GRUNT"},
    {"CREATURE_HOBBE_LIEUTENANT", "BRAIN_SUMMONNED_HOBBE_LIEUTENANT"},
    {"CREATURE_OK_UNDEAD_SOLDIER_SWORD", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_OK_UNDEAD_SOLDIER_AXE", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_OK_UNDEAD_LIEUTENANT", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_OK_UNDEAD_GENERAL_MINUS_SUMMONING", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_SCREAMER_01", "BRAIN_SUMMONNED_SCREAMER"},
    {"CREATURE_MINION_WARDOG", "BRAIN_SUMMONNED_MINION"},
    {"CREATURE_MINION_DREADWINGS", "BRAIN_SUMMONNED_MINION"},
    {"CREATURE_STAG_BEETLE", "BRAIN_SUMMONNED_BEETLE"},
    {"CREATURE_SCORPION_BLACK", "BRAIN_SUMMONNED_SCORPION"},
};

std::atomic<int> chosen{0};
// during a Call
int wanted = 0;

CThing *__fastcall CreateSword(int def, const CVector *position, int player, void *init) {
  CThing *thing = wanted ? create(wanted, position, player, init) : nullptr;
  if (!thing)
    return create(def, position, player, init);
  // AddSword does not check that it is there
  if (!thing->HasTC(TCI_ENEMY)) {
    CCharString enemy((char *)"CTCEnemy");
    thing->AddTC(&enemy, 0, 0);
  }
  return thing;
}

const char *BrainFor(CThing *thing, int def) {
  for (const auto &entry : brains)
    if (DefIndex(entry.def) == def)
      return entry.brain;
  // beasts and monsters fight anyway
  if (thing->GetCreatureType() == NOT_HUMAN)
    return nullptr;
  // people mind their own business otherwise
  return thing->HasTC(TCI_TARGETING) ? BodyguardBrain::human : BodyguardBrain::peaceful;
}

void SetUp(CThing *thing, int def) {
  // the swords fly through walls
  if (thing->HasTC(navigator))
    CallMethod<throughSolid, CTCBase *, int>(thing->GetTC(navigator), 0);
  // the Summon spell does this and the brain as well
  if (thing->HasTC(TCI_DECAPITATION))
    thing->RemoveTC(TCI_DECAPITATION);
  if (const char *brain = BrainFor(thing, def))
    SetBrain(thing, brain);
}

} // namespace

void Choose(int def) { chosen = def > 0 ? def : 0; }
int Chosen() { return chosen; }

void Load() {
  CIniReader user((char *)MOD_USER_INI);
  const std::string name = user.ReadString("Abilities", "sGhostCreature", "");
  if (name.empty())
    return;
  const auto entry = findValue(crt_dir, name);
  if (!isPairEmpty(entry) && entry.second.crash != "1")
    Choose(DefIndex(name.c_str()));
}

void Save() {
  CIniReader user((char *)MOD_USER_INI);
  const Translation *entry = chosen ? getById(crt_dir, chosen) : nullptr;
  user.WriteString("Abilities", "sGhostCreature", entry ? entry->original.c_str() : "");
}

bool Install() {
  static const bool installed =
      Memory::MemEquals(createCall, {0xe8, 0x12, 0xdf, 0x06, 0x00}) &&
      Memory::MemEquals(throughSolid, {0x53, 0x8a, 0x5c, 0x24, 0x08, 0x56, 0x8b, 0xf1, 0x3a, 0x5e, 0x55}) &&
      Memory::VP::InjectHook(createCall, &CreateSword);
  return installed;
}

Call::Call(unsigned char *ghostSword) : sword(ghostSword) {
  // an enemy may know the spell as well
  CThing *caster = *reinterpret_cast<CThing **>(ghostSword + 4);
  const int def = chosen;
  if (!def || !caster || caster != Game::Hero() || !HasDefIndex(def) || !Install())
    return;
  active = true;
  before = Count();
  wanted = def;
}

Call::~Call() {
  if (!active)
    return;
  const int def = wanted;
  wanted = 0;
  auto *made = *reinterpret_cast<CIntelligentPointer **>(sword + swords);
  for (int i = before, count = Count(); i < count; ++i) {
    CThing *thing = *made[i];
    // a sword is there if the creature could not be made
    if (thing && thing->GetDefIndex() == def)
      SetUp(thing, def);
  }
}

int Call::Count() const {
  auto **list = reinterpret_cast<CIntelligentPointer **>(sword + swords);
  return list[0] ? (int)(list[1] - list[0]) : 0;
}

} // namespace GhostCreatures
