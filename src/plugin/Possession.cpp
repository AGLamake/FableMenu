#include "Possession.h"

#include "menu/MenuCommon.h"
#include "Bodyguards.h"
#include "PossessionRule.h"
#include "ThingTransform.h"
#include "../fable/GameAccess.h"
#include "../fable/Pointer.h"
#include "../fable/UserProfileManager.h"
#include "../helper/eKeyboardMan.h"
#include "../helper/AbsoluteMouse.h"
#include "../gui/log.h"
#include "../helper/eMouse.h"
#include <memory>

namespace Possession {

namespace {

// CThingAICreature::UpdateMovement calls CThingAICreature::UpdateBrain here
constexpr uintptr_t brainCall = 0x8327D4;
// the call of the path follower in CThingAICreature::UpdateAI
constexpr uintptr_t followCall = 0x6D5FB6;
// CThingCreatureBase::UnsheatheMeleeWeapon, SheatheAllWeapons, CTCCarrying::IsThingCarryingMeleeWeapon
constexpr uintptr_t drawMelee = 0x6649C0;
constexpr uintptr_t sheatheAll = 0x6647F0;
constexpr uintptr_t carriesMelee = 0x6A15A0;
// CThingCreatureBase::IsPerformingAnyAction
constexpr uintptr_t isActing = 0x6622A0;
// CCreatureAction_InterruptableMidAttackAutoTurn, the swing of the hero, with no thing to hit
constexpr uintptr_t makeSwing = 0x87CEC0;
constexpr unsigned int swingSize = 0x12C;
// CCountedPointer::Reset, operator delete
constexpr uintptr_t holdCounted = 0x668D90;
constexpr uintptr_t gameDelete = 0xBFE9BC;
// CTCCreatureModeManager::AddMode, RemoveMode
constexpr uintptr_t addMode = 0x73AE10;
constexpr uintptr_t removeMode = 0x73ABA0;
constexpr ETCInterfaceType modeManager = static_cast<ETCInterfaceType>(0x31);

// CUserProfileManager::GetAssignedInputForAction, GetAssignedInputForMovementAction
constexpr uintptr_t assignedInput = 0x408C90;
constexpr uintptr_t assignedMovement = 0x408D90;
// EMouseButtonControl: left, right, middle
constexpr int mouseKeys[] = {0, VK_LBUTTON, VK_RBUTTON, VK_MBUTTON};

// CThingAICreature, its CAIBrain and the flag of the brain that makes the game
// keep the goal to itself instead of walking there
constexpr int thingBrain = 0x1A8;
constexpr int brainHolds = 0x8E;
// the navigator of the creature (TC 7): walking to a goal, cleared by the game
// after an update the path finder had no step for
constexpr auto creatureNavigator = static_cast<ETCInterfaceType>(7);
constexpr int navigatorWalking = 0x56;
// CThingCreatureBase, the action it is busy with
constexpr int creatureAction = 0x100;

// CThing
constexpr int thingDead = 0x91;

// CBrainOutput: flags, then where to and how fast to navigate, then the point
constexpr int outputFlags = 0x0;
constexpr int outputNavPos = 0x8;
constexpr int outputNavRadius = 0x14;
constexpr int outputNavType = 0x18;
constexpr int outputNavSpeed = 0x1C;
constexpr int outputTarget = 0x28;
constexpr unsigned moveTo = 0x1;
constexpr unsigned faceMovement = 0x10;

constexpr float turnSpeed = 0.006f;
constexpr float cameraDistance = 4.0f;
constexpr float focusHeight = 1.4f;
// switches between following the creature and playing it
constexpr int keySwitch = 'E';

std::unique_ptr<CIntelligentPointer> held;
// what the brain hook looks for, null while nothing is controlled
CThing *body = nullptr;
float yaw = 0.0f, pitch = -0.3f;
bool blocking = false, sneaking = false;
bool drawWasDown = false, strikeWasDown = false, sneakWasDown = false, exitWasDown = false, switchWasDown = false;
// the camera follows the creature; the keys drive it only while this is set
bool controlling = false;
CCamera *moved = nullptr;
CVector gameCameraPos;
PossessionRule::Walk walking;
// the last step the navigator took, the body is turned along it
float stepX = 0.0f, stepY = 0.0f;
DWORD stepAt = 0;

// the keys the hero is played with, those of the game's default scheme to begin with
struct Keys {
  int forward = 'W', back = 'S', left = 'A', right = 'D';
  int attack = VK_LBUTTON, block = VK_MBUTTON, run = VK_RBUTTON;
  int sneak = VK_CAPITAL, draw = 'Q';
} keys;
// the player modes are a stack, so what is added here is taken back once
bool froze = false;

using UpdateBrainFn = bool(__fastcall *)(CThing *, void *, int, unsigned char *);
UpdateBrainFn gameUpdateBrain = nullptr;

using FollowFn = int(__fastcall *)(unsigned char *, void *, int *, unsigned char *, int, int, int, int, int);
FollowFn gameFollow = nullptr;
int follows = 0;
// the game's mouse moves the camera has already turned by
long seenX = 0, seenY = 0;
// for the detailed log: frames drawn since the last line
int frames = 0;

bool CodeMatches() {
  static const bool matches =
      Memory::MemEquals(brainCall, {0xe8, 0xb7, 0x32, 0xea, 0xff}) &&
      Memory::MemEquals(followCall, {0xe8, 0x05, 0x5b, 0xff, 0xff}) &&
      Memory::MemEquals(drawMelee, {0x56, 0x8b, 0xf1, 0x8b, 0x06, 0xff, 0x90, 0x34}) &&
      Memory::MemEquals(sheatheAll, {0x83, 0xec, 0x10, 0x56, 0x8b, 0xf1, 0x8b, 0x06}) &&
      Memory::MemEquals(carriesMelee, {0x51, 0xf6, 0x41, 0x28, 0x40, 0x56, 0x74, 0x72}) &&
      Memory::MemEquals(makeSwing, {0x83, 0xec, 0x08, 0x53, 0x56, 0x57, 0x8d, 0x44}) &&
      Memory::MemEquals(holdCounted, {0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x04, 0x85, 0xc0}) &&
      Memory::MemEquals(addMode, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x08, 0x53}) &&
      Memory::MemEquals(removeMode, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57}) &&
      Memory::MemEquals(assignedInput, {0x8a, 0x44, 0x24, 0x08, 0x84, 0xc0, 0x53, 0x55}) &&
      Memory::MemEquals(assignedMovement, {0x8a, 0x44, 0x24, 0x08, 0x83, 0xec, 0x0c, 0x53});
  return matches;
}

template <typename T> T &At(void *object, int offset) {
  return *reinterpret_cast<T *>(reinterpret_cast<char *>(object) + offset);
}

bool KeyDown(int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; }

// keys pressed in another window or with the menu open are not for the creature
bool Listening() { return IsWindowFocused() && !GetMenu().m_bIsActive; }

bool Pressed(int key, bool &wasDown) {
  const bool down = Listening() && KeyDown(key);
  const bool pressed = down && !wasDown;
  wasDown = down;
  return pressed;
}

// the virtual key of a binding, the fallback if there is none for the keyboard or the mouse
int KeyOf(const CActionInputControl &input, int fallback) {
  if (input.ControllerType == INPUT_DEVICE_TYPE_KEYBOARD) {
    const unsigned key = input.KeyboardKey;
    return key && key < ARRAYSIZE(gameKeyCodes) ? gameKeyCodes[key] : fallback;
  }
  if (input.ControllerType == INPUT_DEVICE_TYPE_MOUSE && input.MouseButton > 0 &&
      input.MouseButton < static_cast<int>(ARRAYSIZE(mouseKeys)))
    return mouseKeys[input.MouseButton];
  return fallback;
}

void ReadKeys() {
  keys = Keys();
  CUserProfileManager *profile = CUserProfileManager::Get();
  if (!profile)
    return;
  const bool passive = !FGlobals::GUsePassiveAggressiveMode;
  const auto bound = [&](EGameAction action, int &key) {
    CActionInputControl input = {};
    profile->GetAssignedInputForAction(action, passive, &input);
    key = KeyOf(input, key);
  };
  const auto move = [&](float x, float y, int &key) {
    const float direction[2] = {x, y};
    CActionInputControl input = {};
    profile->GetAssignedInputForMovementAction(GAME_ACTION_MOVEMENT, passive, direction, &input);
    key = KeyOf(input, key);
  };
  move(0.0f, 1.0f, keys.forward);
  move(0.0f, -1.0f, keys.back);
  move(-1.0f, 0.0f, keys.left);
  move(1.0f, 0.0f, keys.right);
  bound(GAME_ACTION_ATTACK, keys.attack);
  bound(GAME_ACTION_BLOCK, keys.block);
  bound(GAME_ACTION_RUN, keys.run);
  bound(GAME_ACTION_SNEAK, keys.sneak);
  bound(GAME_ACTION_UNSHEATHE_MELEE_WEAPON, keys.draw);
}

// in place of the brain of the controlled creature
bool __fastcall Brain(CThing *creature, void *edx, int frame, unsigned char *output) {
  if (creature != body || !controlling)
    return gameUpdateBrain(creature, edx, frame, output);

  unsigned flags = 0;
  bool fresh = true;
  PossessionRule::Point direction;
  CVector *pos = creature->GetPosition();
  if (pos && Listening() &&
      PossessionRule::Direction(yaw, KeyDown(keys.forward), KeyDown(keys.back), KeyDown(keys.left),
                                KeyDown(keys.right), direction)) {
    // a new output finds the way to the goal, after an old one the creature walks it
    fresh = walking.Update({pos->X, pos->Y, pos->Z}, direction,
                           PossessionRule::Pick(KeyDown(keys.run), KeyDown(VK_CONTROL)));
    if (fresh)
      LogDebug("Control: new goal (%s) at %.2f %.2f to %.2f %.2f, ahead %.1f, gait %d", walking.why, pos->X, pos->Y,
               walking.goal.x, walking.goal.y, walking.ahead, walking.gait);
    At<CVector>(output, outputNavPos) = CVector(walking.goal.x, walking.goal.y, walking.goal.z);
    At<float>(output, outputNavRadius) = 0.0f;
    At<int>(output, outputNavType) = walking.gait;
    At<float>(output, outputNavSpeed) = 0.0f;
    // the game puts the creature right here on a new output, so where it stands
    At<CVector>(output, outputTarget) = *pos;
    flags = moveTo | faceMovement;
    // keeps the search going until it has a step, else it starts over with the next goal
    auto *navigator = reinterpret_cast<unsigned char *>(creature->GetTC(creatureNavigator));
    if (!fresh && navigator)
      navigator[navigatorWalking] = 1;
    // the walk itself only moves it, without this it goes sideways
    // along the step the game takes, which is not the keys while it finds the way round something or has not
    // yet followed a turn; with no step lately along the keys
    const bool stepping = GetTickCount() - stepAt < 250;
    ThingTransform::Turn(creature, stepping ? CVector(stepX, stepY, 0.0f) : CVector(direction.x, direction.y, 0.0f));
  } else {
    walking.Stop();
  }
  At<unsigned>(output, outputFlags) = flags;
  // the brain takes it off at the start of its own update, which we stand in for
  if (void *brain = At<void *>(creature, thingBrain))
    At<unsigned char>(brain, brainHolds) = 0;
  static DWORD logged = 0;
  if (pos && GetTickCount() - logged >= 1000) {
    logged = GetTickCount();
    auto *navigator = reinterpret_cast<unsigned char *>(creature->GetTC(creatureNavigator));
    void *action = At<void *>(creature, creatureAction);
    LogDebug("Control: action %08X", action ? At<unsigned>(action, 0) : 0);
    long x, y;
    AbsoluteMouse::Given(x, y);
    LogDebug("Control: mouse %ld %ld, frames %d, yaw %.2f, pitch %.2f", x, y, frames, yaw, pitch);
    frames = 0;
    void *ai = At<void *>(creature, thingBrain);
    LogDebug("Control: follows %d, navigator %d %d, held %d, creature %02X", follows,
             navigator ? navigator[0x54] : -1, navigator ? navigator[0x56] : -1,
             ai ? At<unsigned char>(ai, brainHolds) : -1, At<unsigned char>(creature, 0x20));
    follows = 0;
    LogDebug("Control: listening %d, keys %d%d%d%d, at %.2f %.2f, goal %.2f %.2f, gait %d, new %d, flags %X",
             Listening(), KeyDown(keys.forward), KeyDown(keys.back), KeyDown(keys.left), KeyDown(keys.right),
             pos->X, pos->Y, walking.goal.x, walking.goal.y, walking.gait, fresh, flags);
  }
  return fresh;
}

// only writes down what the game found for the controlled creature
int __fastcall Follow(unsigned char *navigator, void *edx, int *result, unsigned char *input, int a, int b,
                      int c, int d, int e) {
  const int returned = gameFollow(navigator, edx, result, input, a, b, c, d, e);
  static DWORD logged = 0;
  if (body && *reinterpret_cast<CThing **>(navigator + 4) == body) {
    follows++;
    {
      const float *taken = reinterpret_cast<const float *>(result + 1);
      const float size = sqrtf(taken[0] * taken[0] + taken[1] * taken[1]);
      if (size > 0.05f) {
        stepX = taken[0] / size;
        stepY = taken[1] / size;
        stepAt = GetTickCount();
      }
    }
    // a step shorter than the speed or off the heading is what is seen as a stop or a sidestep
    const float *moved = reinterpret_cast<const float *>(result + 1);
    const float speed = At<float>(navigator, 0x34);
    const float length = sqrtf(moved[0] * moved[0] + moved[1] * moved[1]);
    const float along = length > 0.0f ? (moved[0] * walking.heading.x + moved[1] * walking.heading.y) / length : 1.0f;
    if (walking.going && speed > 0.0f && (length < speed * 0.5f || along < 0.7f))
      LogDebug("Control: hitch, step %.3f of %.3f, along heading %.2f, result %d, still %d, nav %d %d %d", length, speed,
               along, result[0], walking.still, navigator[0x54], navigator[0x55], navigator[0x56]);
    if (GetTickCount() - logged >= 1000) {
      logged = GetTickCount();
      const float *step = reinterpret_cast<const float *>(result + 1);
      const float *to = reinterpret_cast<const float *>(input);
      LogDebug("Control: follow %d, step %.3f %.3f %.3f, speed %.3f, type %d, radius %.2f, to %.2f %.2f %.2f, "
               "nav %d %d %d",
               result[0], step[0], step[1], step[2], At<float>(navigator, 0x34), At<int>(input, 0x10),
               At<float>(input, 0xc), to[0], to[1], to[2], navigator[0x54], navigator[0x55], navigator[0x56]);
    }
  }
  return returned;
}

void Install() {
  static bool installed = false;
  if (installed)
    return;
  installed = true;
  Memory::ReadCall(brainCall, gameUpdateBrain);
  Memory::VP::InjectHook(brainCall, &Brain);
  Memory::ReadCall(followCall, gameFollow);
  Memory::VP::InjectHook(followCall, &Follow);
}

void SetMode(CThing *creature, NCreatureMode::EMode mode, bool on) {
  if (!creature->HasTC(modeManager))
    return;
  CTCBase *modes = creature->GetTC(modeManager);
  if (on)
    CallMethodAndReturn<bool, addMode, CTCBase *, int>(modes, mode);
  else
    CallMethod<removeMode, CTCBase *, int>(modes, mode);
}

// the game counts the holders of an action, one it does not take is freed with ours
struct Counted {
  void *object = nullptr;
  int *count = nullptr;
  ~Counted() {
    if (!count || --count[0])
      return;
    reinterpret_cast<void(__fastcall *)(void *)>(count[1])(reinterpret_cast<void *>(count[2]));
    Call<gameDelete, void *>(count);
  }
};

void Strike(CThing *creature) {
  const bool acting = CallMethodAndReturn<bool, isActing, CThing *>(creature);
  LogDebug("Control: strike, acting %d, carries %d", acting,
           CallMethodAndReturn<bool, carriesMelee, CThing *>(creature));
  if (acting)
    return;
  // an armed one strikes with what it has, the first click draws it
  if (!CallMethodAndReturn<bool, carriesMelee, CThing *>(creature)) {
    CallMethod<drawMelee, CThing *>(creature);
    return;
  }
  void *memory = GameMalloc(swingSize);
  if (!memory)
    return;
  // where the creature is turned, the keys turn it and not the camera
  ThingTransform::State state;
  if (!ThingTransform::Read(creature, state))
    return;
  CVector direction = state.orientation.Forward;
  Counted ability;
  CallMethod<makeSwing, void *, CThing *, CThing *, CVector *, Counted *>(memory, creature, nullptr, &direction,
                                                                          &ability);
  Counted action;
  CallMethod<holdCounted, Counted *, void *>(&action, memory);
  const bool taken = creature->SetCurrentAction(reinterpret_cast<CTCBase *>(memory));
  LogDebug("Control: swing %08X taken %d", At<unsigned>(memory, 0), taken);
}

// turns the camera by what the game was given since the last frame
void Turn() {
  long x, y;
  AbsoluteMouse::Given(x, y);
  const float speed = SettingsMgr->mouse.sens * SettingsMgr->mouse.possess_sens * turnSpeed;
  const float right = (x - seenX) * speed, down = (y - seenY) * speed;
  seenX = x;
  seenY = y;
  if (Listening())
    PossessionRule::Aim(yaw, pitch, SettingsMgr->mouse.invert_x ? -right : right,
                        SettingsMgr->mouse.invert_y ? down : -down);
}

void Controls(CThing *creature) {
  if (Pressed(keys.draw, drawWasDown)) {
    if (CallMethodAndReturn<bool, carriesMelee, CThing *>(creature))
      CallMethod<sheatheAll, CThing *>(creature);
    else
      CallMethod<drawMelee, CThing *>(creature);
  }
  if (Pressed(keys.sneak, sneakWasDown)) {
    sneaking = !sneaking;
    SetMode(creature, NCreatureMode::MODE_SNEAK, sneaking);
  }
  const bool block = Listening() && KeyDown(keys.block);
  if (block != blocking) {
    blocking = block;
    SetMode(creature, NCreatureMode::MODE_BLOCK, block);
  }
  if (Pressed(keys.attack, strikeWasDown) && !block)
    Strike(creature);
}

// takes the modes the keys set off the creature
void Calm(CThing *creature) {
  if (blocking)
    SetMode(creature, NCreatureMode::MODE_BLOCK, false);
  if (sneaking)
    SetMode(creature, NCreatureMode::MODE_SNEAK, false);
  blocking = sneaking = false;
}

// forgets the creature without touching the game
void Forget() {
  controlling = false;
  body = nullptr;
  held.reset();
}

void Unfreeze(CPlayer *player) {
  if (player && froze)
    player->EnableInput();
  froze = false;
}

} // namespace

bool Can(CThing *thing) {
  return CodeMatches() && Bodyguards::Can(thing) &&
         !(At<unsigned char>(thing, thingDead) & 1) && thing->GetPosition();
}

bool Is(CThing *thing) { return body && thing == body; }

bool Driving(CThing *thing) { return controlling && Is(thing); }

bool Active() { return body != nullptr; }

void Take(CThing *creature) {
  CPlayer *player = Game::MainPlayer();
  CThing *hero = Game::Hero();
  if (!player || !hero || !Can(creature))
    return;
  Release();
  Install();
  CVector *pos = creature->GetPosition();
  CVector *from = hero->GetPosition();
  // the camera starts by looking from the hero to the creature
  yaw = from ? atan2f(pos->X - from->X, pos->Y - from->Y) : 0.0f;
  pitch = -0.3f;
  blocking = sneaking = false;
  controlling = false;
  walking = {};
  AbsoluteMouse::Given(seenX, seenY);
  ReadKeys();
  LogDebug("Control: keys %d %d %d %d, attack %d, block %d, run %d, sneak %d, draw %d", keys.forward,
           keys.back, keys.left, keys.right, keys.attack, keys.block, keys.run, keys.sneak, keys.draw);
  // the click or the key that started it is not a command
  drawWasDown = strikeWasDown = sneakWasDown = exitWasDown = switchWasDown = true;
  held = std::make_unique<CIntelligentPointer>(creature);
  body = creature;
  player->DisableInput();
  froze = true;
  Notifications->SetNotificationTime(6000);
  Notifications->PushNotification(
      "%s", GetLang()
                .ReadString("CrtData", "cd_control_keys",
                            "The camera follows the character. E takes control, E again gives it up, Backspace back to the hero")
                .c_str());
}

void Release() {
  if (!body)
    return;
  CThing *creature = **held;
  if (creature)
    Calm(creature);
  Forget();
  Unfreeze(Game::MainPlayer());
}

void Update(CWorld *wrld) {
  if (!body)
    return;
  if (!wrld || wrld->isLoadRegion() || wrld->isLoadSave()) {
    // the creature is being unloaded, only the hero's controls are given back
    Forget();
    // the camera of the unloaded region is not to be written to
    moved = nullptr;
    Unfreeze(wrld ? Game::MainPlayer() : nullptr);
    return;
  }
  CThing *creature = **held;
  CPlayer *player = Game::MainPlayer();
  CThing *hero = Game::Hero();
  if (creature != body || !player || !hero || (At<unsigned char>(hero, thingDead) & 1) ||
      (At<unsigned char>(creature, thingDead) & 1) || creature->m_fHealth <= 0.0f ||
      player->HasMode(PLAYER_MODE_CUT_SCENE) || Pressed(VK_BACK, exitWasDown)) {
    Release();
    return;
  }
  // closing the menu or the game's own screens gives the controls back to the hero
  if (!player->HasMode(PLAYER_MODE_FREEZE_CONTROLS))
    player->DisableInput();
  if (Pressed(keySwitch, switchWasDown)) {
    controlling = !controlling;
    walking = {};
    if (controlling) {
      // the key that switched is not a command
      drawWasDown = strikeWasDown = sneakWasDown = true;
      AbsoluteMouse::Given(seenX, seenY);
    } else {
      Calm(creature);
    }
  }
  if (controlling)
    Controls(creature);
  // here, the mouse is read for every update and not for every frame drawn
  // a remote mouse is read every frame instead, see Turn
  if (Listening() && !SettingsMgr->bAbsoluteMouse) {
    const float speed = turnSpeed * SettingsMgr->mouse.possess_sens;
    PossessionRule::Aim(yaw, pitch, eMouse::GetDeltaX() * speed, eMouse::GetDeltaY() * speed);
  }
}

void Restore(CCamera *camera) {
  if (moved == camera)
    camera->pos = gameCameraPos;
  moved = nullptr;
}

void Place(CCamera *camera) {
  CVector *pos = body ? body->GetPosition() : nullptr;
  if (!pos)
    return;
  frames++;
  if (SettingsMgr->bAbsoluteMouse)
    Turn();
  CVector focus(pos->X, pos->Y, pos->Z + focusHeight);
  const PossessionRule::Point at =
      PossessionRule::CameraPos({focus.X, focus.Y, focus.Z}, yaw, pitch, cameraDistance);
  gameCameraPos = camera->pos;
  moved = camera;
  camera->pos = CVector(at.x, at.y, at.z);
  camera->PointAt(&focus);
}

} // namespace Possession
