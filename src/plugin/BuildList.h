#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "Gizmo.h"

// What the building window offers and where it holds the preview
namespace BuildList {

struct Item {
  std::string name; // internal
  std::string label;
  std::string note;
  std::string search;
  bool crashes; // known to crash the game
};

// Entries of a name list
template <typename Map> std::vector<Item> Make(const Map &dir) {
  std::vector<Item> items;
  for (const auto &entry : dir) {
    const auto &value = entry.second;
    items.push_back({value.original, value.translate, value.note, value.translate + " " + value.original,
                     value.crash == "1"});
  }
  std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
    return a.label != b.label ? a.label < b.label : a.name < b.name;
  });
  return items;
}

inline Gizmo::Vec3 InFront(Gizmo::Vec3 camera, Gizmo::Vec3 forward, float distance) {
  const float length = std::sqrt(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z);
  return length > 0 ? camera + forward * (distance / length) : camera;
}

} // namespace BuildList
