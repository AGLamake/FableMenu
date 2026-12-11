#include "HeroWeapons.h"

#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <atomic>

namespace HeroWeapons {

// Staffs are left out: the hero has no staff animations. Jack's own Sword of
// Aeons too: it has no CTCInventoryItem and creating it crashes the game; the
// hero's Sword of Aeons uses the same mesh.
const Weapon weapons[] = {
    {"OBJECT_SWORD_OF_AEONS", "Sword of Aeons", false},
    {"OBJECT_SWORD_OF_AEONS_GOOD_01", "Sword of Aeons (good)", false},
    {"OBJECT_RIVAL_HERO_THUNDER_SWORD", "Thunder's Sword", false},
    {"OBJECT_RIVAL_HERO_THUNDER_SWORD_V2", "Thunder's Sword (arena)", false},
    {"OBJECT_RIVAL_HERO_SCYTHE_WEAPON", "Scythe's Weapon", false},
    {"OBJECT_BRIAR_ROSE_SWORD", "Briar Rose's Sword", false},
    {"OBJECT_NOSTRO_SWORD_01", "Nostro's Sword", false},
    {"OBJECT_SUMMONER_SWORD_01", "Summoner's Sword", false},
    {"OBJECT_SWORD_OF_STRENGTH", "Sword of Strength", false},
    {"OBJECT_WARRIOR_SWORD", "Warrior's Sword", false},
    {"OBJECT_BANDITKING_SWORD_01", "Twinblade's Sword", false},
    {"OBJECT_BANDITKING_SWORD_02", "Twinblade's Sword 2", false},
    {"OBJECT_BANDITKING_HAMMER_01", "Twinblade's Hammer", false},
    {"OBJECT_BANDITKING_HAMMER_02", "Twinblade's Hammer 2", false},
    {"OBJECT_BANDIT_SWORD_LIEUTENANT_01", "Bandit Lieutenant's Sword", false},
    {"OBJECT_UNDEAD_SWORD_GENERAL_01", "Undead General's Sword", false},
    {"OBJECT_UNDEAD_SWORD_LIEUTENANT_01", "Undead Lieutenant's Sword", false},
    {"OBJECT_UNDEAD_AXE_LIEUTENANT_01", "Undead Lieutenant's Axe", false},
    {"OBJECT_UNDEAD_SWORD_ICE_HORDE_01", "Ice Horde Sword", false},
    {"OBJECT_MINION_WEAPON", "Minion's Sword", false},
    {"OBJECT_HOBBE_WEAPON_SPIKE", "Hobbe Spike", false},
    {"OBJECT_HOBBE_WEAPON_HAMMER", "Hobbe Hammer", false},
    {"OBJECT_HOBBE_WEAPON_AXE", "Hobbe Axe", false},
    {"OBJECT_HERO_STICK", "Stick", false},
    {"OBJECT_MINION_BOW", "Minion's Crossbow", true},
    {"OBJECT_FIRE_CROSSBOW", "Fire Crossbow", true},
    {"OBJECT_BANDIT_FIRE_CROSSBOW", "Bandit Fire Crossbow", true},
    {"OBJECT_NEW_GUARD_CROSSBOW_POWERFUL", "Guard Crossbow", true},
};
const int numWeapons = sizeof(weapons) / sizeof(weapons[0]);

namespace {

// CTCInventoryWeapons::SetThingAsActiveWeapon(def, menu entry)
constexpr uintptr_t setActiveWeapon = 0x5CB2B0;
// CTCInventoryBase::AddItem(def, count, ...), GetNumberOfItemsOfTypeInInventory(def)
constexpr uintptr_t addItem = 0x5BF32D;
constexpr uintptr_t itemCount = 0x5BDF08;
// CTCInventoryItem::GetCategory(def)
constexpr uintptr_t itemCategory = 0x5D97B0;
// active weapons of CTCInventoryWeapons in this build; the class is packed,
// SetThingAsActiveWeapon itself reads the ranged one at +0x141
constexpr int activeMelee = 0x134;
constexpr int activeRanged = 0x141;

std::atomic<int> wanted{-1};
std::atomic<int> requested{-1};
std::atomic<int> status{static_cast<int>(Status::Off)};

void SetStatus(Status value) { status.store(static_cast<int>(value)); }

bool CodeMatches() {
  return Memory::MemEquals(setActiveWeapon, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x14, 0x53, 0x56, 0x57, 0x8b, 0xf9}) &&
         Memory::MemEquals(addItem, {0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08, 0x56, 0x8b, 0xf1, 0x8b, 0xcb}) &&
         Memory::MemEquals(itemCount, {0x55, 0x8b, 0xec, 0x51, 0x51, 0x53, 0x56, 0x33, 0xf6, 0x39, 0x75, 0x08}) &&
         Memory::MemEquals(itemCategory, {0xe8, 0xfb, 0xfc, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x09});
}

CThing *ActiveWeapon(CTCInventoryBase *inventory, bool ranged) {
  auto *pointer = reinterpret_cast<unsigned char *>(inventory) + (ranged ? activeRanged : activeMelee);
  return CallMethodAndReturn<CThing *, 0xA01B50, void *>(pointer);
}

int DefIndex(CThing *thing) { return *reinterpret_cast<unsigned short *>(reinterpret_cast<char *>(thing) + 0x8c); }

Status Equip(CThing *hero, const Weapon &weapon) {
  CTCCarrying *carrying = (CTCCarrying *)hero->GetTC(TCI_CARRYING);
  auto *inventory = (CTCInventoryBase *)hero->GetTC(TCI_INVENTORY_WEAPONS);
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!carrying || !inventory || !defs)
    return Status::Failed;
  // the old weapon is killed, so not while it is in the hands
  if (carrying->IsCarryingWeapon(hero))
    return Status::Drawn;

  CCharString name(const_cast<char *>(weapon.object));
  const int id = defs->GetDefGlobalIndexFromName(&name);
  if (id <= 0) {
    LogWarning("Hero weapon %s not found", weapon.object);
    return Status::Failed;
  }
  if (CallMethodAndReturn<int, itemCount, CTCInventoryBase *, int>(inventory, id) <= 0) {
    const int category = FASTCallAndReturn<int, itemCategory, int>(id);
    if (category < 0 || !HasInventoryCategory(inventory, category) ||
        !CallMethodAndReturn<bool, addItem, CTCInventoryBase *, int, int, bool, bool, int, bool>(
            inventory, id, 1, false, false, -1, true)) {
      LogWarning("Hero weapon %s can't go into the inventory", weapon.object);
      return Status::Failed;
    }
  }
  CallMethod<setActiveWeapon, CTCInventoryBase *, int, void *>(inventory, id, nullptr);
  CThing *active = ActiveWeapon(inventory, weapon.ranged);
  if (!active || DefIndex(active) != id) {
    LogWarning("Hero weapon %s was not equipped", weapon.object);
    return Status::Failed;
  }
  LogInfo("Hero weapon %s equipped", weapon.object);
  return Status::Equipped;
}

} // namespace

CThing *Active(CThing *hero, bool ranged) {
  static const bool known = CodeMatches();
  auto *inventory = known && hero ? (CTCInventoryBase *)hero->GetTC(TCI_INVENTORY_WEAPONS) : nullptr;
  CThing *weapon = inventory ? ActiveWeapon(inventory, ranged) : nullptr;
  // one that is being removed is of no use
  return weapon && !(reinterpret_cast<unsigned char *>(weapon)[0x91] & 1) ? weapon : nullptr;
}

void Request(int weapon) {
  if (weapon < 0 || weapon >= numWeapons)
    return;
  requested.store(weapon);
  SetStatus(Status::Waiting);
  wanted.store(weapon);
}

int Requested() { return requested.load(); }
Status GetStatus() { return static_cast<Status>(status.load()); }

void Update(CWorld *wrld) {
  if (!wrld || wrld->isLoadSave() || wrld->isLoadRegion()) {
    if (wanted.exchange(-1) >= 0)
      SetStatus(Status::Failed);
    return;
  }
  const int weapon = wanted.load();
  if (weapon < 0)
    return;
  static const bool matches = CodeMatches();
  if (!matches) {
    wanted.store(-1);
    LogWarning("Weapon code does not match this Fable.exe, equipping NPC weapons is disabled");
    SetStatus(Status::Unavailable);
    return;
  }
  CThing *hero = Game::Hero();
  if (!hero || !hero->isThingAlive())
    return;
  const Status result = Equip(hero, weapons[weapon]);
  // with the weapon drawn the request waits until it is put away
  if (result == Status::Drawn) {
    SetStatus(result);
    return;
  }
  int done = weapon;
  if (wanted.compare_exchange_strong(done, -1))
    SetStatus(result);
}

} // namespace HeroWeapons
