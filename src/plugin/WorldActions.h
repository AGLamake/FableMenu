#pragma once
#include <functional>

class CWorld;
class CThing;

// One-off menu actions that change the world. Buttons queue them and the next
// world update runs them, never from the menu drawing.
namespace WorldActions {

// Dropped, and written to the log, if a region or a save starts loading first.
// An action queued while the queue runs waits for the next update.
void Queue(std::function<void(CWorld *)> action);

// An action on one thing. The thing is held by the game's weak pointer, so if
// it was destroyed or unloaded before the update the action is skipped.
void QueueOnThing(CThing *thing, std::function<void(CWorld *, CThing *)> action);

void Update(CWorld *wrld, bool loading);

} // namespace WorldActions
