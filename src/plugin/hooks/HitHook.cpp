#include "HitHook.h"

#include "../../gui/log.h"
#include "../menu/MenuCommon.h"
#include <atomic>
#include <mutex>

namespace HitHook {

namespace {

// CThingCreatureBase::OnHit, called for the creature that was hit
constexpr uintptr_t onHit = 0x667D30;

using OnHitFn = void(__fastcall *)(CThing *, int, unsigned char *);
OnHitFn originalOnHit = nullptr;

constexpr size_t maxListeners = 4;
std::atomic<Listener> listeners[maxListeners];
// listeners come from the menu and from scripts
std::mutex mutex;
bool enabled = false;
bool failed = false;

void __fastcall OnHit(CThing *victim, int edx, unsigned char *params) {
  Hit hit{victim, params, edx, 0};
  hit.Pass();
}

bool Create() {
  if (originalOnHit)
    return true;
  if (!Memory::MemEquals(onHit, {0x83, 0xec, 0x18, 0x53, 0x57, 0xc7, 0x44, 0x24}))
    return false;
  return MH_CreateHook(reinterpret_cast<void *>(onHit), reinterpret_cast<void *>(&OnHit),
                       reinterpret_cast<void **>(&originalOnHit)) == MH_OK;
}

} // namespace

void Hit::Pass() {
  while (next < maxListeners) {
    if (const Listener listener = listeners[next++].load()) {
      listener(*this);
      return;
    }
  }
  originalOnHit(victim, edx, params);
}

bool Add(Listener listener) {
  std::lock_guard<std::mutex> lock(mutex);
  if (failed)
    return false;
  std::atomic<Listener> *free = nullptr;
  for (auto &slot : listeners) {
    if (slot.load() == listener)
      return true;
    if (!slot.load() && !free)
      free = &slot;
  }
  if (!free)
    return false;
  if (!enabled) {
    if (!Create() || MH_EnableHook(reinterpret_cast<void *>(onHit)) != MH_OK) {
      failed = true;
      LogWarning("Hit code does not match this Fable.exe, hits are not watched");
      return false;
    }
    enabled = true;
  }
  free->store(listener);
  return true;
}

void Remove(Listener listener) {
  std::lock_guard<std::mutex> lock(mutex);
  bool any = false;
  for (auto &slot : listeners) {
    if (slot.load() == listener)
      slot.store(nullptr);
    any = any || slot.load();
  }
  // only disabled: a thread may still be inside
  if (!any && enabled && MH_DisableHook(reinterpret_cast<void *>(onHit)) == MH_OK)
    enabled = false;
}

} // namespace HitHook
