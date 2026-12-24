#include "ModelFace.h"

#include "BodyModels.h"
#include "../minhook/include/MinHook.h"
#include "../utils/MemoryMgr.h"
#include <cmath>
#include <cstdint>
#include <vector>

namespace ModelFace {
namespace {

using FableBody::SkeletonBone;

// The game makes a copy of an animation for every mesh that plays it.
constexpr uintptr_t buildMeshAnimation = 0xab2520;
constexpr uintptr_t buildInstance = 0xa50510;

constexpr int meshBoneCount = 0x98;
constexpr int meshBones = 0x9c;
// of the copy: which bones a partial animation moves, which take their offset
// from the mesh, and these offsets
constexpr int movedBones = 0x68;
constexpr int meshOffsets = 0x6c;

struct Sequence {
  int unk[2];
  unsigned short frames;
  unsigned char unk2;
  unsigned char kinds; // 2 bits for the rotations, 2 for the offsets, 0 without them
  float offsetScale;
  int unk3[4];
  const short *offsets;
  int unk4[2];
};
static_assert(sizeof(Sequence) == 0x2c, "C3DAnimationSequenceData");

struct SequenceRef {
  const Sequence *data;
  int unk;
};

struct OutputBone {
  int sequence; // of the animation, -1 to stay in the pose below
  FableBody::BonePose pose;
};
static_assert(sizeof(OutputBone) == 0x34, "bone of COutputAnimation");

struct OutputAnimation {
  OutputBone *begin;
  OutputBone *end;
  OutputBone *capacity;
  int own; // bones without a sequence
};

using BuildMesh = int(__thiscall *)(void *, OutputAnimation *, const SequenceRef *, unsigned int,
                                    const unsigned char *, bool, void *);
using BuildInstance = int(__thiscall *)(unsigned char *, const void *, const unsigned char *, bool,
                                        unsigned int *);
BuildMesh originalBuildMesh = nullptr;
BuildInstance originalBuildInstance = nullptr;

// set by the inner hook for the outer one
bool heroAnimation = false;

template <class T>
T At(const unsigned char *object, int offset) {
  return *reinterpret_cast<const T *>(object + offset);
}

float Length(const float *v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// a body with a head and arms that are not the hero's
bool ForeignBody(const SkeletonBone *bones, unsigned int count) {
  const int forearm = FableBody::FindBone(bones, count, FableBody::forearmBone);
  const int hand = FableBody::FindBone(bones, count, FableBody::handBone);
  if (forearm < 0 || hand < 0 || FableBody::FindBone(bones, count, FableBody::headBone) < 0)
    return false;
  return !FableBody::HeroArm(Length(FableBody::RestPose(bones, forearm).m + 9),
                             Length(FableBody::RestPose(bones, hand).m + 9));
}

// how far the animation puts the bone from its parent
float Offset(const OutputBone &bone, const SequenceRef *sequences, unsigned int count) {
  if (bone.sequence < 0 || static_cast<unsigned int>(bone.sequence) >= count)
    return 0.0f;
  const auto *data = sequences[bone.sequence].data;
  if (!data || !(data->kinds >> 2 & 3) || !data->offsets)
    return 0.0f;
  const float first[] = {data->offsets[0] * data->offsetScale, data->offsets[1] * data->offsetScale,
                         data->offsets[2] * data->offsetScale};
  return Length(first);
}

int __fastcall BuildMeshHook(void *builder, void *, OutputAnimation *out,
                             const SequenceRef *sequences, unsigned int count,
                             const unsigned char *mesh, bool relative, void *pool) {
  const int result = originalBuildMesh(builder, out, sequences, count, mesh, relative, pool);
  const auto *bones = At<const SkeletonBone *>(mesh, meshBones);
  const auto boneCount = static_cast<unsigned int>(out->end - out->begin);
  if (relative || !bones || boneCount != At<unsigned int>(mesh, meshBoneCount) ||
      !ForeignBody(bones, boneCount))
    return result;

  auto *output = out->begin;
  const auto offset = [&](unsigned int name) {
    return Offset(output[FableBody::FindBone(bones, boneCount, name)], sequences, count);
  };
  heroAnimation = FableBody::HeroArm(offset(FableBody::forearmBone), offset(FableBody::handBone));
  if (!heroAnimation)
    return result;

  // everything on the head stays as the mesh has it
  std::vector<bool> face(boneCount);
  for (unsigned int i = 0; i < boneCount; ++i) {
    const int parent = bones[i].parent;
    face[i] = parent >= 0 && (face[parent] || bones[parent].name == FableBody::headBone);
    if (face[i] && output[i].sequence != -1) {
      output[i] = {-1, FableBody::RestPose(bones, i)};
      ++out->own;
    }
  }
  return result;
}

int __fastcall BuildInstanceHook(unsigned char *instance, void *, const void *animation,
                                 const unsigned char *mesh, bool offsets, unsigned int *matched) {
  const auto *bones = At<const SkeletonBone *>(mesh, meshBones);
  const auto count = At<unsigned int>(mesh, meshBoneCount);
  if (offsets || !bones || !count || !ForeignBody(bones, count))
    return originalBuildInstance(instance, animation, mesh, offsets, matched);

  heroAnimation = false;
  const int result = originalBuildInstance(instance, animation, mesh, true, matched);
  auto *&fromMesh = *reinterpret_cast<unsigned char **>(instance + meshOffsets);
  if (!heroAnimation) {
    fromMesh = nullptr;
    return result;
  }
  // the neck is as long as the mesh has it, a partial animation leaves the head alone
  auto *moved = At<unsigned char *>(instance, movedBones);
  for (unsigned int i = 0; i < count; ++i) {
    const bool head = bones[i].name == FableBody::headBone;
    if (fromMesh)
      fromMesh[i] = head;
    if (moved && head)
      moved[i] = 0;
  }
  return result;
}

template <class Function>
bool Hook(uintptr_t address, void *detour, Function &original) {
  if (original)
    return true;
  auto *entry = reinterpret_cast<void *>(address);
  if (MH_CreateHook(entry, detour, reinterpret_cast<void **>(&original)) != MH_OK)
    return false;
  if (MH_EnableHook(entry) == MH_OK)
    return true;
  MH_RemoveHook(entry);
  original = nullptr;
  return false;
}

} // namespace

bool Install() {
  if (originalBuildMesh && originalBuildInstance)
    return true;
  if ((!originalBuildMesh &&
       !Memory::MemEquals(buildMeshAnimation, {0x83, 0xec, 0x58, 0x53, 0x55, 0x8b, 0x6c, 0x24})) ||
      (!originalBuildInstance &&
       !Memory::MemEquals(buildInstance, {0x81, 0xec, 0xb0, 0, 0, 0, 0x53, 0x55, 0x8b, 0xe9})))
    return false;
  return Hook(buildMeshAnimation, reinterpret_cast<void *>(&BuildMeshHook), originalBuildMesh) &&
         Hook(buildInstance, reinterpret_cast<void *>(&BuildInstanceHook), originalBuildInstance);
}

} // namespace ModelFace
