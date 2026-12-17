#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

// Own names of the NPCs the hero points at. The table is kept in a text file,
// all strings are UTF-8
namespace NpcNameRule {

constexpr size_t maxName = 96;

struct Entry {
  uint64_t uid = 0;
  // the definition of the creature, another savegame may give the uid to another one
  int def = 0;
  bool hidden = false;
  std::string name;
};

struct Table {
  bool hideAll = false;
  std::vector<Entry> entries;
};

enum class Show { Game, Hidden, Own };

// one line, no tabs, cut at a whole letter
inline std::string Clean(const std::string &text) {
  std::string result;
  for (unsigned char c : text) {
    if (c == '\t' || c == '\r' || c == '\n')
      c = ' ';
    if (c < ' ')
      continue;
    if (c == ' ' && (result.empty() || result.back() == ' '))
      continue;
    result += static_cast<char>(c);
  }
  while (!result.empty() && result.back() == ' ')
    result.pop_back();
  if (result.size() > maxName) {
    size_t end = maxName;
    while (end > 0 && (static_cast<unsigned char>(result[end]) & 0xC0) == 0x80)
      --end;
    result.resize(end);
    while (!result.empty() && result.back() == ' ')
      result.pop_back();
  }
  return result;
}

inline Entry *Find(Table &table, uint64_t uid, int def) {
  for (Entry &entry : table.entries)
    if (entry.uid == uid && entry.def == def)
      return &entry;
  return nullptr;
}

inline const Entry *Find(const Table &table, uint64_t uid, int def) {
  return Find(const_cast<Table &>(table), uid, def);
}

inline Show Decide(const Table &table, uint64_t uid, int def, std::string &name) {
  if (table.hideAll)
    return Show::Hidden;
  const Entry *entry = Find(table, uid, def);
  if (!entry)
    return Show::Game;
  if (entry->hidden)
    return Show::Hidden;
  if (entry->name.empty())
    return Show::Game;
  name = entry->name;
  return Show::Own;
}

// an entry that says nothing is dropped
inline void Set(Table &table, uint64_t uid, int def, bool hidden, const std::string &name) {
  const std::string clean = Clean(name);
  for (size_t i = 0; i < table.entries.size(); ++i) {
    Entry &entry = table.entries[i];
    if (entry.uid != uid || entry.def != def)
      continue;
    if (!hidden && clean.empty())
      table.entries.erase(table.entries.begin() + i);
    else {
      entry.hidden = hidden;
      entry.name = clean;
    }
    return;
  }
  if (hidden || !clean.empty())
    table.entries.push_back({uid, def, hidden, clean});
}

inline std::string Serialize(const Table &table) {
  std::string text = std::string("hide_all\t") + (table.hideAll ? "1" : "0") + "\n";
  for (const Entry &entry : table.entries)
    text += std::to_string(entry.uid) + "\t" + std::to_string(entry.def) + "\t" + (entry.hidden ? "1" : "0") + "\t" +
            entry.name + "\n";
  return text;
}

// what cannot be read is left out
inline Table Parse(const std::string &text) {
  Table table;
  size_t start = 0;
  while (start < text.size()) {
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
    if (parts.size() == 2 && parts[0] == "hide_all") {
      table.hideAll = parts[1] == "1";
      continue;
    }
    if (parts.size() != 4)
      continue;
    char *stop = nullptr;
    const uint64_t uid = _strtoui64(parts[0].c_str(), &stop, 10);
    if (parts[0].empty() || *stop)
      continue;
    const long def = strtol(parts[1].c_str(), &stop, 10);
    if (parts[1].empty() || *stop)
      continue;
    const std::string name = Clean(parts[3]);
    const bool hidden = parts[2] == "1";
    if (!hidden && name.empty())
      continue;
    if (Find(table, uid, static_cast<int>(def)))
      continue;
    table.entries.push_back({uid, static_cast<int>(def), hidden, name});
  }
  return table;
}

} // namespace NpcNameRule
