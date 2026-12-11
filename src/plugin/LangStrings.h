#pragma once
#include "../helper/FormatCheck.h"
#include <cstring>
#include <forward_list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// Strings of one language. The returned references stay valid as long as the
// object does, and reading a string again allocates nothing.
class LangStrings {
public:
  // The rules are those of GetPrivateProfileString: case does not matter, only
  // the first section of a name and the first key in it count.
  void Parse(const std::string &text) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::string> sections;
    std::string section;
    bool skip = true;
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    while (at < text.size()) {
      size_t end = text.find_first_of("\r\n", at);
      if (end == std::string::npos)
        end = text.size();
      const std::string line = Trim(text.substr(at, end - at));
      at = end + 1;
      if (line.empty() || line[0] == ';')
        continue;
      if (line[0] == '[') {
        section = Trim(line.substr(1, line.find(']') - 1));
        skip = false;
        for (const std::string &seen : sections)
          skip = skip || Equal(seen.c_str(), section.c_str());
        sections.push_back(section);
        continue;
      }
      const size_t equals = line.find('=');
      if (skip || equals == std::string::npos)
        continue;
      Entry &entry = Find(section.c_str(), Trim(line.substr(0, equals)).c_str());
      if (entry.inFile)
        continue;
      entry.inFile = true;
      entry.value = Trim(line.substr(equals + 1));
      const size_t size = entry.value.size();
      if (size >= 2 && entry.value[0] == entry.value[size - 1] &&
          (entry.value[0] == '"' || entry.value[0] == '\''))
        entry.value = entry.value.substr(1, size - 2);
    }
  }

  const std::string &Read(const char *section, const char *key, const char *defaultValue) {
    // the menu reads from the D3D thread, hotkeys from the game's
    std::lock_guard<std::mutex> lock(m_mutex);
    Entry &entry = Find(section, key);
    for (const Use &use : entry.uses) {
      if (use.defaultValue == defaultValue)
        return use.translated ? entry.value : use.defaultValue;
    }
    // empty defaults are help texts, never used as formats
    const bool translated =
        entry.inFile && (!*defaultValue || FormatCheck::Same(entry.value.c_str(), defaultValue));
    entry.uses.push_front({defaultValue, translated});
    return translated ? entry.value : entry.uses.front().defaultValue;
  }

private:
  // a default the code reads the string with, and whether the translation fits it
  struct Use {
    std::string defaultValue;
    bool translated;
  };

  struct Entry {
    std::string section;
    std::string key;
    std::string value;
    bool inFile;
    std::forward_list<Use> uses;
  };

  static char Lower(char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }

  static bool Equal(const char *a, const char *b) {
    while (*a && Lower(*a) == Lower(*b))
      ++a, ++b;
    return Lower(*a) == Lower(*b);
  }

  static unsigned int Hash(unsigned int hash, const char *text) {
    for (; *text; ++text)
      hash = (hash ^ static_cast<unsigned char>(Lower(*text))) * 16777619u;
    return hash;
  }

  static std::string Trim(const std::string &text) {
    size_t begin = 0, end = text.size();
    while (begin < end && static_cast<unsigned char>(text[begin]) <= ' ')
      ++begin;
    while (end > begin && static_cast<unsigned char>(text[end - 1]) <= ' ')
      --end;
    return text.substr(begin, end - begin);
  }

  Entry &Find(const char *section, const char *key) {
    const unsigned int hash = Hash(Hash(2166136261u, section) * 16777619u, key);
    const auto range = m_entries.equal_range(hash);
    for (auto it = range.first; it != range.second; ++it) {
      if (Equal(it->second.section.c_str(), section) && Equal(it->second.key.c_str(), key))
        return it->second;
    }
    return m_entries.emplace(hash, Entry{section, key, "", false, {}})->second;
  }

  std::mutex m_mutex;
  std::unordered_multimap<unsigned int, Entry> m_entries;
};
