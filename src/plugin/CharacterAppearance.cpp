#include "CharacterAppearance.h"

#include "BodyModels.h"
#include "HeroShape.h"
#include "HeroSize.h"
#include "ItemModels.h"
#include "ModelAnims.h"
#include "ModelFace.h"
#include "NpcModels.h"
#include "WornHide.h"
#include "../core.h"
#include "../fable/GameDefinitionManager.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../minhook/include/MinHook.h"
#include "../utils/MemoryMgr.h"
#include <cstdint>
#include <atomic>
#include <mutex>
#include <unordered_map>

namespace CharacterAppearance {
namespace {

constexpr uintptr_t animatedMeshVtable = 0x126acdc;
constexpr uintptr_t staticMeshVtable = 0x126ad6c;
constexpr uintptr_t drawAnimatedMesh = 0x77b350;
constexpr uintptr_t drawStaticMesh = 0x77ba40;
constexpr uintptr_t updateAnimatedPrimitive = 0xbd2920;
constexpr uintptr_t updateStaticPrimitive = 0xb9d8e0;
constexpr int hairModifier = 0;
constexpr unsigned int refreshGraphics = 4;
constexpr unsigned int clearPrimitives = 8;

struct Target {
  CThing *thing = nullptr;
  uint64_t uid = 0;
};

struct Request {
  Target target;
  unsigned int model = 0;
  bool hero = false;
  const char *hair = nullptr;
  bool custom = false;
  bool item = false;
  bool eyes = false;
  unsigned int attempts = 0;
};

// CEngineGraphic of CThingCreatureDef::EyeGraphic
struct EngineGraphic {
  unsigned int bankIndex;
  float animStep;
  float renderSizeX;
  bool additiveAlpha;
  unsigned char type;
};

struct Preview {
  Target target;
  unsigned int source;
  unsigned int desired;
  unsigned int rendered = 0;
  // the body of an NPC, drawn without what belongs to the hero's own mesh
  bool npc = false;
};

std::mutex stateMutex;
Request pending;
Target lastModelTarget;
ModelResult lastModelResult = ModelResult::None;
std::unordered_map<uint64_t, Preview> previews;
// size of previews, read without the mutex by the draw hooks
std::atomic<size_t> previewCount{0};
// eye mesh per creature, keyed like previews
std::unordered_map<uint64_t, std::pair<Target, unsigned int>> eyeModels;

using DrawMesh = bool(__thiscall *)(void *, CTCGraphicAppearance *, void *);
DrawMesh originalDraw = nullptr;
DrawMesh originalStaticDraw = nullptr;
DrawMesh originalEyesDraw = nullptr;

using UpdatePrimitive = void(__thiscall *)(void *, const void *, unsigned int);
UpdatePrimitive originalAnimatedUpdate = nullptr;
UpdatePrimitive originalStaticUpdate = nullptr;

using GetEyeGraphicFn = const EngineGraphic *(__thiscall *)(CThing *);
GetEyeGraphicFn originalGetEyeGraphic = nullptr;

constexpr uintptr_t drawLookEyes = 0x7542b0;
constexpr uintptr_t getEyeGraphic = 0x662160;

// Set only while the game draws the eyes of a creature with a chosen mesh;
// both hooks run on the draw thread.
CThing *eyeOverrideThing = nullptr;
EngineGraphic eyeOverride;

template <class T, class Object>
T &Field(Object *object, unsigned int offset) {
  return *reinterpret_cast<T *>(reinterpret_cast<unsigned char *>(object) + offset);
}

Target Identify(CThing *thing) {
  return {thing, thing ? Field<uint64_t>(thing, 0x18) : 0};
}

bool IsLive(const CThing *thing) {
  return thing && !(reinterpret_cast<const unsigned char *>(thing)[0x91] & 1);
}

CTCGraphicAppearance *MeshAppearance(CThing *thing, bool animated) {
  if (!IsLive(thing))
    return nullptr;
  auto *mesh = thing->GetTC(TCI_GRAPHIC_APPEARANCE_BASIC_COMPONENT);
  if (!mesh || Field<uintptr_t>(mesh, 0) != (animated ? animatedMeshVtable : staticMeshVtable))
    return nullptr;
  return static_cast<CTCGraphicAppearance *>(
      static_cast<void *>(thing->GetTC(TCI_GRAPHIC_APPEARANCE_NEW)));
}

CTCGraphicAppearance *AnimatedAppearance(CThing *thing) {
  return MeshAppearance(thing, true);
}

CTCGraphicAppearance *ItemAppearance(CThing *thing, bool &animated) {
  animated = false;
  if (auto *appearance = MeshAppearance(thing, false))
    return appearance;
  animated = true;
  return MeshAppearance(thing, true);
}

bool DrawPreview(DrawMesh draw, void *mesh, CTCGraphicAppearance *appearance, void *drawInfo) {
  // The draw interface is the secondary base at +0xc. Its owner is at +4
  // in the complete component.
  if (!previewCount.load(std::memory_order_relaxed))
    return draw(mesh, appearance, drawInfo);
  auto *thing = Field<CThing *>(static_cast<unsigned char *>(mesh) - 0xc, 4);
  const auto target = Identify(thing);
  auto &bankIndex = Field<unsigned int>(appearance, 0x44);
  unsigned int replacement = 0;
  bool refresh = false;
  bool npc = false;
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    auto it = previews.find(target.uid);
    if (it != previews.end() && it->second.target.thing == thing) {
      auto &preview = it->second;
      replacement = preview.source == bankIndex ? preview.desired : 0;
      refresh = preview.rendered != replacement;
      npc = preview.npc && replacement;
      preview.rendered = replacement;
      if (!replacement)
        previews.erase(it);
      previewCount = previews.size();
    }
  }

  if (!replacement && !refresh)
    return draw(mesh, appearance, drawInfo);

  auto &reason = Field<unsigned int>(drawInfo, 0x1c);
  const auto savedReason = reason;
  const auto savedIndex = bankIndex;
  // Reason 4 rebuilds mesh graphics, including when restoring the original.
  if (refresh)
    reason = refreshGraphics;
  if (replacement)
    bankIndex = replacement;
  // With texture morphs or hidden materials the game builds a morphed mesh.
  // They name the textures and materials of the hero's body.
  auto &textureMorphs = Field<void *>(drawInfo, 0x10);
  auto &hiddenMaterials = Field<void *>(drawInfo, 0x14);
  auto &morphed = Field<unsigned char>(drawInfo, 0x20);
  const auto savedMorphs = textureMorphs;
  const auto savedMaterials = hiddenMaterials;
  const auto savedMorphed = morphed;
  if (npc) {
    textureMorphs = nullptr;
    hiddenMaterials = nullptr;
    morphed = 0;
  }
  const bool drawn = draw(mesh, appearance, drawInfo);
  bankIndex = savedIndex;
  reason = savedReason;
  textureMorphs = savedMorphs;
  hiddenMaterials = savedMaterials;
  morphed = savedMorphed;
  if (refresh)
    LogInfo("Model %u -> %u", savedIndex, replacement ? replacement : savedIndex);
  return drawn;
}

bool __fastcall DrawBody(void *mesh, void *, CTCGraphicAppearance *appearance,
                         void *drawInfo) {
  return DrawPreview(originalDraw, mesh, appearance, drawInfo);
}

// Static meshes keep the same layout: the bank index at +0x44 and the reason
// at +0x1c of the draw info. Reason 1 only moves an existing primitive.
bool __fastcall DrawStatic(void *mesh, void *, CTCGraphicAppearance *appearance,
                           void *drawInfo) {
  return DrawPreview(originalStaticDraw, mesh, appearance, drawInfo);
}

// The cloth of a primitive keeps vertex buffers sized for the mesh it was made
// with. The game can give the primitive another mesh and leave the cloth, and the
// new one is then written past the end of them. Without it the game makes a new one.
void UpdateMesh(UpdatePrimitive update, void *primitive, const void *desc, unsigned int flags) {
  const void *mesh = Field<void *>(primitive, 0x50);
  update(primitive, desc, flags);
  auto *&simulation = Field<void *>(primitive, 0x64);
  if (!simulation || Field<void *>(primitive, 0x50) == mesh)
    return;
  // the same steps as in the destructor of the primitive
  CallMethod<0xb81e20, void *>(simulation);
  if (!--Field<int>(simulation, 4)) {
    using Destroy = void(__thiscall *)(void *);
    Field<Destroy *>(simulation, 0)[1](simulation);
  }
  simulation = nullptr;
}

void __fastcall UpdateAnimated(void *primitive, void *, const void *desc, unsigned int flags) {
  UpdateMesh(originalAnimatedUpdate, primitive, desc, flags);
}

void __fastcall UpdateStatic(void *primitive, void *, const void *desc, unsigned int flags) {
  UpdateMesh(originalStaticUpdate, primitive, desc, flags);
}

template <class Function>
bool InstallHook(uintptr_t address, void *detour, Function &original) {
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

bool InstallBodyHook() {
  if (!originalDraw &&
      (!Memory::MemEquals(drawAnimatedMesh, {0x81, 0xec, 0xdc, 0, 0, 0, 0x53, 0x55}) ||
       !Memory::MemEquals(0x77b458, {0x8b, 0x46, 0x44, 0x51, 0x8b, 0x4c, 0x24, 0x5c})))
    return false;
  if (!originalAnimatedUpdate &&
      (!Memory::MemEquals(updateAnimatedPrimitive, {0x83, 0xec, 0x0c, 0xa1, 0x98, 0x6e, 0x43, 0x01,
                                                    0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x1c}) ||
       !Memory::MemEquals(0xb81e20, {0x51, 0x56, 0x57, 0x8b, 0xf1, 0x8b, 0x4e, 0x0c})))
    return false;
  return InstallHook(updateAnimatedPrimitive, reinterpret_cast<void *>(&UpdateAnimated),
                     originalAnimatedUpdate) &&
         InstallHook(drawAnimatedMesh, reinterpret_cast<void *>(&DrawBody), originalDraw);
}

bool InstallStaticHook() {
  if (!originalStaticDraw &&
      !Memory::MemEquals(drawStaticMesh, {0x81, 0xec, 0x90, 0, 0, 0, 0x53, 0x55, 0x56, 0x8b,
                                          0xb4, 0x24, 0xa0, 0, 0, 0, 0x8b, 0x46, 0x44}))
    return false;
  if (!originalStaticUpdate &&
      (!Memory::MemEquals(updateStaticPrimitive, {0x8b, 0x44, 0x24, 0x08, 0x56, 0x8b, 0xf1, 0x57,
                                                  0x8b, 0x7c, 0x24, 0x0c, 0x89, 0x46, 0x0c}) ||
       !Memory::MemEquals(0xb81e20, {0x51, 0x56, 0x57, 0x8b, 0xf1, 0x8b, 0x4e, 0x0c})))
    return false;
  return InstallHook(updateStaticPrimitive, reinterpret_cast<void *>(&UpdateStatic),
                     originalStaticUpdate) &&
         InstallHook(drawStaticMesh, reinterpret_cast<void *>(&DrawStatic), originalStaticDraw);
}

// CThingCreatureBase::GetEyeGraphic returns &PDef->EyeGraphic. The address is
// shared with other one-line getters, so only the creature being drawn is changed.
const EngineGraphic *__fastcall GetEyeGraphic(CThing *thing) {
  if (eyeOverrideThing && thing == eyeOverrideThing)
    return &eyeOverride;
  return originalGetEyeGraphic(thing);
}

// CTCLook::OnAppearanceDraw on its draw interface (+0xc); the creature is at +4.
// It reads the eye graphic again each call and passes it to the engine with the
// eye primitives, so the mesh only has to be replaced for the call.
bool __fastcall DrawEyes(void *look, void *, CTCGraphicAppearance *appearance,
                         void *drawInfo) {
  auto *thing = Field<CThing *>(look, 4);
  unsigned int model = 0;
  if (IsLive(thing)) {
    const auto target = Identify(thing);
    std::lock_guard<std::mutex> lock(stateMutex);
    auto it = eyeModels.find(target.uid);
    if (it != eyeModels.end() && it->second.first.thing == thing)
      model = it->second.second;
  }
  if (!model)
    return originalEyesDraw(look, appearance, drawInfo);

  eyeOverride = *originalGetEyeGraphic(thing);
  // the size goes to the engine on every draw, so the eyes come back on their own
  if (model == noEyes)
    eyeOverride.renderSizeX *= 0.0001f;
  else
    eyeOverride.bankIndex = model;
  eyeOverrideThing = thing;
  const bool drawn = originalEyesDraw(look, appearance, drawInfo);
  eyeOverrideThing = nullptr;
  return drawn;
}

bool InstallEyeHooks() {
  if (originalEyesDraw && originalGetEyeGraphic)
    return true;
  if (!Memory::MemEquals(drawLookEyes, {0x81, 0xec, 0x68, 0x01, 0, 0, 0x53, 0x57, 0x8b, 0xf9}) ||
      !Memory::MemEquals(0x75430b, {0x8b, 0xc8, 0xe8, 0x4e, 0xde, 0xf0, 0xff}) ||
      !Memory::MemEquals(getEyeGraphic, {0x8b, 0x81, 0xe0, 0, 0, 0, 0x05, 0x0e, 0x01, 0, 0, 0xc3}))
    return false;
  if (!originalGetEyeGraphic) {
    auto *entry = reinterpret_cast<void *>(getEyeGraphic);
    if (MH_CreateHook(entry, reinterpret_cast<void *>(&GetEyeGraphic),
                      reinterpret_cast<void **>(&originalGetEyeGraphic)) != MH_OK)
      return false;
    if (MH_EnableHook(entry) != MH_OK) {
      MH_RemoveHook(entry);
      originalGetEyeGraphic = nullptr;
      return false;
    }
  }
  return InstallHook(drawLookEyes, reinterpret_cast<void *>(&DrawEyes), originalEyesDraw);
}

// The engine's GetMesh returns a CCountedPointer. Use its assignment routine
// with an empty pointer to release the reference in the same allocator.
struct LoadedMesh {
  unsigned char *data = nullptr;
  void *owner = nullptr;

  ~LoadedMesh() {
    if (owner) {
      const LoadedMesh empty;
      CallMethod<0xa2acc0, LoadedMesh *, const LoadedMesh *>(this, &empty);
    }
  }

  bool Load(void *info) {
    // Use LOD 0 only. With no blocking flags, the engine queues a missing LOD.
    constexpr unsigned int exactLod = 0x10;
    return CallMethodAndReturn<bool, 0xa25e70, void *, LoadedMesh *, unsigned int, unsigned int>(
        info, this, 0, exactLod) && data;
  }
};

enum class Skeleton { Same, Humanoid, Any };

ModelResult ValidateModel(unsigned int source, unsigned int replacement, bool animated,
                          Skeleton skeleton = Skeleton::Same) {
  if (!Memory::MemEquals(0x70c0d0, {0xa1, 0xa0, 0x86, 0x3b, 0x01, 0x8b, 0x48, 0x24}) ||
      !Memory::MemEquals(0x9cc210, {0x8b, 0x41, 0x5c, 0x85, 0xc0, 0x8b, 0x44, 0x24, 0x04}) ||
      !Memory::MemEquals(0xa25e70, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x10, 0x83, 0xfd, 0x03}) ||
      !Memory::MemEquals(0xa2acc0, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x8b, 0x18, 0x56}))
    return ModelResult::Unavailable;

  // CAnimateThing::GetMeshBank uses this bank for creature animation.
  auto *display = *reinterpret_cast<unsigned char **>(0x13b86a0);
  auto *engine = display ? Field<unsigned char *>(display, 0x24) : nullptr;
  auto *bank = engine ? Field<unsigned char *>(engine, 0x3c) : nullptr;
  if (!bank)
    return ModelResult::Unavailable;

  const auto entries = Field<void **>(bank, 0x380);
  const auto end = Field<void **>(bank, 0x384);
  if (!entries || !end || end < entries)
    return ModelResult::Unavailable;
  const auto count = static_cast<unsigned int>(end - entries);
  if (!replacement || replacement >= count || !entries[replacement])
    return ModelResult::Missing;
  if (!source || source >= count || !entries[source])
    return ModelResult::Unavailable;

  constexpr unsigned int skinnedMesh = 5;
  const auto type = [bank](unsigned int id) {
    return CallMethodAndReturn<unsigned int, 0x9cc210, void *, unsigned int>(bank, id);
  };
  if (animated) {
    for (const auto id : {source, replacement}) {
      if (type(id) != skinnedMesh)
        return ModelResult::NotAnimated;
    }
  } else if (type(source) == skinnedMesh || type(replacement) != type(source)) {
    return ModelResult::NotStatic;
  }

  if (!Field<unsigned int>(entries[source], 0x50) ||
      !Field<unsigned int>(entries[replacement], 0x50))
    return ModelResult::Unavailable;

  LoadedMesh original;
  LoadedMesh candidate;
  const bool originalReady = original.Load(entries[source]);
  const bool candidateReady = candidate.Load(entries[replacement]);
  if (!originalReady || !candidateReady)
    return ModelResult::Pending;
  if (!animated)
    return ModelResult::Applied;

  // The retail mesh layout stores the bone count and its 60-byte records here.
  const auto first = Field<const FableBody::SkeletonBone *>(original.data, 0x9c);
  const auto second = Field<const FableBody::SkeletonBone *>(candidate.data, 0x9c);
  const auto firstCount = Field<unsigned int>(original.data, 0x98);
  const auto secondCount = Field<unsigned int>(candidate.data, 0x98);
  const bool fits = skeleton == Skeleton::Any
      ? FableBody::SoundSkeleton(second, secondCount)
      : skeleton == Skeleton::Humanoid
      ? FableBody::HumanoidSkeleton(first, firstCount, second, secondCount)
      : FableBody::MatchingSkeletons(first, firstCount, second, secondCount);
  if (skeleton != Skeleton::Same)
    LogInfo("Model %u has %u bones, the hero %u", replacement, secondCount, firstCount);
  return fits ? ModelResult::Applied : ModelResult::Incompatible;
}

bool ApplyHair(CThing *hero, const char *definition) {
  auto *modifiers = hero->GetTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS);
  auto *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!modifiers || !defs ||
      !Memory::MemEquals(0x706950, {0x83, 0xec, 0x10, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x1c}) ||
      !Memory::MemEquals(0x706000, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x49, 0x30}))
    return false;
  CCharString name(const_cast<char *>(definition));
  const int id = defs->GetDefGlobalIndexFromName(&name);
  if (id <= 0)
    return false;
  CallMethod<0x706950, CTCBase *, int>(modifiers, id);
  const bool applied = CallMethodAndReturn<bool, 0x706000, CTCBase *, int, int>(
      modifiers, id, hairModifier);
  LogInfo("Hero hairstyle %s (%d): %s", definition, id, applied ? "applied" : "unavailable");
  return applied;
}

} // namespace

unsigned int BodyModel(CThing *thing) {
  auto *appearance = AnimatedAppearance(thing);
  return appearance ? Field<unsigned int>(appearance, 0x44) : 0;
}

unsigned int ItemModel(CThing *thing, bool *animated) {
  bool skinned = false;
  auto *appearance = ItemAppearance(thing, skinned);
  if (animated)
    *animated = skinned;
  return appearance ? Field<unsigned int>(appearance, 0x44) : 0;
}

unsigned int PreviewModel(CThing *thing) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  const auto it = previews.find(target.uid);
  return it != previews.end() && it->second.target.thing == thing
      ? it->second.desired : 0;
}

bool RequestBusy() {
  std::lock_guard<std::mutex> lock(stateMutex);
  return pending.target.thing != nullptr;
}

ModelResult LastModelResult(CThing *thing) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  return target.thing == lastModelTarget.thing && target.uid == lastModelTarget.uid
      ? lastModelResult : ModelResult::None;
}

bool RequestModel(CThing *thing, unsigned int model, bool hero, bool custom) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!target.uid || pending.target.thing)
    return false;
  pending = {target, model, hero, nullptr, custom};
  lastModelTarget = target;
  lastModelResult = ModelResult::Pending;
  return true;
}

bool RequestItemModel(CThing *thing, unsigned int model, bool custom) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!target.uid || pending.target.thing)
    return false;
  pending = {target, model, false, nullptr, custom, true};
  lastModelTarget = target;
  lastModelResult = ModelResult::Pending;
  return true;
}

unsigned int EyeModel(CThing *thing) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  const auto it = eyeModels.find(target.uid);
  return it != eyeModels.end() && it->second.first.thing == thing ? it->second.second : 0;
}

bool RequestEyes(CThing *thing, unsigned int model, bool hero) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!target.uid || pending.target.thing)
    return false;
  pending = {target, model, hero};
  pending.eyes = true;
  lastModelTarget = target;
  lastModelResult = ModelResult::Pending;
  return true;
}

bool RequestHair(CThing *hero, const char *definition) {
  const auto target = Identify(hero);
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!target.uid || pending.target.thing)
    return false;
  pending = {target, 0, true, definition};
  return true;
}

void Update(CThing *hero, bool loading, CThing *(*findThing)(CThing *)) {
  Request request;
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    request = pending;
    if (!hero || loading) {
      pending = {};
      lastModelResult = ModelResult::None;
    }
    if (!hero) {
      previews.clear();
      previewCount = 0;
    }
    if (!hero || loading)
      eyeModels.clear();
    if (loading) {
      for (auto &entry : previews)
        entry.second.desired = 0;
    }
  }
  // the clothes and hair are hidden for as long as the hero has another body
  bool npcShown = false;
  unsigned int npcModel = 0;
  if (hero && !loading) {
    const auto own = Identify(hero);
    std::lock_guard<std::mutex> lock(stateMutex);
    const auto it = previews.find(own.uid);
    npcShown = it != previews.end() && it->second.target.thing == hero && it->second.npc &&
               it->second.desired;
    if (npcShown)
      npcModel = it->second.desired;
  }
  WornHide::HideAll(npcShown);
  if (!loading) {
    HeroShape::Update(hero, npcModel);
    ModelAnims::Update(hero, npcModel);
    HeroSize::SetBody(HeroShape::Size(hero, npcModel));
  }
  // only a change is asked for, the eyes picked by hand stay otherwise
  static unsigned int modelEyes = 0;
  if (!hero || loading) {
    modelEyes = 0;
  } else {
    const unsigned int eyes = HeroShape::Eyes(npcModel);
    if (eyes != modelEyes && RequestEyes(hero, eyes, true))
      modelEyes = eyes;
  }
  if (!hero || loading || !request.target.thing)
    return;

  const auto finishRequest = [&request](ModelResult result) {
    std::lock_guard<std::mutex> lock(stateMutex);
    pending = {};
    if (!request.hair)
      lastModelResult = result;
  };

  CThing *thing = request.hero ? hero : findThing(request.target.thing);
  if (thing != request.target.thing || Identify(thing).uid != request.target.uid ||
      !IsLive(thing)) {
    finishRequest(ModelResult::Unavailable);
    return;
  }

  if (request.eyes) {
    auto *appearance = AnimatedAppearance(thing);
    auto result = appearance ? ModelResult::Applied : ModelResult::Unavailable;
    if (appearance && request.model) {
      // Eyes are static meshes; MESH_HERO_EYE is the reference for the type.
      constexpr unsigned int heroEye = 120;
      result = request.model == noEyes ? ModelResult::Applied
                                       : ValidateModel(heroEye, request.model, false);
      if (result == ModelResult::Pending) {
        constexpr unsigned int maxLoadUpdates = 180;
        if (++request.attempts < maxLoadUpdates) {
          std::lock_guard<std::mutex> lock(stateMutex);
          pending.attempts = request.attempts;
          return;
        }
        result = ModelResult::Unavailable;
      }
      if (result == ModelResult::Applied && !InstallEyeHooks())
        result = ModelResult::Unavailable;
    }
    if (result == ModelResult::Applied) {
      {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (request.model)
          eyeModels[request.target.uid] = {request.target, request.model};
        else
          eyeModels.erase(request.target.uid);
      }
      CallMethod<0x4bf9e0, CTCGraphicAppearance *, unsigned int>(appearance, refreshGraphics | clearPrimitives);
      if (request.model == noEyes)
        LogInfo("Eyes hidden");
      else
        LogInfo("Eye model %u", request.model);
    } else {
      LogWarning("Unable to use eye model %u (result %d)", request.model,
                 static_cast<int>(result));
    }
    finishRequest(result == ModelResult::Applied && !request.model ? ModelResult::None : result);
    return;
  }

  if (request.hair) {
    if (!ApplyHair(thing, request.hair))
      LogWarning("Unable to apply hero hairstyle %s", request.hair);
    finishRequest(ModelResult::None);
    return;
  }

  bool animated = true;
  auto *appearance = request.item ? ItemAppearance(thing, animated) : AnimatedAppearance(thing);
  if (!appearance || (!request.hero && thing == hero)) {
    finishRequest(ModelResult::Unavailable);
    return;
  }
  const auto source = Field<unsigned int>(appearance, 0x44);
  if (request.model == source)
    request.model = 0;
  const bool npc = request.hero && request.model && NpcModels::Find(request.model) &&
                   FableBody::CompatibleModels(true, source).begin;
  if (request.model) {
    auto result = ModelResult::Applied;
    if (npc)
      result = ValidateModel(source, request.model, true,
                             NpcModels::Find(request.model)->beast ? Skeleton::Any
                                                                   : Skeleton::Humanoid);
    else if (request.item && !request.custom &&
        !FableItems::CanReplace(source, request.model, animated))
      result = ModelResult::Incompatible;
    else if (request.item || (request.custom && !request.hero))
      result = ValidateModel(source, request.model, animated);
    else if (!FableBody::CanReplace(request.hero, source, request.model))
      result = ModelResult::Incompatible;
    if (result == ModelResult::Pending) {
      // The game processes its bank loading queue between world updates.
      constexpr unsigned int maxLoadUpdates = 180;
      if (++request.attempts < maxLoadUpdates) {
        std::lock_guard<std::mutex> lock(stateMutex);
        pending.attempts = request.attempts;
        return;
      }
      result = ModelResult::Unavailable;
    }
    if (result != ModelResult::Applied || !(animated ? InstallBodyHook() : InstallStaticHook()) ||
        (npc && !WornHide::HideAll(true))) {
      if (result == ModelResult::Applied)
        result = ModelResult::Unavailable;
      finishRequest(result);
      LogWarning("Unable to preview body model %u for %u (result %d)",
                 request.model, source, static_cast<int>(result));
      return;
    }
    // before the first draw, the game keeps the animations it has built
    if (npc && !ModelFace::Install())
      LogWarning("The face of the model follows the hero's animations: the game code differs");
  }
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    auto it = previews.find(request.target.uid);
    if (it != previews.end() && it->second.target.thing == thing &&
        it->second.source == source) {
      it->second.desired = request.model;
      it->second.npc = npc;
    } else if (request.model) {
      previews[request.target.uid] = Preview{request.target, source, request.model, 0, npc};
      previewCount = previews.size();
    }
  }
  CallMethod<0x4bf9e0, CTCGraphicAppearance *, unsigned int>(appearance, refreshGraphics | clearPrimitives);
  if (request.hero)
    WornHide::HideAll(npc);
  finishRequest(request.model ? ModelResult::Applied : ModelResult::None);
}

} // namespace CharacterAppearance
