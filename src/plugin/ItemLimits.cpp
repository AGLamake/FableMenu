#include "ItemLimits.h"

#include "ItemLimitRule.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include "../helper/InstallHook.h"
#include <atomic>

namespace ItemLimits {

namespace {

// CTCInventoryItem, the limit of an item by its definition
constexpr uintptr_t getLimit = 0x5D99F0;
// CItem::GetMaximumNumberOfItems and IsSlotFull
constexpr uintptr_t getSlotLimit = 0x5BD931;
constexpr uintptr_t isSlotFull = 0x5BDE50;
// CTCShop::GetCurrentBuyPrice, what the shop pays for some items
constexpr uintptr_t getSellPrice = 0x7742C0;

struct Slot {
  int item;
  int count;
};

using GetLimitFn = int(__fastcall *)(int);
using GetSlotLimitFn = int(__fastcall *)(Slot *, int);
using IsSlotFullFn = bool(__fastcall *)(Slot *, int);
using GetSellPriceFn = int(__fastcall *)(void *, int, int, int);
GetLimitFn originalLimit = nullptr;
GetSlotLimitFn originalSlotLimit = nullptr;
IsSlotFullFn originalSlotFull = nullptr;
GetSellPriceFn originalSellPrice = nullptr;

std::atomic<bool> raised{false};

bool Stacks(int item) {
  static int phial = 0, rose = 0;
  if (!phial) {
    CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
    if (!defs)
      return false;
    CCharString phialName((char *)"OBJECT_RESURRECTION_PHIAL");
    CCharString roseName((char *)"OBJECT_ROSE_BLACK_01");
    phial = defs->GetDefGlobalIndexFromName(&phialName);
    rose = defs->GetDefGlobalIndexFromName(&roseName);
  }
  return item > 0 && (item == phial || item == rose);
}

int Limit(int item, int own) { return raised ? ItemLimitRule::Limit(own, Stacks(item)) : own; }

int __fastcall GetLimit(int item) { return Limit(item, originalLimit(item)); }

int __fastcall GetSlotLimit(Slot *slot, int edx) {
  const int own = originalSlotLimit(slot, edx);
  return slot->count ? Limit(slot->item, own) : own;
}

// the game's own check is count == limit, so a slot above the limit isn't full
bool __fastcall IsSlotFull(Slot *slot, int) {
  return slot->count && slot->count >= Limit(slot->item, originalLimit(slot->item));
}

// the price of every item is the same, the game adds them up one by one
int __fastcall GetSellPrice(void *shop, int edx, int item, int count) {
  if (count <= 9999)
    return originalSellPrice(shop, edx, item, count);
  return ItemLimitRule::TotalPrice(originalSellPrice(shop, edx, item, 1), count);
}

bool CodeMatches() {
  return Memory::MemEquals(getLimit, {0xe8, 0xbb, 0xfa, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x09}) &&
         Memory::MemEquals(0x5D99FE, {0x8b, 0x40, 0x40, 0xc3}) &&
         Memory::MemEquals(getSlotLimit, {0x55, 0x8b, 0xec, 0x51, 0x83, 0x79, 0x04, 0x00}) &&
         Memory::MemEquals(isSlotFull, {0x55, 0x8b, 0xec, 0x51, 0x57, 0x8b, 0xf9, 0x83, 0x7f, 0x04, 0x00}) &&
         Memory::MemEquals(getSellPrice, {0x83, 0xec, 0x0c, 0x55, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04});
}

template <typename Fn> bool Hook(const char *name, uintptr_t target, Fn detour, Fn &original) {
  return InstallHook(name, reinterpret_cast<void *>(target), reinterpret_cast<void *>(detour),
                     reinterpret_cast<void **>(&original));
}

} // namespace

bool Install() {
  static bool tried = false, installed = false;
  if (tried)
    return installed;
  tried = true;
  installed = CodeMatches() && Hook("Item limit", getLimit, &GetLimit, originalLimit) &&
              Hook("Item slot limit", getSlotLimit, &GetSlotLimit, originalSlotLimit) &&
              Hook("Item slot check", isSlotFull, &IsSlotFull, originalSlotFull) &&
              Hook("Sell price", getSellPrice, &GetSellPrice, originalSellPrice);
  // the hooks that did get in are harmless while the limits aren't raised
  if (!installed)
    LogWarning("Item limit code does not match this Fable.exe, the limits stay");
  return installed;
}

bool Raised() { return raised; }

int Carried(int item) { return originalLimit ? Limit(item, originalLimit(item)) : 0; }

bool Set(bool raise) {
  const bool done = Install();
  raised = raise && done;
  return done;
}

} // namespace ItemLimits
