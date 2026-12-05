#include "CharacterAppearance.h"

#include "BodyModels.h"
#include "../core.h"
#include "../fable/GameDefinitionManager.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../minhook/include/MinHook.h"
#include "../utils/MemoryMgr.h"
#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace CharacterAppearance {
namespace {

constexpr uintptr_t animatedMeshVtable = 0x126acdc;
constexpr uintptr_t drawAnimatedMesh = 0x77b350;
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
};

struct Preview {
  Target target;
  unsigned int source;
  unsigned int desired;
  unsigned int rendered = 0;
};

std::mutex stateMutex;
Request pending;
std::unordered_map<uint64_t, Preview> previews;

using DrawMesh = bool(__thiscall *)(void *, CTCGraphicAppearance *, void *);
DrawMesh originalDraw = nullptr;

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

CTCGraphicAppearance *AnimatedAppearance(CThing *thing) {
  if (!IsLive(thing))
    return nullptr;
  auto *mesh = thing->GetTC(TCI_GRAPHIC_APPEARANCE_BASIC_COMPONENT);
  if (!mesh || Field<uintptr_t>(mesh, 0) != animatedMeshVtable)
    return nullptr;
  return static_cast<CTCGraphicAppearance *>(
      static_cast<void *>(thing->GetTC(TCI_GRAPHIC_APPEARANCE_NEW)));
}

bool __fastcall DrawBody(void *mesh, void *, CTCGraphicAppearance *appearance,
                         void *drawInfo) {
  // The draw interface is the secondary base at +0xc. Its owner is at +4
  // in the complete component.
  auto *thing = Field<CThing *>(static_cast<unsigned char *>(mesh) - 0xc, 4);
  const auto target = Identify(thing);
  auto &bankIndex = Field<unsigned int>(appearance, 0x44);
  unsigned int replacement = 0;
  bool refresh = false;
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    auto it = previews.find(target.uid);
    if (it != previews.end() && it->second.target.thing == thing) {
      auto &preview = it->second;
      replacement = preview.source == bankIndex ? preview.desired : 0;
      refresh = preview.rendered != replacement;
      preview.rendered = replacement;
      if (!replacement)
        previews.erase(it);
    }
  }

  if (!replacement && !refresh)
    return originalDraw(mesh, appearance, drawInfo);

  auto &reason = Field<unsigned int>(drawInfo, 0x1c);
  const auto savedReason = reason;
  const auto savedIndex = bankIndex;
  // Reason 4 rebuilds mesh graphics, including when restoring the original.
  if (refresh)
    reason = refreshGraphics;
  if (replacement)
    bankIndex = replacement;
  const bool drawn = originalDraw(mesh, appearance, drawInfo);
  bankIndex = savedIndex;
  reason = savedReason;
  if (refresh)
    LogInfo("Body model %u -> %u", savedIndex, replacement ? replacement : savedIndex);
  return drawn;
}

bool InstallBodyHook() {
  if (originalDraw)
    return true;
  if (!Memory::MemEquals(drawAnimatedMesh, {0x81, 0xec, 0xdc, 0, 0, 0, 0x53, 0x55}) ||
      !Memory::MemEquals(0x77b458, {0x8b, 0x46, 0x44, 0x51, 0x8b, 0x4c, 0x24, 0x5c}))
    return false;
  auto *entry = reinterpret_cast<void *>(drawAnimatedMesh);
  if (MH_CreateHook(entry, reinterpret_cast<void *>(&DrawBody),
                    reinterpret_cast<void **>(&originalDraw)) != MH_OK)
    return false;
  if (MH_EnableHook(entry) == MH_OK)
    return true;
  MH_RemoveHook(entry);
  originalDraw = nullptr;
  return false;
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

unsigned int PreviewModel(CThing *thing) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  const auto it = previews.find(target.uid);
  return it != previews.end() && it->second.target.thing == thing
      ? it->second.desired : 0;
}

bool RequestModel(CThing *thing, unsigned int model, bool hero) {
  const auto target = Identify(thing);
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!target.uid || pending.target.thing)
    return false;
  pending = {target, model, hero, nullptr};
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

void Update(CThing *hero, bool loading, CThing *(*findNpc)(CThing *)) {
  Request request;
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    request = pending;
    pending = {};
    if (!hero)
      previews.clear();
    if (loading) {
      for (auto &entry : previews)
        entry.second.desired = 0;
    }
  }
  if (!hero || loading || !request.target.thing)
    return;

  CThing *thing = request.hero
      ? hero : findNpc(request.target.thing);
  if (thing != request.target.thing || Identify(thing).uid != request.target.uid ||
      !IsLive(thing))
    return;

  if (request.hair) {
    if (!ApplyHair(thing, request.hair))
      LogWarning("Unable to apply hero hairstyle %s", request.hair);
    return;
  }

  auto *appearance = AnimatedAppearance(thing);
  if (!appearance || (!request.hero && thing == hero))
    return;
  const auto source = Field<unsigned int>(appearance, 0x44);
  if (request.model && (!FableBody::CanReplace(request.hero, source, request.model) ||
                        !InstallBodyHook())) {
    LogWarning("Unable to preview body model %u for %u", request.model, source);
    return;
  }
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    auto it = previews.find(request.target.uid);
    if (it != previews.end() && it->second.target.thing == thing &&
        it->second.source == source) {
      it->second.desired = request.model;
    } else if (request.model) {
      previews[request.target.uid] = Preview{request.target, source, request.model};
    }
  }
  CallMethod<0x4bf9e0, CTCGraphicAppearance *, unsigned int>(appearance, refreshGraphics | clearPrimitives);
}

} // namespace CharacterAppearance
