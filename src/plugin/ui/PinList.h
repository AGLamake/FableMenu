#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

// The functions pinned to Home, kept in user.ini as "a,b,c"

inline std::vector<std::string> ParsePins(const std::string &ini,
                                          const std::function<bool(const std::string &)> &known) {
  std::vector<std::string> pins;
  std::string id;
  for (size_t i = 0; i <= ini.size(); i++) {
    if (i < ini.size() && ini[i] != ',') {
      if (ini[i] != ' ')
        id += ini[i];
      continue;
    }
    if (!id.empty() && known(id) && std::find(pins.begin(), pins.end(), id) == pins.end())
      pins.push_back(id);
    id.clear();
  }
  return pins;
}

inline std::string JoinPins(const std::vector<std::string> &pins) {
  std::string text;
  for (const std::string &id : pins)
    text += (text.empty() ? "" : ",") + id;
  return text;
}

inline void TogglePin(std::vector<std::string> &pins, const std::string &id) {
  const auto found = std::find(pins.begin(), pins.end(), id);
  if (found == pins.end())
    pins.push_back(id);
  else
    pins.erase(found);
}
