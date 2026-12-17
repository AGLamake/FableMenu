#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

// Experience for the kill chosen for single creatures. A creature is known by
// its uid and its definition, another savegame may give the uid to another kind.
namespace DeathXpRule {

constexpr int maxAmount = 1000000;
constexpr size_t maxEntries = 2000;

struct Entry {
  uint64_t uid = 0;
  int def = 0;
  int amount = 0;
  // whether the creature left orbs before the choice, for the reset
  bool wasOrbs = false;
};

using Table = std::vector<Entry>;

inline Entry *Find(Table &table, uint64_t uid, int def) {
  for (Entry &entry : table)
    if (entry.uid == uid && entry.def == def)
      return &entry;
  return nullptr;
}

inline const Entry *Find(const Table &table, uint64_t uid, int def) {
  return Find(const_cast<Table &>(table), uid, def);
}

inline int Clamp(int amount) { return amount < 0 ? 0 : (amount > maxAmount ? maxAmount : amount); }

// wasOrbs is taken only when the creature is not in the table yet
inline bool Set(Table &table, uint64_t uid, int def, int amount, bool wasOrbs) {
  if (Entry *entry = Find(table, uid, def)) {
    entry->amount = Clamp(amount);
    return true;
  }
  if (table.size() >= maxEntries)
    return false;
  table.push_back({uid, def, Clamp(amount), wasOrbs});
  return true;
}

inline void Remove(Table &table, uint64_t uid, int def) {
  for (size_t i = 0; i < table.size(); ++i)
    if (table[i].uid == uid && table[i].def == def) {
      table.erase(table.begin() + i);
      return;
    }
}

inline std::string Serialize(const Table &table) {
  std::string text;
  for (const Entry &entry : table)
    text += std::to_string(entry.uid) + "\t" + std::to_string(entry.def) + "\t" + std::to_string(entry.amount) + "\t" +
            (entry.wasOrbs ? "1" : "0") + "\n";
  return text;
}

// what cannot be read is left out
inline Table Parse(const std::string &text) {
  Table table;
  size_t start = 0;
  while (start < text.size() && table.size() < maxEntries) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos)
      end = text.size();
    std::string line = text.substr(start, end - start);
    start = end + 1;
    if (!line.empty() && line.back() == '\r')
      line.pop_back();

    std::vector<std::string> parts;
    size_t from = 0;
    for (int i = 0; i < 3; ++i) {
      const size_t tab = line.find('\t', from);
      if (tab == std::string::npos)
        break;
      parts.push_back(line.substr(from, tab - from));
      from = tab + 1;
    }
    parts.push_back(line.substr(from));
    if (parts.size() != 4)
      continue;
    char *stop = nullptr;
    const uint64_t uid = _strtoui64(parts[0].c_str(), &stop, 10);
    if (parts[0].empty() || *stop)
      continue;
    const long def = strtol(parts[1].c_str(), &stop, 10);
    if (parts[1].empty() || *stop)
      continue;
    const long amount = strtol(parts[2].c_str(), &stop, 10);
    if (parts[2].empty() || *stop || amount < 0 || amount > maxAmount)
      continue;
    if (parts[3] != "0" && parts[3] != "1")
      continue;
    if (Find(table, uid, static_cast<int>(def)))
      continue;
    table.push_back({uid, static_cast<int>(def), static_cast<int>(amount), parts[3] == "1"});
  }
  return table;
}

} // namespace DeathXpRule
