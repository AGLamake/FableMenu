#pragma once

// A village counts every guard it spawns. The next guard type comes from
// CVillagePeopleDef: the counter walks GuardRespawnQuantity, and the last
// type is used once the counter runs past the others.

inline int GuardTierFromCount(const int *quantities, int tiers, int count) {
  for (int i = 0; i + 1 < tiers; ++i) {
    count -= quantities[i];
    if (count < 0) return i;
  }
  return tiers > 0 ? tiers - 1 : 0;
}

inline int GuardCountForTier(const int *quantities, int tiers, int tier) {
  int count = 0;
  for (int i = 0; i < tier && i + 1 < tiers; ++i) count += quantities[i];
  return count;
}

inline bool IsLastGuardTier(const int *quantities, int tiers, int count) {
  return tiers > 0 && GuardTierFromCount(quantities, tiers, count) == tiers - 1;
}
