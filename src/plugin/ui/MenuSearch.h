#pragma once
#include <string>
#include <vector>

// One thing the search of the new menu can find. Name and hint are lower case
struct SearchEntry {
  std::string id, name, hint, path;
  bool dev;
};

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
      const size_t at = entry.name.find(lowered);
      const int own = at == 0 ? 0 : at != std::string::npos ? 1 : 2;
      if (own == rank && (rank < 2 || entry.hint.find(lowered) != std::string::npos))
        found.push_back(i);
    }
  }
  return found;
}
