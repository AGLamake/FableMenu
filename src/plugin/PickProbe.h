#pragma once

class CThing;

// What the game's own shape tests say about a thing under the cursor, for the
// log only
namespace PickProbe {

// Tests the segment against the thing in the next world update
void Test(CThing *thing, int type, const char *name, const float (&from)[3], const float (&to)[3],
          float edge, float depth);

} // namespace PickProbe
