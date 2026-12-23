#pragma once

// The game's camera behind the hero: how far it stands, where it looks and how
// far it tilts. The game still keeps it out of the walls. Kept in user.ini.
namespace FollowCamera {

const float minDistance = 0.2f;
const float maxDistance = 10.0f;
const float maxHeight = 15.0f;
const float maxSide = 10.0f;

// false if the game code doesn't match
bool Available();
void Install();

// times the game's own distance
float Distance();
void SetDistance(float times);
// metres above the point the game looks at
float Height();
void SetHeight(float metres);
// metres to the right of it
float Side();
void SetSide(float metres);
// nearly straight up and down instead of the game's limits
bool FreeTilt();
void SetFreeTilt(bool on);

void Reset();

} // namespace FollowCamera
