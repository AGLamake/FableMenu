#pragma once
#include "FishWeightMath.h"
#include <string>

class CWorld;

// What the next catch of the hero can weigh here and now
namespace FishForecast {

struct Fish {
  std::string name; // internal definition name
  int level;
  FishWeightMath::Range weight;
};

struct State {
  bool ready = false;
  int fishing = 0;
  // the game counts no multipliers where the region has no definition
  bool region = false;
  float rain = 0, snow = 0, mist = 0;
  float rainMult = 1, snowMult = 1, mistMult = 1;
  float placeMult = 1, regionMult = 1;
  float total = 1;
  std::vector<Fish> fish;
};

bool Supported();
// the last state, and asks for a new one
State Get();
void Update(CWorld *world);

} // namespace FishForecast
