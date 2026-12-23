#pragma once

class CThing;

// A segment against the shape of a thing: the triangles it is drawn with, else
// the game's own test
namespace PickShape {

// Unknown: the thing has no shape to test
enum class Result { Unknown, Miss, Hit };

// for the log
enum class Way { Drawn, Game };

// drawn is false to leave the triangles alone
Result Test(CThing *thing, int type, bool drawn, const float (&from)[3], const float (&to)[3], float (&point)[3],
            Way &way);

} // namespace PickShape
