#include "HeroHands.h"

#include "menu/MenuCommon.h"
#include "CharacterAppearance.h"
#include "GameFlow.h"
#include "../gui/log.h"
#include "../helper/InstallHook.h"
#include <atomic>
#include <cstring>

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

// Graphic of the shield objects, all static meshes like the spade that carries them
const Look shields[] = {
    {8023, "ap_shield_nostro", "Nostro's Shield"},           // OBJECT_NOSTRO_SHIELD_01
    {8019, "ap_shield_thunder", "Thunder's Shield"},         // OBJECT_RIVAL_HERO_THUNDER_SHIELD
    {7672, "ap_shield_jack", "Jack of Blades' Shield"},      // OBJECT_JACK_OF_BLADES_SHIELD
    {5599, "ap_shield_ceremonial", "Ceremonial Shield"},     // OBJECT_CEREMONIAL_SHIELD
    {5603, "ap_shield_skeleton", "Skeleton Ceremonial Shield"}, // OBJECT_CEREMONIAL_SKELETON_SHIELD
};
const int numShields = sizeof(shields) / sizeof(shields[0]);

// shown the same way: the objects themselves count as weapons in a hand
const Look props[] = {
    {8046, "ap_prop_lute", "Lute"},       // OBJECT_LUTE
    {8047, "ap_prop_pan", "Frying Pan"},  // OBJECT_FRYING_PAN
};
const int numProps = sizeof(props) / sizeof(props[0]);

namespace {

// frames the hands have to stay free before the item comes back
constexpr int settleFrames = 45;

// A shield or a weapon is shown on this prop: in the hand the game only sees
// a spade, and the mesh is swapped when it is drawn.
constexpr const char *lookCarrier = "OBJECT_SPADE";

// item index in the low byte and the mesh above it, so the menu changes both at once
constexpr int Choice(int item, unsigned int mesh) {
  return item < 0 ? -1 : item | static_cast<int>(mesh << 8);
}
constexpr int ChoiceItem(int choice) { return choice < 0 ? -1 : choice & 0xff; }
constexpr unsigned int ChoiceMesh(int choice) {
  return choice < 0 ? 0 : static_cast<unsigned int>(choice) >> 8;
}
static_assert(ChoiceMesh(Choice(3, 8023)) == 8023 && ChoiceItem(Choice(3, 8023)) == 3,
              "Choice keeps the item and the mesh");

enum Slot { RightHand, LeftHand, BothHands, SlotCount };
const char *slotNames[SlotCount] = {"CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND",
                                    "CARRY_SLOT_BOTH_HANDS"};

std::atomic<int> wanted{-1};
std::atomic<int> status{static_cast<int>(Status::Off)};

// touched only from the game thread
int slots[SlotCount] = {-1, -1, -1};
bool slotsResolved = false;
CIntelligentPointer *held = nullptr;
int shownChoice = -1;
int freeFrames = 0;
enum class LookState { None, Request, Wait };
LookState lookState = LookState::None;
std::atomic<CTCCarrying *> heroCarrying{nullptr};

using PutThingFn = void(__thiscall *)(CTCCarrying *, CThing *, int, bool);
PutThingFn originalPutThing = nullptr;

using ReturnItemFn = int(__thiscall *)(void *);
ReturnItemFn originalReturnItem = nullptr;

void SetStatus(Status value) { status.store(static_cast<int>(value)); }

CThing *Hero() { return Game::Hero(); }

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
  shownChoice = -1;
  freeFrames = 0;
  lookState = LookState::None;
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

// Gives an item back to the inventory it came from. Drawing a weapon does that to
// whatever is in the hand without checking that there is an inventory.
int __fastcall ReturnItem(void *item) {
  if (!*reinterpret_cast<void **>(static_cast<char *>(item) + 0x10))
    return 0;
  return originalReturnItem(item);
}

void BeforeSave() {
  if (HeldThing())
    Release(HeroCarrying());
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
  if (originalPutThing && GameFlow::WatchSaves(&BeforeSave))
    return true;
  if (failed)
    return false;
  if (!originalPutThing &&
      (!Memory::MemEquals(0x6A1F80, {0x83, 0xec, 0x0c, 0x53, 0x8b, 0x5c, 0x24, 0x18, 0x55, 0x56}) ||
       !InstallHook(0x6A1F80, reinterpret_cast<void *>(&PutThing),
                    reinterpret_cast<void **>(&originalPutThing))))
    failed = true;
  if (!failed && !GameFlow::WatchSaves(&BeforeSave))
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
  LogInfo("Hand item %s shown", items[item].object);
  return true;
}

int CarrierIndex() {
  static int index = -2;
  if (index == -2) {
    index = -1;
    for (int i = 0; i < numItems; ++i) {
      if (!strcmp(items[i].object, lookCarrier))
        index = i;
    }
  }
  return index;
}

// The mesh request goes through the appearance queue, which takes one request
// at a time, so keep asking until it is taken and then wait for the result.
// Returns false once the mesh can't be used.
bool UpdateLook(CThing *thing, unsigned int mesh) {
  using CharacterAppearance::ModelResult;
  switch (lookState) {
  case LookState::Request:
    if (CharacterAppearance::RequestItemModel(thing, mesh, true))
      lookState = LookState::Wait;
    return true;
  case LookState::Wait:
    switch (CharacterAppearance::LastModelResult(thing)) {
    case ModelResult::Pending:
      return true;
    case ModelResult::Applied:
    case ModelResult::None:
      lookState = LookState::None;
      return true;
    default:
      LogWarning("Hand item mesh %u can't be used", mesh);
      return false;
    }
  default:
    return true;
  }
}

} // namespace

void GuardItems() {
  if (!Memory::MemEquals(0x5D8E50, {0x8b, 0xc1, 0x8b, 0x48, 0x10, 0x8b, 0x40, 0x04, 0x8b, 0x11})) {
    LogWarning("Item code does not match this Fable.exe");
    return;
  }
  ::InstallHook("ReturnItem", reinterpret_cast<void *>(0x5D8E50), reinterpret_cast<void *>(&ReturnItem),
                reinterpret_cast<void **>(&originalReturnItem));
}

void Request(int item) {
  if (item >= numItems)
    return;
  wanted.store(Choice(item, 0));
  SetStatus(item < 0 ? Status::Off : Status::Waiting);
}

void RequestLook(unsigned int mesh) {
  const int carrier = CarrierIndex();
  // the packed choice has to stay positive
  if (!mesh || carrier < 0 || mesh > 0x7fffff)
    return;
  wanted.store(Choice(carrier, mesh));
  SetStatus(Status::Waiting);
}

int Requested() {
  const int choice = wanted.load();
  return ChoiceMesh(choice) ? -1 : ChoiceItem(choice);
}

unsigned int RequestedLook() { return ChoiceMesh(wanted.load()); }
Status GetStatus() { return static_cast<Status>(status.load()); }

void Update(CWorld *wrld) {
  if (!wrld || wrld->isLoadSave()) {
    // the old world goes away with the item, nothing to restore
    if (held)
      held->Set(nullptr);
    heroCarrying.store(nullptr);
    shownChoice = -1;
    freeFrames = 0;
    lookState = LookState::None;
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
  const int choice = wanted.load();
  const int item = ChoiceItem(choice);
  CThing *thing = HeldThing();
  if (thing && (!carrying || choice != shownChoice ||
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
    if (!UpdateLook(thing, ChoiceMesh(choice))) {
      Release(carrying);
      wanted.store(-1);
      SetStatus(Status::Failed);
      return;
    }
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
  shownChoice = choice;
  lookState = ChoiceMesh(choice) ? LookState::Request : LookState::None;
  SetStatus(Status::Shown);
}

} // namespace HeroHands
