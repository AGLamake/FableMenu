#pragma once
#include <string>
#include <utility>
#include <vector>

// One thing the search of the new menu can find. Names and hints are lower case
struct SearchEntry {
  std::string id, name, hint, path;
  bool dev;
  // name and hint in English too
  std::vector<std::pair<std::string, std::string>> other;
};

// 0 when a name starts with the text, 1 when it has it inside, 2 when only a
// hint has it, 3 when nothing does
inline int SearchRank(const SearchEntry &entry, const std::string &lowered) {
  int rank = 3;
  const auto check = [&](const std::string &name, const std::string &hint) {
    const size_t at = name.find(lowered);
    const int own = at == 0 ? 0 : at != std::string::npos ? 1 : hint.find(lowered) != std::string::npos ? 2 : 3;
    rank = own < rank ? own : rank;
  };
  check(entry.name, entry.hint);
  for (const auto &other : entry.other)
    check(other.first, other.second);
  return rank;
}

// Indexes of the entries with the lowered text: those whose name starts with it
// first, then with it inside the name, then in the hint
inline std::vector<int> SearchMenu(const std::vector<SearchEntry> &entries, const std::string &lowered, bool developer,
                                   size_t limit) {
  std::vector<int> found;
  if (lowered.empty())
    return found;
  for (int rank = 0; rank < 3; rank++) {
    for (int i = 0; i < (int)entries.size() && found.size() < limit; i++) {
      const SearchEntry &entry = entries[i];
      if (entry.dev && !developer)
        continue;
      if (SearchRank(entry, lowered) == rank)
        found.push_back(i);
    }
  }
  return found;
}
