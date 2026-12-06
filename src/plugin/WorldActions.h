#pragma once
#include <functional>

class CWorld;

// One-off menu actions that change the world. Buttons queue them and the next
// world update runs them, never from the menu drawing.
namespace WorldActions {

// Dropped if a region or a save starts loading first. An action queued while
// the queue runs waits for the next update.
void Queue(std::function<void(CWorld *)> action);

void Update(CWorld *wrld, bool loading);

} // namespace WorldActions
