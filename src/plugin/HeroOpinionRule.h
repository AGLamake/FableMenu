#pragma once

// What HeroOpinion writes into a character
namespace HeroOpinionRule {

// the game keeps a byte per attitude, 0 is none
constexpr int attitudes = 18;

// the game clamps its own offsets to this
inline float Shifted(float offset, float current, float target) {
  const float shifted = offset + target - current;
  return shifted > 2.0f ? 2.0f : shifted < -2.0f ? -2.0f : shifted;
}

// the only attitude the mask allows, 0 when there is a choice
inline int Only(const unsigned char *mask) {
  int only = 0, allowed = 0;
  for (int i = 0; i < attitudes; ++i)
    if (mask[i]) {
      only = i;
      ++allowed;
    }
  return allowed == 1 ? only : 0;
}

inline void Allow(unsigned char *mask, int attitude) {
  for (int i = 0; i < attitudes; ++i)
    mask[i] = i == attitude;
}

// those a character can be fixed on, the rest are a wife's
inline bool Feeling(int attitude) { return attitude >= 1 && attitude <= 12; }

} // namespace HeroOpinionRule
