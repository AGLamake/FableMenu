#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <string>
#include <vector>

// The value a menu function had before the menu first changed it, so it can be
// put back. The log belongs to one world: loading a save starts it over, so an
// old value is never written into a new world.
namespace ChangeLog {

// Counts the worlds that went away. Read by the menu, bumped by the game thread
inline std::atomic<unsigned> &Worlds() {
  static std::atomic<unsigned> count{0};
  return count;
}

// Called on every world update with whether a world is up, a save being loaded
// does not count as one
inline void WorldState(bool inWorld) {
  static std::atomic<bool> was{false};
  if (was.exchange(inWorld) && !inWorld)
    Worlds().fetch_add(1);
}

struct Entry {
  std::string id;
  float was = 0;
};

inline bool Same(float a, float b) { return std::fabs(a - b) <= 1e-4f * (std::max)(1.0f, std::fabs(a)); }

class Log {
public:
  // forgets everything if a world went away since the last call
  void Sync(unsigned worlds) {
    if (worlds == seen)
      return;
    entries.clear();
    seen = worlds;
  }

  // The first value stays; true if this one was kept
  bool Remember(const std::string &id, float was) {
    if (!std::isfinite(was) || Find(id))
      return false;
    entries.push_back({id, was});
    return true;
  }

  const Entry *Find(const std::string &id) const {
    for (const Entry &entry : entries)
      if (entry.id == id)
        return &entry;
    return nullptr;
  }

  void Forget(const std::string &id) {
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const Entry &e) { return e.id == id; }),
                  entries.end());
  }

  void Clear() { entries.clear(); }

  // in the order of the first change
  const std::vector<Entry> &All() const { return entries; }

private:
  std::vector<Entry> entries;
  unsigned seen = 0;
};

} // namespace ChangeLog
