#pragma once
#include <cmath>

// What a character can be told to do from its card, and the steps of such an order
namespace OrderRule {

// EMovementType of the game, the ones its scripts send creatures with
enum Gait { sneak = 1, walk = 3, run = 5 };

enum class Kind { Nothing, Stay, Sit, Draw, Sheathe, Animation };

struct Deed {
  // of the texts of the menu, or the name of the action in its list when it has one there
  const char *key;
  const char *action;
  Kind kind;
  // goes on until the character is let go
  bool lasting;
  // the first one the character has is played
  const char *animations[4];
};

constexpr Deed deeds[] = {
    {"card_order_go", nullptr, Kind::Nothing, false, {}},
    {"card_order_stay", nullptr, Kind::Stay, true, {}},
    {"card_order_sit", nullptr, Kind::Sit, true, {"ST_SIT_ON_FLOOR"}},
    {"card_order_drink",
     nullptr,
     Kind::Animation,
     true,
     {"ST_STOOD_DRINKING_LOOP", "ST_DRINK_LOOP", "DRINK_AT_TABLE_INTO"}},
    {"card_order_clap", nullptr, Kind::Animation, true, {"ST_OPINION_APPROVAL_CLAPPING_NORMAL"}},
    {"card_order_cheer",
     nullptr,
     Kind::Animation,
     true,
     {"ST_OPINION_APPROVAL_CHEERING_BOTH_ARMS_UP", "SCRIPT_CHEER_1"}},
    {"card_order_wave", nullptr, Kind::Animation, false, {"STANDARD_WAVE", "ST_WAVE_SPECIAL_01"}},
    {"card_order_point", nullptr, Kind::Animation, false, {"ST_OPINION_NEUTRAL_POINT_AT", "ST_POINT"}},
    {"card_order_laugh", nullptr, Kind::Animation, false, {"ST_OPINION_RIDICULE_BELLY_LAUGH"}},
    {"card_order_boo", nullptr, Kind::Animation, false, {"SCRIPT_BOO_1", "SCRIPT_BOO_2"}},
    {"card_order_fist", nullptr, Kind::Animation, false, {"ANGRY_WAVE_FIST", "VM_WAVE_FIST"}},
    {"card_order_cower", nullptr, Kind::Animation, true, {"ST_OPINION_FEAR_IDLE_COWERING", "STANDARD_SCARED"}},
    {"card_order_pray", nullptr, Kind::Animation, true, {"ST_PRAY_LOOP", "ST_PRAY_STANDING_LOOP"}},
    {"", "UnsheatheWeapons", Kind::Draw, true, {}},
    {"", "SheatheWeapons", Kind::Sheathe, false, {}},
};
constexpr int deedCount = sizeof(deeds) / sizeof(deeds[0]);

inline bool Known(int deed) { return deed >= 0 && deed < deedCount; }

// the first animation of a deed the character has, null for none
template <class Has> const char *AnimationOf(const Deed &deed, Has has) {
  for (const char *name : deed.animations)
    if (name && has(name))
      return name;
  return nullptr;
}

enum class Stage {
  // the mind lets go of what the character was doing
  Settle,
  Walk,
  Act,
  // done, it stays so until it is let go
  Hold,
  Over
};

enum class End { None, Done, Released, Failed, Interrupted, Taken };

// what is left of the order in the list of the game
struct Left {
  // the action being waited for, and the endless wait behind it
  bool step = false, wait = false;
  int foreign = 0;
};

// the list belongs to the game and its scripts too, so it is looked at every time
inline End Disturbed(const Left &left) {
  if (!left.wait)
    return End::Interrupted;
  return left.foreign > 0 ? End::Taken : End::None;
}

inline Stage AfterSettle(bool go) { return go ? Stage::Walk : Stage::Act; }

// the action to walk is gone both on the arrival and when there is no way
constexpr float arrivedWithin = 2.5f;

inline bool Arrived(const float *at, const float *to) {
  const float x = at[0] - to[0], y = at[1] - to[1];
  return std::sqrt(x * x + y * y) <= arrivedWithin;
}

// the milliseconds of the world since the last update, a pause does not count
inline int Step(unsigned now, unsigned last, bool running) {
  const unsigned passed = now - last;
  return !running ? 0 : passed > 100 ? 100 : (int)passed;
}

// how long a character has stood in one place on its way
struct Patience {
  static constexpr int limit = 8000;
  static constexpr float move = 0.5f;
  float from[2] = {};
  int still = 0;
  bool started = false;

  // true when it is no use to wait any more
  bool Lost(const float *at, int step) {
    const float x = at[0] - from[0], y = at[1] - from[1];
    if (!started || std::sqrt(x * x + y * y) >= move) {
      from[0] = at[0];
      from[1] = at[1];
      still = 0;
      started = true;
      return false;
    }
    still += step;
    return still >= limit;
  }
};

} // namespace OrderRule
