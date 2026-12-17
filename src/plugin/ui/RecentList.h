#pragma once
#include <algorithm>
#include <string>
#include <vector>

// The functions last used, the newest first. Puts the id in front; false if it
// stood there already
inline bool PushRecent(std::vector<std::string> &recent, const std::string &id, size_t limit) {
  if (!recent.empty() && recent.front() == id)
    return false;
  recent.erase(std::remove(recent.begin(), recent.end(), id), recent.end());
  recent.insert(recent.begin(), id);
  if (recent.size() > limit)
    recent.resize(limit);
  return true;
}
