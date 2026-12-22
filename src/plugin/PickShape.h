#pragma once

class CThing;

// The game's own test of a thing's shape against a segment
namespace PickShape {

// Unknown: the thing has no shape the game can test
enum class Result { Unknown, Miss, Hit };

Result Test(CThing *thing, int type, const float (&from)[3], const float (&to)[3], float (&point)[3]);

} // namespace PickShape
