#pragma once
#include <cstring>

// The brain a creature gets as a bodyguard, all of them follow the hero
namespace BodyguardBrain {

const char peaceful[] = "BRAIN_FOLLOW_PLAYER";
const char fighter[] = "BRAIN_PLAYER_UNDEAD_SERVANT";
// with bows and cover
const char human[] = "BRAIN_SUMMONED_BANDIT_VILLAGER_BASE";

struct Kind {
  // how the creature's own brain begins
  const char *own;
  // null: nothing else can move such a body
  const char *guard;
};

const Kind kinds[] = {
    {"BRAIN_EARTH_TROLL", nullptr},
    {"BRAIN_TROLL_", nullptr},
    {"BRAIN_SCORPION_KING", nullptr},
    {"BRAIN_JACK_", nullptr},
    {"BRAIN_DRAGON", nullptr},
    {"BRAIN_KRAKEN", nullptr},
    // summoned ones are with the hero already
    {"BRAIN_SUMMONED_", nullptr},
    {"BRAIN_SUMMONNED_", nullptr},
    {"BRAIN_GHOST_SWORD", nullptr},
    {"BRAIN_BALVERINE", "BRAIN_SUMMONED_BALVERINE"},
    {"BRAIN_WHITE_BALVERINE", "BRAIN_SUMMONED_BALVERINE"},
    {"BRAIN_HORNET", "BRAIN_SUMMONED_HORNET"},
    {"BRAIN_NYMPH", "BRAIN_SUMMONNED_NYMPH"},
    {"BRAIN_SCORPION", "BRAIN_SUMMONNED_SCORPION"},
    {"BRAIN_BEETLE", "BRAIN_SUMMONNED_BEETLE"},
    {"BRAIN_HOBBE_", "BRAIN_SUMMONNED_HOBBE_GRUNT"},
    {"BRAIN_SCREAMER", "BRAIN_SUMMONNED_SCREAMER"},
    {"BRAIN_MINION", "BRAIN_SUMMONNED_MINION"},
};

// Null to keep the creature's own
inline const char *Pick(const char *own, bool isHuman, bool canTarget) {
  for (const Kind &kind : kinds)
    if (!strncmp(own, kind.own, strlen(kind.own)))
      return kind.guard;
  return !canTarget ? peaceful : isHuman ? human : fighter;
}

// One of those Pick gives
inline bool Is(const char *brain) {
  if (!strcmp(brain, peaceful) || !strcmp(brain, fighter) || !strcmp(brain, human))
    return true;
  for (const Kind &kind : kinds)
    if (kind.guard && !strcmp(brain, kind.guard))
      return true;
  return false;
}

} // namespace BodyguardBrain
