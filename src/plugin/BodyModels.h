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

// Only the first two fields of the retail 60-byte bone record identify its slot.
struct SkeletonBone {
  unsigned int name;
  int parent;
  unsigned char pose[52];
};
static_assert(sizeof(SkeletonBone) == 60, "Unexpected bone layout");

inline bool MatchingSkeletons(const SkeletonBone *first, unsigned int firstCount,
                              const SkeletonBone *second, unsigned int secondCount) {
  if (!first || !second || !firstCount || firstCount != secondCount || firstCount > 1024)
    return false;
  for (unsigned int i = 0; i < firstCount; ++i) {
    const int parent = first[i].parent;
    if (parent < -1 || parent >= static_cast<int>(i) ||
        first[i].name != second[i].name || parent != second[i].parent)
      return false;
  }
  return true;
}

// A skeleton of any shape the game can walk through from the root
inline bool SoundSkeleton(const SkeletonBone *body, unsigned int count) {
  if (!body || !count || count > 1024)
    return false;
  for (unsigned int i = 0; i < count; ++i) {
    if (body[i].parent < -1 || body[i].parent >= static_cast<int>(i))
      return false;
  }
  return true;
}

// NameCRC of the biped bones a body needs to move with the hero's animations:
// Bip01, the pelvis, and both upper arms, forearms, hands, thighs, calves and feet.
constexpr unsigned int bodyBones[] = {0xbe74ed39, 0xa880f21c, 0x4ad91e4a, 0x73beaf11, 0xbfce1b98,
                                      0xdbcc827b, 0xb62c7959, 0x8ff01ab2, 0xa7125c0c, 0x90f3bb9f,
                                      0xbd15fdf6, 0x84c99e1d, 0x58c10245, 0x611d61ae};

// The game moves a mesh by the names of its bones, so another body only has to
// carry the limbs and share at least four fifths of its bones with the hero.
inline bool HumanoidSkeleton(const SkeletonBone *hero, unsigned int heroCount,
                             const SkeletonBone *body, unsigned int bodyCount) {
  if (!hero || !body || !heroCount || heroCount > 1024 || bodyCount < 40 || bodyCount > 1024)
    return false;
  unsigned int known = 0;
  for (unsigned int i = 0; i < bodyCount; ++i) {
    if (body[i].parent < -1 || body[i].parent >= static_cast<int>(i))
      return false;
    for (unsigned int j = 0; j < heroCount; ++j) {
      if (hero[j].name == body[i].name) {
        ++known;
        break;
      }
    }
  }
  for (const auto name : bodyBones) {
    bool found = false;
    for (unsigned int i = 0; i < bodyCount && !found; ++i)
      found = body[i].name == name;
    if (!found)
      return false;
  }
  return known * 5 >= bodyCount * 4;
}

} // namespace FableBody
