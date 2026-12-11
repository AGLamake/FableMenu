#pragma once
#include <cstring>

namespace FableItems {

struct ItemModel {
  unsigned int id;
  const char *object;
};

// Graphic of the hero's weapon definitions. Each group shares one mesh type,
// so a model can only be swapped for another one of the same group.
constexpr ItemModel meleeModels[] = {
    {7959, "OBJECT_IRON_LONGSWORD"},
    {7968, "OBJECT_IRON_KATANA"},
    {7962, "OBJECT_IRON_CUTLASS"},
    {7960, "OBJECT_IRON_AXE"},
    {7961, "OBJECT_IRON_MACE"},
    {7967, "OBJECT_IRON_HAMMER"},
    {7964, "OBJECT_IRON_WARHAMMER"},
    {7963, "OBJECT_IRON_BATTLEAXE"},
    {7966, "OBJECT_IRON_BROADSWORD"},
    {7965, "OBJECT_IRON_BATTLEMACE"},
    {7979, "OBJECT_STEEL_LONGSWORD"},
    {7988, "OBJECT_STEEL_KATANA"},
    {7982, "OBJECT_STEEL_CUTLASS"},
    {7980, "OBJECT_STEEL_AXE"},
    {7981, "OBJECT_STEEL_MACE"},
    {7987, "OBJECT_STEEL_HAMMER"},
    {7984, "OBJECT_STEEL_WARHAMMER"},
    {7983, "OBJECT_STEEL_BATTLEAXE"},
    {7986, "OBJECT_STEEL_BROADSWORD"},
    {7985, "OBJECT_STEEL_BATTLEMACE"},
    {7969, "OBJECT_EBONY_LONGSWORD"},
    {7978, "OBJECT_EBONY_KATANA"},
    {7972, "OBJECT_EBONY_CUTLASS"},
    {7970, "OBJECT_EBONY_AXE"},
    {7971, "OBJECT_EBONY_MACE"},
    {7977, "OBJECT_EBONY_HAMMER"},
    {7974, "OBJECT_EBONY_WARHAMMER"},
    {7973, "OBJECT_EBONY_BATTLEAXE"},
    {7976, "OBJECT_EBONY_BROADSWORD"},
    {7975, "OBJECT_EBONY_BATTLEMACE"},
    {7949, "OBJECT_CRYSTAL_LONGSWORD"},
    {7958, "OBJECT_CRYSTAL_KATANA"},
    {7952, "OBJECT_CRYSTAL_CUTLASS"},
    {7950, "OBJECT_CRYSTAL_AXE"},
    {7951, "OBJECT_CRYSTAL_MACE"},
    {7957, "OBJECT_CRYSTAL_HAMMER"},
    {7954, "OBJECT_CRYSTAL_WARHAMMER"},
    {7953, "OBJECT_CRYSTAL_BATTLEAXE"},
    {7956, "OBJECT_CRYSTAL_BROADSWORD"},
    {7955, "OBJECT_CRYSTAL_BATTLEMACE"},
    {7937, "OBJECT_LEGENDARY_LONGSWORD"},
    {7938, "OBJECT_LEGENDARY_LONGSWORD_02"},
    {7942, "OBJECT_LEGENDARY_KATANA"},
    {7941, "OBJECT_LEGENDARY_CUTLASS"},
    {7944, "OBJECT_LEGENDARY_AXE"},
    {7940, "OBJECT_LEGENDARY_MACE"},
    {7946, "OBJECT_LEGENDARY_HAMMER"},
    {7943, "OBJECT_LEGENDARY_WARHAMMER"},
    {7939, "OBJECT_LEGENDARY_BATTLEAXE"},
    {7935, "OBJECT_LEGENDARY_BROADSWORD"},
    {7936, "OBJECT_LEGENDARY_BROADSWORD_02"},
    {7947, "OBJECT_SWORD_OF_AEONS"},
    {7948, "OBJECT_SWORD_OF_AEONS_GOOD_01"},
    {8012, "OBJECT_SWORD_OF_STRENGTH"},
    {8038, "OBJECT_CLUB_GUARD_03"},
};

constexpr ItemModel crossbowModels[] = {
    {8002, "OBJECT_YEW_CROSSBOW"},
    {7996, "OBJECT_OAK_CROSSBOW"},
    {7999, "OBJECT_EBONY_CROSSBOW"},
    {7993, "OBJECT_CRYSTAL_CROSSBOW"},
    {7990, "OBJECT_LEGENDARY_CROSSBOW"},
};

// Bows bend with their own bones; the game checks them like bodies.
constexpr ItemModel longbowModels[] = {
    {8003, "OBJECT_YEW_LONGBOW"},
    {7997, "OBJECT_OAK_LONGBOW"},
    {8000, "OBJECT_EBONY_LONGBOW"},
    {7994, "OBJECT_CRYSTAL_LONGBOW"},
    {7991, "OBJECT_LEGENDARY_LONGBOW"},
};

constexpr ItemModel repeaterModels[] = {
    {8001, "OBJECT_YEW_PUMPCROSSBOW"},
    {7995, "OBJECT_OAK_PUMPCROSSBOW"},
    {7998, "OBJECT_EBONY_PUMPCROSSBOW"},
    {7992, "OBJECT_CRYSTAL_PUMPCROSSBOW"},
    {7989, "OBJECT_LEGENDARY_PUMPCROSSBOW"},
};

struct ItemGroup {
  const ItemModel *begin = nullptr;
  const ItemModel *end = nullptr;
  bool animated = false;

  constexpr const ItemModel *Find(unsigned int id) const {
    for (auto it = begin; it != end; ++it) {
      if (it->id == id)
        return it;
    }
    return nullptr;
  }
};

template <unsigned int Size>
constexpr ItemGroup MakeGroup(const ItemModel (&models)[Size], bool animated) {
  return {models, models + Size, animated};
}

constexpr ItemGroup weaponGroups[] = {
    MakeGroup(meleeModels, false),
    MakeGroup(crossbowModels, false),
    MakeGroup(longbowModels, true),
    MakeGroup(repeaterModels, true),
};

static constexpr ItemGroup WeaponModels(unsigned int id) {
  for (const auto &group : weaponGroups) {
    if (group.Find(id))
      return group;
  }
  return {};
}

// Models to offer for a weapon of a creature, most of those are not in the groups above.
// Empty for shields and for what isn't held like the hero's weapons.
inline ItemGroup ModelsForWeapon(const char *object, bool animated) {
  if (std::strstr(object, "SHIELD"))
    return {};
  if (std::strstr(object, "CROSSBOW"))
    return animated ? weaponGroups[3] : weaponGroups[1];
  if (std::strstr(object, "BOW"))
    return animated ? weaponGroups[2] : ItemGroup();
  return animated || std::strstr(object, "_RANGED") ? ItemGroup() : weaponGroups[0];
}

static constexpr bool CanReplace(unsigned int source, unsigned int target, bool animated) {
  const auto group = WeaponModels(source);
  return source != target && group.Find(target) && group.animated == animated;
}

constexpr bool UniqueModels() {
  for (const auto &first : weaponGroups) {
    for (auto a = first.begin; a != first.end; ++a) {
      for (const auto &second : weaponGroups) {
        for (auto b = second.begin; b != second.end; ++b) {
          if (a != b && a->id == b->id)
            return false;
        }
      }
    }
  }
  return true;
}
static_assert(UniqueModels(), "A weapon model belongs to one group only");
static_assert(CanReplace(7959, 7935, false) && !CanReplace(7959, 7959, false),
              "Melee models swap with each other");
static_assert(!CanReplace(7959, 8002, false) && !CanReplace(8003, 8001, true),
              "Groups do not mix");
static_assert(!CanReplace(8003, 7997, false) && CanReplace(8003, 7997, true),
              "Bows need the animated path");

} // namespace FableItems
