#pragma once
#include <map>
#include <string>
#include <unordered_map>

// Menu lists look names up for every row on every frame. A dictionary is
// indexed by key and by original name once, and again after it changes.
// generation must change whenever a dictionary is reloaded.
template <typename K, typename V>
const std::pair<const K, V> *FindEntry(const std::map<K, V> &map,
                                       const std::string &value,
                                       int generation) {
  struct Index {
    int generation = -1;
    size_t size = 0;
    std::unordered_map<std::string, const std::pair<const K, V> *> entries;
  };
  static std::unordered_map<const void *, Index> indexes;

  Index &index = indexes[&map];
  if (index.generation != generation || index.size != map.size()) {
    index.entries.clear();
    // the first entry in map order wins, by key or by original name
    for (const auto &pair : map) {
      index.entries.emplace(pair.first, &pair);
      index.entries.emplace(pair.second.original, &pair);
    }
    index.generation = generation;
    index.size = map.size();
  }
  auto it = index.entries.find(value);
  return it == index.entries.end() ? nullptr : it->second;
}
