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

constexpr unsigned int headBone = 0x46dea912;     // Bip01 Head
constexpr unsigned int forearmBone = 0xbfce1b98;  // Bip01 L Forearm
constexpr unsigned int handBone = 0xb62c7959;     // Bip01 L Hand

// The forearm and the hand of MESH_HERO are 35.46 and 21.49 from their parents.
// Every body in NpcModels differs in one of them, the hero's clothes in none.
inline bool HeroArm(float forearm, float hand) {
  return forearm > 34.46f && forearm < 36.46f && hand > 20.49f && hand < 22.49f;
}

inline int FindBone(const SkeletonBone *bones, unsigned int count, unsigned int name) {
  for (unsigned int i = 0; i < count; ++i) {
    if (bones[i].name == name)
      return static_cast<int>(i);
  }
  return -1;
}

// Three rows of the rotation and the offset, as the game keeps them
struct BonePose {
  float m[12];
};

// Where a bone of the mesh stands against its parent before any animation. The
// record keeps the inverse of its place in the model after the child count.
inline BonePose RestPose(const SkeletonBone *bones, unsigned int index) {
  const auto place = [bones](unsigned int i) {
    return reinterpret_cast<const float *>(bones[i].pose + sizeof(int));
  };
  const float *a = place(index);
  BonePose inverse;
  float *b = inverse.m;
  b[0] = a[4] * a[8] - a[7] * a[5];
  b[1] = a[7] * a[2] - a[8] * a[1];
  b[2] = a[5] * a[1] - a[4] * a[2];
  b[3] = a[5] * a[6] - a[3] * a[8];
  b[4] = a[0] * a[8] - a[2] * a[6];
  b[5] = a[3] * a[2] - a[5] * a[0];
  b[6] = a[7] * a[3] - a[4] * a[6];
  b[7] = a[6] * a[1] - a[7] * a[0];
  b[8] = a[4] * a[0] - a[3] * a[1];
  const float scale = 1.0f / (b[0] * a[0] + b[1] * a[3] + b[2] * a[6]);
  for (int i = 0; i < 9; ++i)
    b[i] *= scale;
  for (int i = 0; i < 3; ++i)
    b[9 + i] = -(a[9] * b[i] + a[10] * b[3 + i] + a[11] * b[6 + i]);
  if (bones[index].parent < 0)
    return inverse;

  const float *parent = place(bones[index].parent);
  BonePose rest;
  for (int row = 0; row < 4; ++row) {
    for (int i = 0; i < 3; ++i)
      rest.m[row * 3 + i] = b[row * 3] * parent[i] + b[row * 3 + 1] * parent[3 + i] +
                            b[row * 3 + 2] * parent[6 + i] + (row == 3 ? parent[9 + i] : 0.0f);
  }
  return rest;
}

} // namespace FableBody
