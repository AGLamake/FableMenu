#pragma once

#include <initializer_list>

namespace FableBody {

constexpr unsigned int heroModels[] = {4299, 4300};
constexpr unsigned int chickenModels[] = {69, 70, 71, 72};
constexpr unsigned int balverineModels[] = {3902, 3904};

struct ModelGroup {
  const unsigned int *begin = nullptr;
  const unsigned int *end = nullptr;

  constexpr bool Contains(unsigned int id) const {
    for (auto it = begin; it != end; ++it) {
      if (*it == id)
        return true;
    }
    return false;
  }
};

template <unsigned int Size>
constexpr ModelGroup MakeGroup(const unsigned int (&models)[Size]) {
  return {models, models + Size};
}

static constexpr ModelGroup CompatibleModels(bool hero, unsigned int id) {
  if (hero) {
    const auto group = MakeGroup(heroModels);
    return group.Contains(id) ? group : ModelGroup{};
  }
  for (const auto group : {MakeGroup(chickenModels), MakeGroup(balverineModels)}) {
    if (group.Contains(id))
      return group;
  }
  return {};
}

static constexpr bool CanReplace(bool hero, unsigned int source, unsigned int target) {
  return source != target && CompatibleModels(hero, source).Contains(target);
}

} // namespace FableBody
