#include "menu/MenuCommon.h"
#include "ItemLimits.h"

std::atomic<int> givePotionState{0};
std::atomic<int> givePotionGroups{0};
std::atomic<int> givePotionCount{1};
std::atomic<int> giveItemResults[IM_ARRAYSIZE(giveItems)]{};
std::atomic<bool> giveItemCancel{false};
std::atomic<CThing *> givePotionHero{nullptr};

static const char *giveAbilityNames[] = {
    "OBJECT_ABILITY_FORCE_PUSH_DUMMY",
    "OBJECT_ABILITY_TIME_SPELL_DUMMY",
    "OBJECT_ABILITY_ENFLAME_SPELL_DUMMY",
    "OBJECT_ABILITY_PHYSICAL_SHIELD_SPELL_DUMMY",
    "OBJECT_ABILITY_TURNCOAT_SPELL_DUMMY",
    "OBJECT_ABILITY_DRAIN_LIFE_SPELL_DUMMY",
    "OBJECT_ABILITY_RAISE_DEAD_SPELL_DUMMY",
    "OBJECT_ABILITY_BERSERK_DUMMY",
    "OBJECT_ABILITY_DOUBLE_STRIKE_DUMMY",
    "OBJECT_ABILITY_SUMMON_SPELL_DUMMY",
    "OBJECT_ABILITY_LIGHTNING_SPELL_DUMMY",
    "OBJECT_ABILITY_BATTLE_CHARGE_DUMMY",
    "OBJECT_ABILITY_ASSASSIN_RUSH_DUMMY",
    "OBJECT_ABILITY_HEAL_LIFE_SPELL_DUMMY",
    "OBJECT_ABILITY_GHOST_SWORD_SPELL_DUMMY",
    "OBJECT_ABILITY_FIREBALL_SPELL_DUMMY",
    "OBJECT_ABILITY_MULTI_ARROW_DUMMY",
    "OBJECT_ABILITY_DIVINE_WRATH_SPELL_DUMMY",
    "OBJECT_ABILITY_UNHOLY_POWER_SPELL_DUMMY",
};

bool MatchesGiveGroup(int index, int group) {
  if (group >= giveKindGroupBase) return giveItems[index].kind == group - giveKindGroupBase;
  if (group >= giveSuitGroupBase) return IsGiveSuitPart(group - giveSuitGroupBase, giveItems[index].name);
  if (group == 25) return giveItems[index].group != giveTrophyGroup;
  return giveItems[index].group == group;
}

// A category with no definition holds 0, -1 or a stale pointer where the definition goes, and the game
// counts a reference in it (+4) and reads a flag (+0x4c)
static bool WritableAt(const void *address) {
  MEMORY_BASIC_INFORMATION info;
  if (!VirtualQuery(address, &info, sizeof(info)) || info.State != MEM_COMMIT || (info.Protect & PAGE_GUARD))
    return false;
  return (info.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

static bool UsableDefinition(unsigned char *definition) {
  return reinterpret_cast<uintptr_t>(definition) >= 0x10000 && WritableAt(definition + 4) &&
         WritableAt(definition + 0x4c);
}

bool HasInventoryCategory(CTCInventoryBase *inventory, int category) {
  __try {
    auto *base = reinterpret_cast<unsigned char *>(inventory);
    auto *first = *reinterpret_cast<unsigned char **>(base + 0x20);
    auto *last = *reinterpret_cast<unsigned char **>(base + 0x24);
    uintptr_t begin = reinterpret_cast<uintptr_t>(first);
    uintptr_t end = reinterpret_cast<uintptr_t>(last);
    if (!begin || end < begin || end - begin > 256u * 0x2cu || (end - begin) % 0x2c)
      return false;
    for (uintptr_t cursor = begin; cursor < end; cursor += 0x2c) {
      if (*reinterpret_cast<int *>(cursor + 0x1c) != category) continue;
      return UsableDefinition(*reinterpret_cast<unsigned char **>(cursor + 0x14));
    }
    return false;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return false;
}

static bool IsGiving() {
  const int state = givePotionState.load();
  return state == 1 || state == 2;
}

// the game functions called below, each is compared with the expected code first
static bool CountCodeMatches() {
  return Memory::MemEquals(0x5BDF08, {0x55, 0x8b, 0xec, 0x51, 0x51, 0x53, 0x56, 0x33, 0xf6, 0x39, 0x75, 0x08});
}

static bool AddCodeMatches() {
  return Memory::MemEquals(0x5BF32D, {0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08, 0x56, 0x8b, 0xf1, 0x8b, 0xcb});
}

static bool CategoryCodeMatches() {
  return Memory::MemEquals(0x5D97B0, {0xe8, 0xfb, 0xfc, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x09});
}

static bool SpecialCodeMatches() {
  return Memory::MemEquals(0x5D98F0, {0x51, 0xe8, 0xba, 0xfb, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x32});
}

static int ItemCategory(int id) { return FASTCallAndReturn<int, 0x5D97B0, int>(id); }

static int CountItems(CTCInventoryBase *inventory, int id) {
  return CallMethodAndReturn<int, 0x5BDF08, CTCInventoryBase *, int>(inventory, id);
}

static bool AddItem(CTCInventoryBase *inventory, int id) {
  return CallMethodAndReturn<bool, 0x5BF32D, CTCInventoryBase *, int, int, bool, bool, int, bool>(
      inventory, id, 1, false, false, -1, true);
}

// hair and beard styles are unlocked by their cards
static bool GiveStyle(CThing *hero, CGameDefinitionManager *defs, const char *model) {
  auto *inventory = (CTCInventoryBase *)hero->GetTC(TCI_INVENTORY);
  for (const auto &style : giveStyleCards) {
    if (strcmp(model, style.model) != 0) continue;
    if (!inventory || !CountCodeMatches()) return false;
    CCharString card(const_cast<char *>(style.card));
    const int id = defs->GetDefGlobalIndexFromName(&card);
    if (id <= 0) return false;
    if (CountItems(inventory, id) > 0) return true;
    if (!AddCodeMatches() || !CategoryCodeMatches()) return false;
    const int category = ItemCategory(id);
    return category >= 0 && HasInventoryCategory(inventory, category) && AddItem(inventory, id);
  }
  return false;
}

static bool GiveAbility(CThing *hero, const char *itemName) {
  for (int i = 0; i < IM_ARRAYSIZE(giveAbilityNames); ++i) {
    if (strcmp(itemName, giveAbilityNames[i]) == 0) {
      hero->LearnAbility(static_cast<EHeroAbility>(i + 1), true, -1, true);
      return true;
    }
  }
  return false;
}

static bool GiveExpression(CThing *hero, const char *itemName) {
  for (const char *expression : expressionNames) {
    std::string definition = std::string("OBJECT_") + expression + "_DUMMY";
    if (definition == itemName) {
      CCharString name(const_cast<char *>(expression));
      hero->LearnExpression(&name, -1, true);
      return true;
    }
  }
  return false;
}

// groups 29-31: styles, abilities and expressions are not added as items
static int GiveSpecialItem(CThing *hero, CGameDefinitionManager *defs, const GiveItemSpec &item) {
  bool learned = false;
  bool styleAvailable = false;
  if (item.group == 29)
    styleAvailable = GiveStyle(hero, defs, item.name);
  else if (item.group == 30)
    learned = GiveAbility(hero, item.name);
  else
    learned = GiveExpression(hero, item.name);
  LogInfo("Giving item %s: %s", item.name,
          styleAvailable ? "style card available" : learned ? "learning requested" : "not tested: special definition");
  return styleAvailable ? 9 : learned ? 8 : 5;
}

static ETCInterfaceType InventoryOfGroup(int group) {
  switch (group) {
  case 2: case 3: case 11: case 12: case 16: case 17: case 18: case 21: case 22: case 28:
    return TCI_INVENTORY_WEAPONS;
  case 4: case 5: case 6: case 7: case 8: case 13:
    return TCI_INVENTORY_CLOTHING;
  }
  return TCI_INVENTORY;
}

static int GiveInventoryItem(CThing *hero, CGameDefinitionManager *defs, CTCInventoryBase *inventory,
                             const char *itemName) {
  CCharString name((char *)itemName);
  const int id = defs->GetDefGlobalIndexFromName(&name);
  LogInfo("Giving item %s (id %d)", itemName, id);
  const int category = id > 0 ? ItemCategory(id) : -1;
  const bool special = id > 0 && FASTCallAndReturn<bool, 0x5D98F0, int>(id);
  bool compatible = !special && category >= 0 && HasInventoryCategory(inventory, category);
  if (!compatible && !special && category >= 0) {
    for (auto type : {TCI_INVENTORY, TCI_INVENTORY_AUGMENT, TCI_INVENTORY_WEAPONS, TCI_INVENTORY_CLOTHING, TCI_INVENTORY_QUESTS}) {
      auto *candidate = (CTCInventoryBase *)hero->GetTC(type);
      if (candidate && HasInventoryCategory(candidate, category)) {
        inventory = candidate;
        compatible = true;
        break;
      }
    }
  }
  const bool added = compatible && AddItem(inventory, id);
  const int previousCount = compatible && !added ? CountItems(inventory, id) : 0;
  const int result = added ? 1 : previousCount > 0 ? 4 : compatible ? 7 : 2;
  LogInfo("Giving item %s: %s (category %d, existing %d, compatible %d)", itemName,
          added ? "added" : "failed", category, previousCount, compatible ? 1 : 0);
  return result;
}

// for scripts: one item by its name, -1 if it is not something to carry
int GiveItemByName(CThing *hero, const char *itemName, int count) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!hero || !defs || !AddCodeMatches() || !CategoryCodeMatches() || !SpecialCodeMatches())
    return -1;
  CCharString name((char *)itemName);
  const int id = defs->GetDefGlobalIndexFromName(&name);
  if (id <= 0 || FASTCallAndReturn<bool, 0x5D98F0, int>(id))
    return -1;
  const int category = ItemCategory(id);
  if (category < 0)
    return -1;
  for (auto type : {TCI_INVENTORY, TCI_INVENTORY_AUGMENT, TCI_INVENTORY_WEAPONS, TCI_INVENTORY_CLOTHING, TCI_INVENTORY_QUESTS}) {
    auto *inventory = (CTCInventoryBase *)hero->GetTC(type);
    if (!inventory || !HasInventoryCategory(inventory, category))
      continue;
    int added = 0;
    while (added < count && AddItem(inventory, id))
      added++;
    return added;
  }
  return -1;
}

bool GiveCountable(int index, int defId) {
  const int group = giveItems[index].group;
  return (group < 29 || group > 31) && InventoryOfGroup(group) == TCI_INVENTORY && defId > 0 &&
         ItemLimits::Carried(defId) > 1;
}

// one entry of the list, on the game thread
void GiveListedItem(CThing *hero, int index, int count) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!hero || !defs)
    return;
  const GiveItemSpec &item = giveItems[index];
  if (item.group >= 29 && item.group <= 31) {
    giveItemResults[index].store(GiveSpecialItem(hero, defs, item));
    return;
  }
  auto *inventory = (CTCInventoryBase *)hero->GetTC(InventoryOfGroup(item.group));
  if (!inventory || !AddCodeMatches() || !CategoryCodeMatches() || !CountCodeMatches() || !SpecialCodeMatches())
    return;
  const int result = GiveInventoryItem(hero, defs, inventory, item.name);
  giveItemResults[index].store(result);
  if (result == 1 && count > 1)
    GiveItemByName(hero, item.name, count - 1);
}

void StopGivingItems() {
  if (IsGiving())
    givePotionState.store(4);
}

// one item per world update
void UpdateGivingItems(CWorld *wrld, CThing *hero) {
  static int giveIndex = 0;
  if (!IsGiving())
    return;
  if (givePotionState.load() == 1) {
    giveIndex = 0;
    givePotionState.store(2);
  }

  const int group = givePotionGroups.load();
  while (giveIndex < IM_ARRAYSIZE(giveItems) && !MatchesGiveGroup(giveIndex, group))
    ++giveIndex;
  if (giveIndex >= IM_ARRAYSIZE(giveItems)) {
    givePotionState.store(3);
    return;
  }

  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!hero || hero != givePotionHero.load() || !defs || wrld->isLoadRegion() ||
      wrld->isLoadSave() || giveItemCancel.load()) {
    givePotionState.store(4);
    return;
  }

  const GiveItemSpec &item = giveItems[giveIndex];
  int result;
  if (item.group >= 29 && item.group <= 31) {
    result = GiveSpecialItem(hero, defs, item);
  } else {
    auto *inventory = (CTCInventoryBase *)hero->GetTC(InventoryOfGroup(item.group));
    if (!inventory || !AddCodeMatches() || !CategoryCodeMatches() || !CountCodeMatches() || !SpecialCodeMatches()) {
      givePotionState.store(4);
      return;
    }
    result = GiveInventoryItem(hero, defs, inventory, item.name);
    const int count = givePotionCount.load();
    CCharString defName((char *)item.name);
    if (result == 1 && count > 1 && GiveCountable(giveIndex, defs->GetDefGlobalIndexFromName(&defName)))
      GiveItemByName(hero, item.name, count - 1);
  }
  giveItemResults[giveIndex].store(result);
  ++giveIndex;
}
