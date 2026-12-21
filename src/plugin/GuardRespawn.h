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

// The counter after one quantity changed, so the village stays on the same
// type and keeps how far it is into it.
inline int GuardCountAfterChange(const int *quantities, int tiers, int count, int tier, int quantity) {
  const int current = GuardTierFromCount(quantities, tiers, count);
  const int into = count - GuardCountForTier(quantities, tiers, current);
  int changed[16] = {};
  if (tiers > 16) return count;
  for (int i = 0; i < tiers; ++i) changed[i] = quantities[i];
  if (tier >= 0 && tier < tiers) changed[tier] = quantity;
  if (current + 1 >= tiers) return GuardCountForTier(changed, tiers, current) + into;
  return GuardCountForTier(changed, tiers, current) + (into < changed[current] ? into : changed[current] - 1);
}
