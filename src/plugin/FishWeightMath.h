#pragma once
#include <vector>

// How CTCFishing::CreateFish chooses a fish and counts its weight
namespace FishWeightMath {

struct Kind {
  int def;
  int level;
  float minWeight;
  float maxWeight; // the size of the random part, not the largest weight
};

struct Range {
  int low;
  int high;
};

inline float LevelMult(int fishing, int fish) {
  return fishing > fish ? (fishing - fish) * 0.2f + 1.0f : 1.0f;
}

inline float WeatherMult(float mult, float amount) { return (mult - 1.0f) * amount + 1.0f; }

// the game cuts the fraction off
inline int Caught(float base, int fishing, int fish, float mults) {
  const double level = LevelMult(fishing, fish);
  const float weight = static_cast<float>(base * level * level * level);
  return static_cast<int>(static_cast<float>(static_cast<double>(weight) * mults));
}

inline Range Weights(const Kind &kind, int fishing, float mults) {
  const int span = static_cast<int>(kind.maxWeight);
  const float top = kind.minWeight + (span > 1 ? span - 1 : 0);
  return {Caught(kind.minWeight, fishing, kind.level, mults), Caught(top, fishing, kind.level, mults)};
}

// fish of the fishing level, or all the easier ones when there is none
inline std::vector<int> Candidates(const std::vector<Kind> &kinds, int fishing) {
  std::vector<int> same, easier;
  for (int i = 0; i < static_cast<int>(kinds.size()); ++i) {
    if (kinds[i].level == fishing)
      same.push_back(i);
    else if (kinds[i].level < fishing)
      easier.push_back(i);
  }
  return same.empty() ? easier : same;
}

} // namespace FishWeightMath
