#include "GhostCreatures.h"

#include "menu/MenuCommon.h"
#include "../fable/GameAccess.h"
#include "../fable/Pointer.h"
#include "../gui/log.h"
#include <atomic>

namespace GhostCreatures {

// Only those the Summon spell of the game can call too
const Creature creatures[] = {
    {"CREATURE_BALVERINE_01", "summon_balverine", "Balverine", "BRAIN_SUMMONED_BALVERINE"},
    {"CREATURE_NW_BALVERINE_01", "summon_balverine_frost", "Frost balverine", "BRAIN_SUMMONED_BALVERINE"},
    {"CREATURE_BANDIT_GRUNT_LEVEL2", "summon_bandit", "Bandit", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_BANDIT_GRUNT_LEVEL3", "summon_bandit_big", "Big bandit", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_BANDIT_ARCHER_LEVEL3", "summon_bandit_archer", "Bandit archer", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_BANDIT_LEADER_LEVEL3", "summon_bandit_leader", "Bandit leader", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_ASSASSIN", "summon_assassin", "Assassin", "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE"},
    {"CREATURE_HOBBE_GRUNT", "summon_hobbe", "Hobbe", "BRAIN_SUMMONNED_HOBBE_GRUNT"},
    {"CREATURE_HOBBE_SPELLCASTER", "summon_hobbe_spellcaster", "Hobbe spellcaster", "BRAIN_SUMMONNED_HOBBE_GRUNT"},
    {"CREATURE_HOBBE_LIEUTENANT", "summon_hobbe_lieutenant", "Hobbe lieutenant", "BRAIN_SUMMONNED_HOBBE_LIEUTENANT"},
    {"CREATURE_OK_UNDEAD_SOLDIER_SWORD", "summon_undead_sword", "Undead with a sword", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_OK_UNDEAD_SOLDIER_AXE", "summon_undead_axe", "Undead with an axe", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_OK_UNDEAD_LIEUTENANT", "summon_undead_lieutenant", "Undead lieutenant", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_OK_UNDEAD_GENERAL_MINUS_SUMMONING", "summon_undead_general", "Undead general", "BRAIN_SUMMONNED_UNDEAD"},
    {"CREATURE_SCREAMER_01", "summon_screamer", "Screamer", "BRAIN_SUMMONNED_SCREAMER"},
    {"CREATURE_MINION_WARDOG", "summon_minion", "Minion", "BRAIN_SUMMONNED_MINION"},
    {"CREATURE_MINION_DREADWINGS", "summon_minion_dreadwing", "Dreadwing minion", "BRAIN_SUMMONNED_MINION"},
    {"CREATURE_STAG_BEETLE", "summon_beetle", "Beetle", "BRAIN_SUMMONNED_BEETLE"},
    {"CREATURE_SCORPION_BLACK", "summon_scorpion", "Scorpion", "BRAIN_SUMMONNED_SCORPION"},
    {"CREATURE_EARTH_TROLL", "summon_troll_earth", "Earth troll", nullptr},
    {"CREATURE_ROCK_TROLL", "summon_troll_rock", "Rock troll", nullptr},
    {"CREATURE_ICE_TROLL", "summon_troll_ice", "Ice troll", nullptr},
};
const int numCreatures = sizeof(creatures) / sizeof(creatures[0]);

namespace {

// push "GHOSTLY_SWORD" in CTCGhostSword::AddSword
constexpr uintptr_t pushName = 0x7C583B;
constexpr uintptr_t swordName = 0x125D2A4;
// CTCPhysicsNavigator::SetAsAbleToMoveThroughSolidObjects
constexpr uintptr_t throughSolid = 0x6CB9D0;
constexpr ETCInterfaceType navigator = (ETCInterfaceType)7;

// the swords of CTCGhostSword, from begin to end
constexpr int swords = 0x10;

std::atomic<int> chosen{-1};

void SetName(uintptr_t name) { Memory::VP::Patch<uintptr_t>(pushName + 1, name); }

// The spell lets its swords fly through walls
void SetUp(CThing *thing, const Creature &creature) {
  if (thing->HasTC(navigator))
    CallMethod<throughSolid, CTCBase *, int>(thing->GetTC(navigator), 0);
  // the Summon spell does this and the brain as well
  if (thing->HasTC(TCI_DECAPITATION))
    thing->RemoveTC(TCI_DECAPITATION);
  if (creature.brain)
    SetBrain(thing, creature.brain);
}

} // namespace

void Choose(int creature) { chosen = creature >= 0 && creature < numCreatures ? creature : -1; }
int Chosen() { return chosen; }

void Load() {
  CIniReader user((char *)MOD_USER_INI);
  const std::string name = user.ReadString("Abilities", "sGhostCreature", "");
  for (int i = 0; i < numCreatures; ++i)
    if (name == creatures[i].def)
      Choose(i);
}

void Save() {
  CIniReader user((char *)MOD_USER_INI);
  const int creature = chosen;
  user.WriteString("Abilities", "sGhostCreature", creature < 0 ? "" : creatures[creature].def);
}

bool Available() {
  static const bool matches =
      Memory::MemEquals(pushName, {0x68, 0xa4, 0xd2, 0x25, 0x01, 0x8d, 0x4c, 0x24, 0x18, 0xe8}) &&
      Memory::MemEquals(throughSolid, {0x53, 0x8a, 0x5c, 0x24, 0x08, 0x56, 0x8b, 0xf1, 0x3a, 0x5e, 0x55});
  return matches;
}

Call::Call(unsigned char *ghostSword) : sword(ghostSword) {
  // an enemy may know the spell as well
  CThing *caster = *reinterpret_cast<CThing **>(ghostSword + 4);
  const int wanted = chosen;
  if (wanted < 0 || !caster || caster != Game::Hero() || !Available() || DefIndex(creatures[wanted].def) <= 0)
    return;
  creature = wanted;
  before = Count();
  SetName(reinterpret_cast<uintptr_t>(creatures[creature].def));
}

Call::~Call() {
  if (creature < 0)
    return;
  SetName(swordName);
  auto *made = *reinterpret_cast<CIntelligentPointer **>(sword + swords);
  for (int i = before, count = Count(); i < count; ++i)
    if (CThing *thing = *made[i])
      SetUp(thing, creatures[creature]);
}

int Call::Count() const {
  auto **list = reinterpret_cast<CIntelligentPointer **>(sword + swords);
  return list[0] ? (int)(list[1] - list[0]) : 0;
}

} // namespace GhostCreatures
