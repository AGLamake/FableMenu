#include "WorldActions.h"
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

void Update(CWorld *wrld, bool loading) {
  std::vector<std::function<void(CWorld *)>> actions;
  {
    std::lock_guard<std::mutex> lock(mutex);
    actions.swap(pending);
  }
  if (!wrld || loading)
    return;
  for (auto &action : actions)
    action(wrld);
}

} // namespace WorldActions
