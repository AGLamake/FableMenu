#pragma once
#include "FavoriteList.h"

// Which clothing the player can take off, where it differs from the game

namespace RemovableRule {

struct Choices {
  std::vector<std::string> locked, free;
};

inline bool Removable(const Choices &choices, const std::string &name, bool gameRemovable) {
  if (FavoriteList::Has(choices.locked, name))
    return false;
  return gameRemovable || FavoriteList::Has(choices.free, name);
}

inline void Set(Choices &choices, const std::string &name, bool locked, bool gameRemovable) {
  for (auto *names : {&choices.locked, &choices.free}) {
    const auto found = std::find(names->begin(), names->end(), name);
    if (found != names->end())
      names->erase(found);
  }
  // Toggle keeps the list within what the ini can give back
  if (locked == gameRemovable)
    FavoriteList::Toggle(locked ? choices.locked : choices.free, name);
}

} // namespace RemovableRule
