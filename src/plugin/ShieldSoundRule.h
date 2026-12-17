#pragma once
#include <string>

// What the hero's shield sounds like while it is up
namespace ShieldSoundRule {

// The sound event to play, empty for the game's own. The earlier versions kept a
// number of a short list, it stands until another sound is chosen
inline std::string Saved(const std::string &tag, int oldChoice) {
  static const char *const listed[] = {"CS_HERO_ABILITY_SLOW_TIME_CONTINUOUS",
                                       "CS_HERO_ABILITY_LIGHTNING_CONTINUOUS",
                                       "CS_HERO_ABILITY_DIVINE_WRATH_POWERUP_LOOP_1",
                                       "CS_HERO_ABILITY_UNHOLY_POWER_POWERUP_LOOP_1"};
  if (!tag.empty() || oldChoice < 1 || oldChoice > 4)
    return tag;
  return listed[oldChoice - 1];
}

constexpr int fullVolume = 100;

inline int Volume(int percent) { return percent < 0 ? 0 : percent > fullVolume ? fullVolume : percent; }

inline bool Silent(bool mute, int percent) { return mute || Volume(percent) == 0; }

} // namespace ShieldSoundRule
