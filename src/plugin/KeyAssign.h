#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// Keys given to menu functions, kept in FableMenu.ini as "id:key,id:key", the key
// being a virtual key code. The first of the list wins when two share a key.
namespace KeyAssign {

typedef std::vector<std::pair<std::string, int>> List;

const int firstKey = 8;
const int lastKey = 0xFE;

inline bool ValidKey(int key) { return key >= firstKey && key <= lastKey; }

// the entry of this function, nullptr if it has none
inline const std::pair<std::string, int> *Find(const List &list, const std::string &id) {
  for (const auto &entry : list)
    if (entry.first == id)
      return &entry;
  return nullptr;
}

// the function that has this key, nullptr if none
inline const std::pair<std::string, int> *Owner(const List &list, int key) {
  for (const auto &entry : list)
    if (entry.second == key)
      return &entry;
  return nullptr;
}

// Gives the key to the function, or takes it away with 0. The key of another
// function is not taken: false, and nothing changes
inline bool Assign(List &list, const std::string &id, int key) {
  if (key == 0) {
    list.erase(std::remove_if(list.begin(), list.end(), [&](const auto &e) { return e.first == id; }), list.end());
    return true;
  }
  if (!ValidKey(key))
    return false;
  const auto *owner = Owner(list, key);
  if (owner && owner->first != id)
    return false;
  for (auto &entry : list)
    if (entry.first == id) {
      entry.second = key;
      return true;
    }
  list.emplace_back(id, key);
  return true;
}

// What the file says, without what is unknown, repeated, out of range or taken
inline List Parse(const std::string &text, const std::function<bool(const std::string &)> &known,
                  const std::function<bool(int)> &taken) {
  List list;
  size_t start = 0;
  while (start <= text.size()) {
    size_t end = text.find(',', start);
    if (end == std::string::npos)
      end = text.size();
    const std::string part = text.substr(start, end - start);
    start = end + 1;
    const size_t colon = part.find(':');
    if (colon == std::string::npos)
      continue;
    std::string id = part.substr(0, colon);
    id.erase(std::remove(id.begin(), id.end(), ' '), id.end());
    std::string number = part.substr(colon + 1);
    number.erase(std::remove(number.begin(), number.end(), ' '), number.end());
    if (id.empty() || number.empty() || number.size() > 3 ||
        number.find_first_not_of("0123456789") != std::string::npos)
      continue;
    const int key = std::stoi(number);
    if (!ValidKey(key) || !known(id) || taken(key) || Owner(list, key) || Find(list, id))
      continue;
    list.emplace_back(id, key);
  }
  return list;
}

inline std::string Join(const List &list) {
  std::string text;
  for (const auto &entry : list) {
    if (!text.empty())
      text += ',';
    text += entry.first + ':' + std::to_string(entry.second);
  }
  return text;
}

} // namespace KeyAssign
