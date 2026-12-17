#include "WornHide.h"

#include "GiveAllItems.h"
#include "WornHideRule.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include "../minhook/include/MinHook.h"
#include <atomic>
#include <unordered_map>

namespace WornHide {

namespace {

using WornHideRule::Entry;
using WornHideRule::Hide;

// CTCHeroAttachableAppearanceModifiers: which modifiers cover which, the body
// materials they hide, and the meshes to draw. The game runs them in this order
// when the modifiers have changed.
constexpr uintptr_t updateHiddenModifiers = 0x706040;
constexpr uintptr_t updateHiddenMaterials = 0x706510;
constexpr uintptr_t updateGraphics = 0x7070d0;
// the frame counter the game writes to FrameLastChanged
constexpr uintptr_t frameCounter = 0x13b89bc;

// fields of the component
constexpr int frameLastChanged = 0x10;
constexpr int flags = 0x14;
constexpr unsigned char changedFlag = 1;
constexpr int modifierLists = 0x30;
constexpr int listSize = 12;

using UpdateFn = void(__thiscall *)(void *);
UpdateFn originalModifiers = nullptr;
UpdateFn originalMaterials = nullptr;
UpdateFn originalGraphics = nullptr;

std::atomic<unsigned> hiddenMask{0};
std::atomic<bool> hiddenAll{false};
// the component of the hero, the only one that is changed
std::atomic<void *> heroComponent{nullptr};
// definition index -> Part; filled once, then only read
std::unordered_map<int, int> partOfDef;
std::atomic<bool> tableReady{false};

template <class T>
T &Field(void *object, int offset) {
  return *reinterpret_cast<T *>(static_cast<unsigned char *>(object) + offset);
}

int PartOf(int def) {
  const auto found = partOfDef.find(def);
  return found == partOfDef.end() ? WornHideRule::none : found->second;
}

// the entries of one list and where the list keeps its end, false if the
// lists don't look right
bool ListRange(void *component, int list, Entry *&first, Entry **&last) {
  auto *lists = Field<unsigned char *>(component, modifierLists);
  auto *end = Field<unsigned char *>(component, modifierLists + 4);
  if (!lists || end - lists < listSize * (list + 1))
    return false;
  auto *entries = lists + listSize * list;
  first = *reinterpret_cast<Entry **>(entries);
  last = reinterpret_cast<Entry **>(entries + 4);
  return first && *last >= first;
}

// false when the game is to see its list as it is
bool Changes(void *component, unsigned mask, Entry *&first, Entry **&last) {
  return mask && component == heroComponent.load(std::memory_order_relaxed) &&
         tableReady.load(std::memory_order_acquire) &&
         ListRange(component, WornHideRule::clothesList, first, last);
}

void Run(UpdateFn original, void *component, Hide how) {
  const unsigned mask = hiddenMask.load(std::memory_order_relaxed);
  Entry *first = nullptr;
  Entry **last = nullptr;
  if (!Changes(component, mask, first, last)) {
    original(component);
    return;
  }
  // the entries are put back as soon as the game is done, so the inventory,
  // the stats and the save never see them changed
  WornHideRule::Blanked<int (*)(int)> blanked(first, *last, mask, PartOf, how);
  original(component);
}

// A piece that is gone for these two does not cover the pieces under it and
// the hair, and its body materials are not hidden: the body shows in its place.
void __fastcall HookModifiers(void *component, void *) {
  Run(originalModifiers, component, Hide::asAbsent);
}

void __fastcall HookMaterials(void *component, void *) {
  const unsigned mask = hiddenMask.load(std::memory_order_relaxed);
  Entry *first = nullptr;
  Entry **last = nullptr;
  if (!Changes(component, mask, first, last)) {
    originalMaterials(component);
    return;
  }
  WornHideRule::Removed<int (*)(int)> removed(first, *last, mask, PartOf);
  originalMaterials(component);
}

int AnyPart(int) { return WornHideRule::head; }

// leaves out every entry of the list and of those after it
void RunWithout(void *component, int list) {
  Entry *first = nullptr;
  Entry **last = nullptr;
  if (list == WornHideRule::lists || !ListRange(component, list, first, last)) {
    originalGraphics(component);
    return;
  }
  WornHideRule::Blanked<int (*)(int)> blanked(first, *last, WornHideRule::Bit(WornHideRule::head),
                                              AnyPart, Hide::asNotRendered);
  RunWithout(component, list + 1);
}

// the meshes of a piece that is not rendered are not collected
void __fastcall HookGraphics(void *component, void *) {
  if (hiddenAll.load() && component == heroComponent.load(std::memory_order_relaxed))
    RunWithout(component, 0);
  else
    Run(originalGraphics, component, Hide::asNotRendered);
}

bool InstallHook(uintptr_t address, void *detour, UpdateFn &original) {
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

bool Install() {
  if (!Available())
    return false;
  return InstallHook(updateHiddenModifiers, reinterpret_cast<void *>(&HookModifiers), originalModifiers) &&
         InstallHook(updateHiddenMaterials, reinterpret_cast<void *>(&HookMaterials), originalMaterials) &&
         InstallHook(updateGraphics, reinterpret_cast<void *>(&HookGraphics), originalGraphics);
}

int PartOfKind(GiveKind kind) {
  switch (kind) {
  case kindHead: return WornHideRule::head;
  case kindTorso: return WornHideRule::torso;
  case kindHands: return WornHideRule::hands;
  case kindLegs: return WornHideRule::legs;
  case kindFeet: return WornHideRule::feet;
  default: return WornHideRule::none;
  }
}

// The game's clothing list is the one the menu gives out; a piece it doesn't
// list is never hidden.
void BuildTable() {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return;
  for (const GiveItemSpec &item : giveItems) {
    const int part = PartOfKind(item.kind);
    if (!part)
      continue;
    CCharString name((char *)item.name);
    const int def = defs->GetDefGlobalIndexFromName(&name);
    if (def > 0)
      partOfDef[def] = part;
  }
  tableReady.store(!partOfDef.empty(), std::memory_order_release);
  LogInfo("Worn clothing: %d definitions known", static_cast<int>(partOfDef.size()));
}

// Has the game run its three updates again, as it does when a piece is put on.
void Refresh(void *component) {
  Field<unsigned char>(component, flags) |= changedFlag;
  Field<unsigned int>(component, frameLastChanged) = *reinterpret_cast<unsigned int *>(frameCounter);
}

} // namespace

bool Available() {
  static const bool matches =
      Memory::MemEquals(updateHiddenModifiers, {0x83, 0xEC, 0x34, 0x53, 0x55, 0x56, 0x8B, 0xE9}) &&
      Memory::MemEquals(updateHiddenMaterials, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x18}) &&
      Memory::MemEquals(updateGraphics, {0x83, 0xEC, 0x4C, 0x53, 0x55, 0x56, 0x57, 0x8B, 0xF9}) &&
      Memory::MemEquals(0x707ad0, {0x56, 0x8B, 0xF1, 0x8A, 0x46, 0x14, 0xA8, 0x01});
  return matches;
}

bool Hidden(int part) {
  return hiddenMask.load() & WornHideRule::Bit(part);
}

bool Set(int part, bool hide) {
  const unsigned bit = WornHideRule::Bit(part);
  if (!bit)
    return false;
  if (hide && !Install()) {
    LogError("Unable to hook the hero's worn clothing");
    return false;
  }
  if (hide)
    hiddenMask.fetch_or(bit);
  else
    hiddenMask.fetch_and(~bit);
  return true;
}

bool HideAll(bool hide) {
  if (hide && !Install()) {
    LogError("Unable to hook the hero's worn clothing");
    return false;
  }
  hiddenAll.store(hide);
  return true;
}

void Update(CThing *hero, bool loading) {
  static unsigned applied = 0;
  // a region or a save brings a new component, which gets built the usual way first
  if (loading || !hero) {
    heroComponent.store(nullptr);
    applied = 0;
    return;
  }
  if (!originalGraphics)
    return;
  if (!tableReady.load())
    BuildTable();
  void *component = hero->HasTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS)
      ? hero->GetTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS)
      : nullptr;
  if (component != heroComponent.load()) {
    heroComponent.store(component);
    applied = 0;
  }
  const unsigned mask = hiddenMask.load() | (hiddenAll.load() ? WornHideRule::allBit : 0);
  if (component && mask != applied) {
    Refresh(component);
    applied = mask;
  }
}

} // namespace WornHide
