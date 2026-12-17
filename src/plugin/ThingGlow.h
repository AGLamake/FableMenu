#pragma once

class CThing;

// The game's own highlight, the one the targeting cursor puts on its target.
// Each owner lights one thing at a time and takes only its own light away
namespace ThingGlow {

// Nothing happens to a thing without a model
void On(CThing *thing, const void *owner);
void Off(CThing *thing, const void *owner);

} // namespace ThingGlow
