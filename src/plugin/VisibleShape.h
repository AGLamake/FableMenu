#pragma once

class CThing;

// A segment against the triangles the game draws a thing with
namespace VisibleShape {

// Unknown: nothing of the thing could be read, or it was missed and a part of
// it could not be read
enum class Result { Unknown, Miss, Hit };

Result Test(CThing *thing, const float (&from)[3], const float (&to)[3], float (&point)[3]);

} // namespace VisibleShape
