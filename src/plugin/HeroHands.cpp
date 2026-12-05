#include "HeroHands.h"

#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <atomic>

namespace HeroHands {

// Carryable objects without a weapon component. Weapons, shields and the
// lute are left out: in a hand slot the game treats them as a drawn weapon.
const Item items[] = {
    {"OBJECT_HAND_LAMP", "Lamp"},
    {"OBJECT_ROSE_RED_01", "Red Rose"},
    {"OBJECT_CHOCOLATE_BOX_01", "Chocolates"},
    {"OBJECT_TEDDY_BEAR_01", "Teddy Bear"},
    {"OBJECT_RAG_DOLL_01", "Rag Doll"},
    {"OBJECT_POCKET_WATCH", "Pocket Watch"},
    {"OBJECT_BOOK_STORY_01", "Book"},
    {"OBJECT_BEER_TANKARD", "Beer"},
    {"OBJECT_WINE_SKIN_01", "Wine Jug"},
    {"OBJECT_HEALTH_POTION", "Health Potion"},
    {"OBJECT_APPLE_GREEN_01", "Green Apple"},
    {"OBJECT_CARROT", "Carrot"},
    {"OBJECT_PIE_APPLE_01", "Apple Pie"},
    {"OBJECT_RED_MEAT_01", "Mutton"},
    {"OBJECT_MOONFISH", "Moonfish"},
    {"OBJECT_BANDIT_CHICKEN_ON_STICK_01", "Chicken on a Stick"},
    {"OBJECT_SPADE", "Spade"},
    {"OBJECT_TROPHY_HOBBE_HEAD_01", "Hobbe Head"},
    {"OBJECT_TROPHY_BALVERINE_HEAD", "Balverine Head"},
    {"OBJECT_TROPHY_TRADER_HEAD", "Trader's Head"},
    {"OBJECT_WASP_QUEEN_HEAD_01", "Wasp Queen Head"},
    {"OBJECT_TROPHY_THUNDER", "Thunder's Helmet"},
    {"OBJECT_TROPHY_MINION_HELMET_01", "Minion Skull"},
    {"OBJECT_TROPHY_UNDEAD_HAND_01", "Undead Warrior's Hand"},
    {"OBJECT_TROPHY_KRAKEN_TOOTH", "Kraken Tooth"},
    {"OBJECT_TROPHY_DRAGON_SCALE_01", "Dragon Scale"},
    {"OBJECT_TROPHY_GOLDEN_FISH_01", "Golden Fish"},
};
const int numItems = sizeof(items) / sizeof(items[0]);

namespace {

// frames the hands have to stay free before the item comes back
constexpr int settleFrames = 45;

enum Slot { RightHand, LeftHand, BothHands, SlotCount };
const char *slotNames[SlotCount] = {"CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND",
                                    "CARRY_SLOT_BOTH_HANDS"};

std::atomic<int> wanted{-1};
std::atomic<int> status{static_cast<int>(Status::Off)};

// touched only from the game thread
int slots[SlotCount] = {-1, -1, -1};
bool slotsResolved = false;
CIntelligentPointer *held = nullptr;
int shownItem = -1;
int freeFrames = 0;
std::atomic<CTCCarrying *> heroCarrying{nullptr};

using PutThingFn = void(__thiscall *)(CTCCarrying *, CThing *, int, bool);
using SaveStateFn = bool(__thiscall *)(CWorld *, const void *, bool);
PutThingFn originalPutThing = nullptr;
SaveStateFn originalSaveState = nullptr;

void SetStatus(Status value) { status.store(static_cast<int>(value)); }

CThing *Hero() {
  CPlayerManager *players = CMainGameComponent::Get()->GetPlayerManager();
  CPlayer *plr = players ? players->GetMainPlayer() : nullptr;
  return plr ? plr->GetCharacterThing() : nullptr;
}

CTCCarrying *HeroCarrying() {
  CThing *hero = Hero();
  return hero && hero->isThingAlive() ? (CTCCarrying *)hero->GetTC(TCI_CARRYING) : nullptr;
}

CThing *HeldThing() { return held ? **held : nullptr; }

bool ResolveSlots() {
  if (slotsResolved)
    return slots[RightHand] >= 0 && slots[LeftHand] >= 0;
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return false;
  for (int i = 0; i < SlotCount; ++i) {
    CCharString name(const_cast<char *>(slotNames[i]));
    slots[i] = defs->GetDefGlobalIndexFromName(&name);
  }
  slotsResolved = true;
  if (slots[RightHand] < 0 || slots[LeftHand] < 0)
    LogError("Unable to resolve hand slots");
  return slots[RightHand] >= 0 && slots[LeftHand] >= 0;
}

// the hand slots are the primary ones: whatever is in them counts as held
bool IsHandSlot(int slot) {
  return slot >= 0 && (slot == slots[RightHand] || slot == slots[LeftHand] ||
                       slot == slots[BothHands]);
}

// Takes the item out of the hand and kills it, so it never ends up loose in
// the world or in a save
void Release(CTCCarrying *carrying) {
  if (CThing *thing = HeldThing()) {
    if (carrying && carrying->GetThingInCarrySlot(slots[LeftHand]) == thing)
      carrying->RemoveThingInCarrySlot(slots[LeftHand], false);
    thing->Kill(false);
  }
  if (held)
    held->Set(nullptr);
  shownItem = -1;
  freeFrames = 0;
}

// CTCCarrying::PutThingInCarrySlot. The item has to go before the game puts
// a weapon or anything else into a hand, or it would count as the held thing.
void __fastcall PutThing(CTCCarrying *carrying, void *, CThing *thing, int slot, bool setUpWeapon) {
  if (held && carrying == heroCarrying.load(std::memory_order_relaxed) && IsHandSlot(slot)) {
    CThing *own = HeldThing();
    if (own && thing != own)
      Release(carrying);
  }
  originalPutThing(carrying, thing, slot, setUpWeapon);
}

// CWorld::SaveGameStateInternal, shared by manual saves and autosaves
bool __fastcall SaveState(CWorld *world, void *, const void *name, bool flag) {
  if (HeldThing())
    Release(HeroCarrying());
  return originalSaveState(world, name, flag);
}

bool InstallHook(uintptr_t address, void *detour, void **original) {
  auto *entry = reinterpret_cast<void *>(address);
  if (MH_CreateHook(entry, detour, original) != MH_OK)
    return false;
  if (MH_EnableHook(entry) == MH_OK)
    return true;
  MH_RemoveHook(entry);
  *original = nullptr;
  return false;
}

bool InstallHooks() {
  static bool failed = false;
  if (originalPutThing && originalSaveState)
    return true;
  if (failed)
    return false;
  if (!originalPutThing &&
      (!Memory::MemEquals(0x6A1F80, {0x83, 0xec, 0x0c, 0x53, 0x8b, 0x5c, 0x24, 0x18, 0x55, 0x56}) ||
       !InstallHook(0x6A1F80, reinterpret_cast<void *>(&PutThing),
                    reinterpret_cast<void **>(&originalPutThing))))
    failed = true;
  if (!failed && !originalSaveState &&
      (!Memory::MemEquals(0x49F4C0, {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x81, 0xec, 0xcc, 0, 0, 0}) ||
       !InstallHook(0x49F4C0, reinterpret_cast<void *>(&SaveState),
                    reinterpret_cast<void **>(&originalSaveState))))
    failed = true;
  if (failed)
    LogWarning("Hand slot code does not match this Fable.exe, the left hand item is disabled");
  return !failed;
}

bool HandsFree(CThing *hero, CTCCarrying *carrying) {
  for (int slot : {slots[RightHand], slots[LeftHand], slots[BothHands]}) {
    if (slot >= 0 && carrying->GetThingInCarrySlot(slot))
      return false;
  }
  return !carrying->IsCarryingWeapon(hero);
}

bool Give(CThing *hero, CTCCarrying *carrying, int item) {
  const int id = CThing::GetThingID(const_cast<char *>(items[item].object));
  if (id <= 0) {
    LogWarning("Hand item %s not found", items[item].object);
    return false;
  }
  CVector pos = *hero->GetPosition();
  CThing *thing = CreateThing(id, &pos, 0, 0, 0, (char *)"obj");
  if (!thing)
    return false;
  if (!thing->HasTC(TCI_CARRYABLE) || thing->HasTC(TCI_WEAPON)) {
    LogWarning("Hand item %s can't be carried as a prop", items[item].object);
    thing->Kill(false);
    return false;
  }
  carrying->AddThingInCarrySlot(thing, slots[LeftHand], false);
  if (carrying->GetThingInCarrySlot(slots[LeftHand]) != thing) {
    thing->Kill(false);
    return false;
  }
  if (!held)
    held = new CIntelligentPointer(thing);
  else
    held->Set(thing);
  shownItem = item;
  LogInfo("Hand item %s shown", items[item].object);
  return true;
}

} // namespace

void Request(int item) {
  if (item >= numItems)
    return;
  wanted.store(item < 0 ? -1 : item);
  SetStatus(item < 0 ? Status::Off : Status::Waiting);
}

int Requested() { return wanted.load(); }
Status GetStatus() { return static_cast<Status>(status.load()); }

void Update(CWorld *wrld) {
  if (!wrld || wrld->isLoadSave()) {
    // the old world goes away with the item, nothing to restore
    if (held)
      held->Set(nullptr);
    heroCarrying.store(nullptr);
    shownItem = -1;
    freeFrames = 0;
    wanted.store(-1);
    SetStatus(Status::Off);
    return;
  }
  if (wrld->isLoadRegion()) {
    if (HeldThing())
      Release(HeroCarrying());
    return;
  }

  CThing *hero = Hero();
  CTCCarrying *carrying = HeroCarrying();
  heroCarrying.store(carrying);
  const int item = wanted.load();
  CThing *thing = HeldThing();
  if (thing && (!carrying || item != shownItem ||
                carrying->GetThingInCarrySlot(slots[LeftHand]) != thing)) {
    Release(carrying);
    thing = nullptr;
  }
  // a failure stays shown until the next choice
  if (item < 0)
    return;
  if (!ResolveSlots() || !InstallHooks()) {
    wanted.store(-1);
    SetStatus(Status::Unavailable);
    return;
  }
  if (thing) {
    SetStatus(Status::Shown);
    return;
  }

  CGameScriptInterface *script = wrld->GetScriptInterface();
  if (!carrying || !HandsFree(hero, carrying) || (script && script->IsInCutscene())) {
    freeFrames = 0;
    SetStatus(Status::Waiting);
    return;
  }
  if (++freeFrames < settleFrames)
    return;
  if (!Give(hero, carrying, item)) {
    wanted.store(-1);
    SetStatus(Status::Failed);
    return;
  }
  SetStatus(Status::Shown);
}

} // namespace HeroHands
