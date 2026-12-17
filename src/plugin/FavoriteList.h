#pragma once
#include <algorithm>
#include <string>
#include <vector>

// The favorite entries of one list, kept in user.ini as "a,b,c" by their
// internal names

namespace FavoriteList {

constexpr size_t longestName = 100;
// an ini value is read back only up to 2047 bytes
constexpr size_t longestText = 2000;

inline bool Valid(const std::string &name) {
  if (name.empty() || name.size() > longestName)
    return false;
  for (const char c : name)
    if (c == ',' || (unsigned char)c < ' ')
      return false;
  return true;
}

inline bool Has(const std::vector<std::string> &names, const std::string &name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}

inline std::string Join(const std::vector<std::string> &names) {
  std::string text;
  for (const std::string &name : names)
    text += (text.empty() ? "" : ",") + name;
  return text;
}

inline std::vector<std::string> Parse(const std::string &text) {
  std::vector<std::string> names;
  // what a longer value was cut to is not a name
  size_t end = text.size();
  if (end > longestText)
    end = text.rfind(',', longestText);
  if (end == std::string::npos)
    return names;
  std::string name;
  for (size_t i = 0; i <= end; i++) {
    if (i < end && text[i] != ',') {
      name += text[i];
      continue;
    }
    if (Valid(name) && !Has(names, name))
      names.push_back(name);
    name.clear();
  }
  return names;
}

// false if there is no room for one more
inline bool Toggle(std::vector<std::string> &names, const std::string &name) {
  const auto found = std::find(names.begin(), names.end(), name);
  if (found != names.end()) {
    names.erase(found);
    return true;
  }
  if (!Valid(name) || Join(names).size() + name.size() + 1 > longestText)
    return false;
  names.push_back(name);
  return true;
}

} // namespace FavoriteList
