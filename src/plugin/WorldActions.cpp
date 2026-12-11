#include "WorldActions.h"
#include "../fable/Pointer.h"
#include "../gui/log.h"
#include <memory>
#include <mutex>
#include <vector>

namespace WorldActions {
namespace {

std::mutex mutex;
std::vector<std::function<void(CWorld *)>> pending;

} // namespace

void Queue(std::function<void(CWorld *)> action) {
  std::lock_guard<std::mutex> lock(mutex);
  pending.push_back(std::move(action));
}

void QueueOnThing(CThing *thing, std::function<void(CWorld *, CThing *)> action) {
  if (!thing)
    return;
  // the closure is copied around, the game's pointer must not be
  std::shared_ptr<CIntelligentPointer> weak(new CIntelligentPointer(thing));
  Queue([weak, action = std::move(action)](CWorld *wrld) {
    CThing *alive = **weak;
    if (alive)
      action(wrld, alive);
    else
      LogInfo("Action skipped, its thing is gone");
  });
}

void Update(CWorld *wrld, bool loading) {
  std::vector<std::function<void(CWorld *)>> actions;
  {
    std::lock_guard<std::mutex> lock(mutex);
    actions.swap(pending);
  }
  if (!wrld || loading) {
    if (!actions.empty())
      LogInfo("%d menu action(s) dropped, the world is loading", static_cast<int>(actions.size()));
    return;
  }
  for (auto &action : actions)
    action(wrld);
}

} // namespace WorldActions
