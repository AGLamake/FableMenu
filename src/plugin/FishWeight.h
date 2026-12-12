#pragma once

// The weight of the fish the hero catches. The game counts it from the kind of
// the fish, the fishing level and the weather; a chosen one can take its place.
namespace FishWeight {

bool Supported();
bool Enabled();
void SetEnabled(bool on);
int Weight();
void SetWeight(int weight);

} // namespace FishWeight
