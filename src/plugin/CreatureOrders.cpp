/** Orders to a character: go to a point, do something there. */
#include "CreatureOrders.h"
#include "Bodyguards.h"
#include "Possession.h"
#include "ThingTransform.h"
#include "WorldActions.h"
#include "menu/MenuCommon.h"
#include "ui/Strings.h"
#include "../fable/CreatureActions/ActionPlayAnimation.h"
#include "../fable/Pointer.h"
#include "../fable/Thing.h"
#include "../fable/ThingComponents/CreatureModeManager.h"
#include "../fable/ThingComponents/ScriptedControl.h"
#include "../fable/World.h"
#include "../gui/log.h"
#include <memory>
#include <mutex>
#include <vector>

namespace CreatureOrders {
namespace {

using OrderRule::Deed;
using OrderRule::End;
using OrderRule::Kind;
using OrderRule::Stage;

// CActionMoveTo of CTCScriptedControl
constexpr uintptr_t makeMoveTo = 0x7E71D0;
constexpr unsigned int moveToSize = 0x50;
// CActionWait has its constructor written out wherever the game makes one
constexpr uintptr_t waitTable = 0x128D760;
constexpr uintptr_t waitUpdate = 0x712240;
constexpr uintptr_t addAction = 0x7137D0;
constexpr uintptr_t cleanupAll = 0x713630;
constexpr uintptr_t makePlayAnimation = 0x9034F0;
// CThingCreatureBase
constexpr uintptr_t hasAnim = 0x662C70;
constexpr uintptr_t animWithFilter = 0x662EF0;
constexpr uintptr_t isActing = 0x6622A0;
constexpr uintptr_t finishAction = 0x662650;
constexpr uintptr_t drawMelee = 0x6649C0;
constexpr uintptr_t sheatheAll = 0x6647F0;
// NCreatureMode::RemoveMovementBlockingModes: gets up, wakes up and so on
constexpr uintptr_t freeToMove = 0x85F600;
// CModeSitFloor and the action that begins it
constexpr uintptr_t makeSitFloor = 0x73FF70;
constexpr unsigned int sitFloorSize = 0x38;
constexpr uintptr_t makeSitDown = 0x8AB9D0;
constexpr int sitGroupName = 0x30, sitGroupCrc = 0x34;
constexpr auto sitFloor = static_cast<NCreatureMode::EMode>(10);
// CDefStringTable::GetStringCRC and the table
constexpr uintptr_t stringCrc = 0x9D4A20, stringTable = 0x13CA828;
constexpr uintptr_t assignString = 0x99EFB0;
// CCountedPointer::Reset, operator delete
constexpr uintptr_t holdCounted = 0x668D90;
constexpr uintptr_t gameDelete = 0xBFE9BC;
// CTCCreatureModeManager
constexpr uintptr_t removeMode = 0x73ABA0;
constexpr uintptr_t isModeActive = 0x73A8A0;

// CAnimFilterNoGroup, CAnimFilterAnyGroup: nothing in them but the table
const uintptr_t noGroup = 0x122FFDC, anyGroup = 0x127261C;

// CTCScriptedControl
constexpr int controlList = 0x14, controlLocked = 0x18, controlPriority = 0x1C;
// EScriptAIPriority, above every doing of a brain
constexpr int highestPriority = 4;
constexpr int listLimit = 64;
// its CActionBase
constexpr int actionActivated = 0x8, actionTerminated = 0x9;

// CThingCreatureBase
constexpr int creatureDef = 0xE0, creatureModes = 0x134, creatureBrain = 0x1A8;
constexpr int defMelee = 0xD8;
constexpr int brainGroup = 0x38;
// CAnimationEntry
constexpr int entryGroup = 8;

constexpr float closeEnough = 1.0f;
// milliseconds of the world for the parts of an order that must not last
constexpr int settleTime = 2000, busyTime = 1200, actTime = 4000, playTime = 30000;
constexpr size_t ordersKept = 24, offersKept = 16;
constexpr DWORD offerLife = 1000;

struct Given {
  std::unique_ptr<CIntelligentPointer> thing;
  Order order;
  Stage stage = Stage::Settle;
  End end = End::None;
  // both owned by the list of the game, only compared
  void *step = nullptr, *wait = nullptr;
  int priority = 0;
  bool raised = false, sitting = false;
  // milliseconds in this stage
  int spent = 0;
  // the deed has been begun
  bool begun = false;
  OrderRule::Patience patience;
};

struct Known {
  std::unique_ptr<CIntelligentPointer> thing;
  Offer offer;
  DWORD at = 0;
  bool asked = false;
};

std::vector<Given> orders;
std::vector<Known> offers;
std::mutex mutex;
// a region was loaded in between
bool moved = false;

bool CodeMatches() {
  static const bool matches =
      Memory::MemEquals(makeMoveTo, {0x53, 0x56, 0x57, 0x8b, 0xf1, 0xe8, 0x16, 0x31, 0x1b, 0x00}) &&
      Memory::MemEquals(waitUpdate, {0x8b, 0x41, 0x10, 0x40, 0x89, 0x41, 0x10, 0x8b, 0xd0, 0x8b}) &&
      *reinterpret_cast<const uintptr_t *>(waitTable + 4) == waitUpdate &&
      Memory::MemEquals(addAction, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x8b, 0x03, 0x56, 0x57, 0x8b}) &&
      Memory::MemEquals(cleanupAll, {0x8b, 0x41, 0x14, 0x56, 0x8d, 0x71, 0x14, 0x39, 0x00, 0x74}) &&
      Memory::MemEquals(makePlayAnimation, {0x56, 0x8b, 0xf1, 0xe8, 0xf8, 0x6d, 0x09, 0x00, 0x33, 0xc0}) &&
      Memory::MemEquals(hasAnim, {0x51, 0x8b, 0x49, 0x70, 0x53, 0x56, 0x8d, 0x44, 0x24, 0x08}) &&
      Memory::MemEquals(isActing, {0x8b, 0x81, 0x00, 0x01, 0x00, 0x00, 0x85, 0xc0, 0x74, 0x0d}) &&
      Memory::MemEquals(finishAction, {0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x00, 0x01, 0x00, 0x00, 0x85}) &&
      Memory::MemEquals(freeToMove, {0x51, 0xf7, 0x41, 0x24, 0x00, 0x00, 0x02, 0x00, 0x0f, 0x84}) &&
      // CAIBrain::ForceReset, the brain is idle by the time it has been through
      Memory::MemEquals(0x88BA40, {0x53, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x38, 0x32, 0xdb, 0x85});
  return matches;
}

bool WeaponCodeMatches() {
  static const bool matches =
      Memory::MemEquals(drawMelee, {0x56, 0x8b, 0xf1, 0x8b, 0x06, 0xff, 0x90, 0x34, 0x01, 0x00}) &&
      Memory::MemEquals(sheatheAll, {0x83, 0xec, 0x10, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0xff, 0x90});
  return matches;
}

bool SitCodeMatches() {
  static const bool matches =
      Memory::MemEquals(animWithFilter, {0x51, 0x53, 0x55, 0x56, 0x57, 0x8b, 0xd9, 0x8b, 0x4b, 0x70}) &&
      Memory::MemEquals(makeSitFloor, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x50, 0x8b, 0xf1, 0xe8}) &&
      Memory::MemEquals(makeSitDown, {0x83, 0xec, 0x08, 0x8b, 0x54, 0x24, 0x0c, 0x56, 0x57, 0x6a}) &&
      Memory::MemEquals(stringCrc, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x83, 0xfe, 0xff, 0x75, 0x06}) &&
      Memory::MemEquals(assignString, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1, 0x3b, 0xfe}) &&
      Memory::MemEquals(holdCounted, {0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x04, 0x85, 0xc0, 0x74, 0x1c}) &&
      Memory::MemEquals(isModeActive, {0x55, 0x56, 0x8b, 0xe9, 0x57, 0x8b, 0x7d, 0x0c, 0x8b, 0x37}) &&
      Memory::MemEquals(removeMode, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57, 0x8b, 0xf9});
  return matches;
}

template <typename T> T &At(void *object, int offset) {
  return *reinterpret_cast<T *>(reinterpret_cast<char *>(object) + offset);
}

CTCScriptedControl *Control(CThing *creature) {
  return creature->HasTC(TCI_SCRIPTED_CONTROL)
             ? reinterpret_cast<CTCScriptedControl *>(creature->GetTC(TCI_SCRIPTED_CONTROL))
             : nullptr;
}

CTCCreatureModeManager *Modes(CThing *creature) {
  return creature->HasTC(TCI_ENTITY_MODE_MANAGER)
             ? static_cast<CTCCreatureModeManager *>(creature->GetTC(TCI_ENTITY_MODE_MANAGER))
             : nullptr;
}

bool Acting(CThing *creature) { return CallMethodAndReturn<bool, isActing, CThing *>(creature); }

// the game reads the definition of the looks without checking it is there
bool AskAnim(CThing *creature, const CCharString *name, const uintptr_t *filter) {
  __try {
    return CallMethodAndReturn<bool, hasAnim, CThing *, const CCharString *, const uintptr_t *>(creature, name, filter);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

// An animation that is missing sends the game past the end of its table
bool HasAnim(CThing *creature, const char *animation, const uintptr_t &filter) {
  // the current mode is asked for the kind of the animation
  if (!Modes(creature) || !At<void *>(creature, creatureModes))
    return false;
  CCharString name(const_cast<char *>(animation));
  return AskAnim(creature, &name, &filter);
}

const char *Animation(CThing *creature, const Deed &deed) {
  // an animation that sits is chosen whatever its group, like the game does
  const uintptr_t &filter = deed.kind == Kind::Sit ? anyGroup : noGroup;
  return OrderRule::AnimationOf(
      deed, [creature, &filter](const char *name) { return HasAnim(creature, name, filter); });
}

bool HasMelee(CThing *creature) {
  void *def = At<void *>(creature, creatureDef);
  return def && At<int>(def, defMelee) > 0;
}

bool Fits(CThing *creature, const Deed &deed) {
  switch (deed.kind) {
  case Kind::Sit:
    return SitCodeMatches() && Animation(creature, deed);
  case Kind::Animation:
    return Animation(creature, deed) != nullptr;
  case Kind::Draw:
    return WeaponCodeMatches() && creature->HasTC(TCI_CARRYING) && HasMelee(creature);
  case Kind::Sheathe:
    return WeaponCodeMatches() && creature->HasTC(TCI_CARRYING);
  default:
    return true;
  }
}

CThing *Target(const std::unique_ptr<CIntelligentPointer> &thing) { return thing ? **thing : nullptr; }

Given *Find(CThing *creature) {
  for (Given &given : orders)
    if (creature && Target(given.thing) == creature)
      return &given;
  return nullptr;
}

// calls back for every action of the list that is not over yet
template <class Callback> void ForEachAction(CTCScriptedControl *control, Callback callback) {
  struct Node {
    Node *next, *prev;
    void *action;
  };
  Node *head = At<Node *>(control, controlList);
  Node *node = head ? head->next : nullptr;
  for (int i = 0; node && node != head && i < listLimit; ++i, node = node->next)
    if (node->action && !At<bool>(node->action, actionTerminated))
      callback(node->action);
}

OrderRule::Left Look(CTCScriptedControl *control, const Given &given) {
  OrderRule::Left left;
  ForEachAction(control, [&](void *action) {
    if (action == given.wait)
      left.wait = true;
    else if (action == given.step)
      left.step = true;
    else
      ++left.foreign;
  });
  return left;
}

// what is ours in the list ends by itself, the rest is not touched
void EndOurs(CTCScriptedControl *control, Given &given) {
  ForEachAction(control, [&](void *action) {
    if (action == given.wait || action == given.step)
      At<bool>(action, actionTerminated) = true;
  });
  given.wait = given.step = nullptr;
}

void *MakeWait() {
  void *memory = GameMalloc(0x14);
  if (!memory)
    return nullptr;
  memset(memory, 0, 0x14);
  // no frames: until it is taken out
  At<uintptr_t>(memory, 0) = waitTable;
  return memory;
}

void Put(CTCScriptedControl *control, void *action) {
  control->AddAction(static_cast<CTCScriptedControl::CActionBase *>(action));
}

// a step of the order with the endless wait behind it, in place of the last ones
bool Next(CTCScriptedControl *control, Given &given, void *step) {
  void *wait = MakeWait();
  if (!wait)
    return false;
  EndOurs(control, given);
  if (step)
    Put(control, step);
  Put(control, wait);
  given.step = step;
  given.wait = wait;
  return true;
}

void *MakeWalk(const Order &order) {
  void *memory = GameMalloc(moveToSize);
  if (!memory)
    return nullptr;
  // turned where it goes, round what is in the way
  CallMethod<makeMoveTo, void *, const CVector *, int, float, bool, bool>(memory, &order.to, order.gait, closeEnough,
                                                                         true, true);
  return memory;
}

void *MakeAnimation(const char *animation) {
  auto *memory = reinterpret_cast<CTCScriptedControl::CActionBase *>(GameMalloc(GameSize::PlayAnimation));
  if (!memory)
    return nullptr;
  CCharString name(const_cast<char *>(animation));
  // once, a lasting one is given again: an endless one would go on after the order
  new (memory) CActionPlayAnimation(memory, &name, false, false, -1, false, 0, false, true, false, false, false);
  return memory;
}

// the game counts the holders, the last one frees the object
struct Counted {
  void *object = nullptr;
  int *count = nullptr;
  Counted(void *held) { CallMethod<holdCounted, Counted *, void *>(this, held); }
  Counted(const Counted &) = delete;
  Counted &operator=(const Counted &) = delete;
  ~Counted() {
    if (!count || --count[0])
      return;
    reinterpret_cast<void(__fastcall *)(void *)>(count[1])(reinterpret_cast<void *>(count[2]));
    Call<gameDelete, void *>(count);
  }
};

// the way the children sit down to a story: the mode idles by the animations of
// the group the first one is of
bool SitDown(CThing *creature, const char *animation) {
  CCharString name(const_cast<char *>(animation));
  const uintptr_t filter = anyGroup;
  void *entry = CallMethodAndReturn<void *, animWithFilter, CThing *, const CCharString *, const uintptr_t *>(
      creature, &name, &filter);
  void *memory = entry ? GameMalloc(sitFloorSize) : nullptr;
  if (!memory)
    return false;
  CallMethod<makeSitFloor, void *, CThing *>(memory, creature);
  const int group = At<int>(entry, entryGroup);
  CCharString groupName;
  CDefString::GetString(&groupName, group);
  CallMethod<assignString, void *, const CCharString *>(reinterpret_cast<char *>(memory) + sitGroupName, &groupName);
  At<unsigned>(memory, sitGroupCrc) = CallMethodAndReturn<unsigned, stringCrc, uintptr_t, int>(stringTable, group);

  Counted mode(memory);
  void *action = GameMalloc(GameSize::CreatureAction);
  if (!action || !mode.count)
    return false;
  // the constructor takes over one holder
  ++*mode.count;
  CallMethod<makeSitDown, void *, CThing *, void *, void *, int *>(action, creature, entry, mode.object, mode.count);
  // the creature takes a copy
  Counted ours(action);
  return creature->SetCurrentAction(reinterpret_cast<CTCBase *>(action));
}

bool Sitting(CThing *creature) {
  CTCCreatureModeManager *modes = Modes(creature);
  return modes && modes->IsModeActive(sitFloor);
}

void Tell(const char *key) {
  Notifications->SetNotificationTime(4000);
  Notifications->PushNotification("%s", NewMenuText("NewMenu", key).c_str());
}

const char *Word(End end) {
  switch (end) {
  case End::Done:
    return "done";
  case End::Released:
    return "let go";
  case End::Failed:
    return "failed";
  case End::Interrupted:
    return "interrupted";
  case End::Taken:
    return "taken by a script";
  default:
    return "none";
  }
}

// gives the character back to its mind
void Finish(CThing *creature, Given &given, End end) {
  if (CTCScriptedControl *control = Control(creature)) {
    EndOurs(control, given);
    if (given.raised && At<int>(control, controlPriority) == highestPriority)
      At<int>(control, controlPriority) = given.priority;
  }
  if (given.sitting && Sitting(creature))
    Modes(creature)->RemoveMode(sitFloor);
  given.raised = given.sitting = false;
  LogDebug("Order to %p is over at stage %d: %s", (void *)creature, (int)given.stage, Word(end));
  given.stage = Stage::Over;
  given.end = end;
}

void Go(Given &given, Stage stage) {
  given.stage = stage;
  given.spent = 0;
  given.begun = false;
}

// true once the mind has let go of what the character did
bool Settled(CThing *creature, Given &given) {
  void *brain = At<void *>(creature, creatureBrain);
  const bool thinking = brain && At<void *>(brain, brainGroup);
  if (thinking && given.spent < settleTime)
    return false;
  if (Acting(creature) && given.spent < settleTime) {
    if (!given.begun && given.spent >= busyTime) {
      given.begun = true;
      CallMethod<finishAction, CThing *>(creature);
    }
    return false;
  }
  return true;
}

End Walk(CThing *creature, CTCScriptedControl *control, Given &given, bool walking, int step) {
  if (!given.begun) {
    given.begun = true;
    // off the chair or out of the bed, else it would go sitting
    CallMethod<freeToMove, CThing *>(creature);
    void *walk = MakeWalk(given.order);
    given.patience = {};
    return walk && Next(control, given, walk) ? End::None : End::Failed;
  }
  const CVector *pos = creature->GetPosition();
  if (!pos)
    return End::Failed;
  const float at[2] = {pos->X, pos->Y}, to[2] = {given.order.to.X, given.order.to.Y};
  if (walking)
    return given.patience.Lost(at, step) ? End::Failed : End::None;
  if (!OrderRule::Arrived(at, to))
    return End::Failed;
  Go(given, Stage::Act);
  return End::None;
}

End Act(CThing *creature, CTCScriptedControl *control, Given &given, bool playing) {
  const Deed &deed = OrderRule::deeds[given.order.deed];
  const bool late = given.spent >= actTime;
  switch (deed.kind) {
  case Kind::Nothing:
    return End::Done;
  case Kind::Stay:
    Go(given, Stage::Hold);
    return End::None;
  case Kind::Animation: {
    if (playing)
      return !deed.lasting && given.spent >= playTime ? End::Failed : End::None;
    if (given.begun && !deed.lasting)
      return End::Done;
    if (!given.begun && !given.order.go)
      CallMethod<freeToMove, CThing *>(creature);
    // looked for every time, the looks may have been changed
    const char *animation = Animation(creature, deed);
    void *play = animation ? MakeAnimation(animation) : nullptr;
    given.begun = true;
    return play && Next(control, given, play) ? End::None : End::Failed;
  }
  case Kind::Sit: {
    if (Sitting(creature)) {
      given.sitting = true;
      Go(given, Stage::Hold);
      return End::None;
    }
    if (late)
      return End::Failed;
    if (given.begun)
      return End::None;
    const char *animation = Animation(creature, deed);
    if (!animation)
      return End::Failed;
    // refused while it is busy with something more important, then tried again
    given.begun = given.sitting = SitDown(creature, animation);
    return End::None;
  }
  case Kind::Draw:
  case Kind::Sheathe:
    if (Acting(creature) && !late)
      return End::None;
    if (!given.begun) {
      given.begun = true;
      if (deed.kind == Kind::Draw)
        CallMethod<drawMelee, CThing *>(creature);
      else
        CallMethod<sheatheAll, CThing *>(creature);
      return End::None;
    }
    if (!deed.lasting)
      return End::Done;
    Go(given, Stage::Hold);
    return End::None;
  }
  return End::Failed;
}

void Follow(CThing *creature, Given &given, int step) {
  CTCScriptedControl *control = Control(creature);
  if (!control) {
    Finish(creature, given, End::Interrupted);
    return;
  }
  const OrderRule::Left left = Look(control, given);
  End end = OrderRule::Disturbed(left);
  // the player has taken it over
  if (end == End::None && Possession::Driving(creature))
    end = End::Released;
  given.spent += step;
  if (end == End::None) {
    switch (given.stage) {
    case Stage::Settle:
      if (Settled(creature, given))
        Go(given, OrderRule::AfterSettle(given.order.go));
      break;
    case Stage::Walk:
      end = Walk(creature, control, given, left.step, step);
      break;
    case Stage::Act:
      end = Act(creature, control, given, left.step);
      break;
    default:
      break;
    }
  }
  if (end == End::None)
    return;
  const bool walked = given.stage == Stage::Walk;
  Finish(creature, given, end);
  if (end == End::Failed)
    Tell(walked ? "card_order_no_way" : "card_order_no_deed");
}

// what the character can do, looked up in the update of the world
void LookUp(CThing *creature) {
  Offer offer;
  offer.ready = true;
  CTCScriptedControl *control = Control(creature);
  if (control && creature->isThingAlive())
    for (int i = 0; i < OrderRule::deedCount; ++i)
      if (Fits(creature, OrderRule::deeds[i]))
        offer.deeds |= 1u << i;
  std::lock_guard<std::mutex> lock(mutex);
  if (control) {
    const Given none;
    const Given *given = Find(creature);
    offer.scripted = Bodyguards::HasScript(creature) || At<bool>(control, controlLocked) ||
                     Look(control, given ? *given : none).foreign > 0;
  }
  for (Known &known : offers)
    if (Target(known.thing) == creature) {
      known.offer = offer;
      known.at = GetTickCount();
      known.asked = false;
    }
}

} // namespace

bool Can(CThing *creature) {
  static_assert(OrderRule::deedCount <= 32, "a bit for each");
  return CodeMatches() && Bodyguards::Can(creature) && creature->HasTC(TCI_SCRIPTED_CONTROL) &&
         creature->HasTC(TCI_NAVIGATION) && creature->GetPosition();
}

Offer Offered(CThing *creature) {
  if (!Can(creature))
    return {};
  std::lock_guard<std::mutex> lock(mutex);
  Known *known = nullptr;
  for (Known &entry : offers)
    if (Target(entry.thing) == creature)
      known = &entry;
  if (!known) {
    if (offers.size() >= offersKept)
      offers.erase(offers.begin());
    offers.emplace_back();
    known = &offers.back();
    known->thing = std::make_unique<CIntelligentPointer>(creature);
  }
  const DWORD now = GetTickCount();
  // a queue emptied by a loading loses the question, so it is asked again
  if (now - known->at >= (known->asked ? offerLife * 4 : offerLife)) {
    known->asked = true;
    known->at = now;
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { LookUp(creature); });
  }
  return known->offer;
}

Status Of(CThing *creature) {
  std::lock_guard<std::mutex> lock(mutex);
  Status status;
  if (const Given *given = Find(creature)) {
    status.stage = given->stage;
    status.end = given->end;
    status.deed = given->order.deed;
  }
  return status;
}

void Give(CThing *creature, const Order &order) {
  if (Possession::Driving(creature)) {
    LogDebug("Order to %p refused: the player controls it", (void *)creature);
    Tell("card_order_driven");
    return;
  }
  if (!Can(creature) || !creature->isThingAlive() || !OrderRule::Known(order.deed) ||
      !Fits(creature, OrderRule::deeds[order.deed])) {
    LogDebug("Order to %p refused", (void *)creature);
    Tell("card_order_no_deed");
    return;
  }
  if (order.go && (!ThingTransform::Valid(order.to) || !ThingTransform::MapLoadedAt(order.to))) {
    LogDebug("Order to %p refused: no ground there", (void *)creature);
    Tell("card_order_no_way");
    return;
  }
  CTCScriptedControl *control = Control(creature);
  std::lock_guard<std::mutex> lock(mutex);
  if (Given *last = Find(creature)) {
    if (last->stage != Stage::Over)
      Finish(creature, *last, End::Released);
    orders.erase(orders.begin() + (last - orders.data()));
  }
  // the ones long over make room
  for (size_t i = 0; orders.size() >= ordersKept && i < orders.size();) {
    if (orders[i].stage == Stage::Over)
      orders.erase(orders.begin() + i);
    else
      ++i;
  }
  Given given;
  given.thing = std::make_unique<CIntelligentPointer>(creature);
  given.order = order;
  // what a script wanted of it goes, the player has been asked
  control->ClearAllActions();
  given.priority = At<int>(control, controlPriority);
  if (order.focused && given.priority < highestPriority) {
    At<int>(control, controlPriority) = highestPriority;
    given.raised = true;
  }
  if (!Next(control, given, nullptr)) {
    Finish(creature, given, End::Failed);
    return;
  }
  LogDebug("Order to %p: deed %d, go %d to %.1f %.1f %.1f, gait %d, focused %d, priority was %d", (void *)creature,
           order.deed, order.go, order.to.X, order.to.Y, order.to.Z, order.gait, order.focused, given.priority);
  orders.push_back(std::move(given));
}

void Release(CThing *creature) {
  std::lock_guard<std::mutex> lock(mutex);
  Given *given = Find(creature);
  if (given && given->stage != Stage::Over)
    Finish(creature, *given, End::Released);
}

void Update(CWorld *wrld) {
  static unsigned last = 0;
  static int frame = 0;
  std::lock_guard<std::mutex> lock(mutex);
  if (!wrld || wrld->isLoadSave()) {
    orders.clear();
    offers.clear();
    moved = false;
    return;
  }
  if (wrld->isLoadRegion()) {
    // those who go along with the hero are let go once they are there
    moved = moved || !orders.empty();
    offers.clear();
    return;
  }
  const unsigned now = GetTickCount();
  const int step = OrderRule::Step(now, last, CWorld::ms_curFrame != frame);
  last = now;
  frame = CWorld::ms_curFrame;
  for (size_t i = 0; i < orders.size();) {
    Given &given = orders[i];
    CThing *creature = Target(given.thing);
    // the game empties the list of a dead one itself
    if (!creature || !creature->isThingAlive()) {
      if (given.stage != Stage::Over)
        LogDebug("Order: the character is gone at stage %d", (int)given.stage);
      orders.erase(orders.begin() + i);
      continue;
    }
    if (given.stage != Stage::Over) {
      if (moved)
        Finish(creature, given, End::Released);
      else
        Follow(creature, given, step);
    }
    ++i;
  }
  moved = false;
}

} // namespace CreatureOrders
