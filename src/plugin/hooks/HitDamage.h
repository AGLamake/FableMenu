#pragma once
#include <vector>

// The damage of a hit: CHitParameters of the game keeps it by kind in a map at
// +0x30, and takes the sum.
namespace HitDamage {

// a node of the map as the game's library lays it out
struct Node {
  int color;
  Node *parent;
  Node *left;
  Node *right;
  int kind;
  float value;
};

// DAMAGE_NULL .. DAMAGE_UNHOLY_POWER
const int firstKind = -1;
const int lastKind = 10;

inline bool Walk(Node *node, int depth, std::vector<float *> &values) {
  if (!node)
    return true;
  // a map of so few kinds is never that big, a longer one is not this map
  if (depth > 8 || values.size() > lastKind - firstKind || node->kind < firstKind || node->kind > lastKind)
    return false;
  if (!Walk(node->left, depth + 1, values))
    return false;
  values.push_back(&node->value);
  return Walk(node->right, depth + 1, values);
}

// the values of the map whose header node is given; false if it is not one
inline bool Values(const Node *header, std::vector<float *> &values) {
  values.clear();
  if (!header || !Walk(header->parent, 0, values)) {
    values.clear();
    return false;
  }
  return true;
}

inline float Total(const std::vector<float *> &values) {
  float total = 0;
  for (const float *value : values)
    total += *value;
  return total;
}

// every kind in proportion; nothing to scale when there is no damage at all
inline void SetTotal(const std::vector<float *> &values, float total) {
  const float now = Total(values);
  for (float *value : values)
    *value = now > 0 ? *value * (total / now) : total > 0 ? *value : 0;
}

} // namespace HitDamage
