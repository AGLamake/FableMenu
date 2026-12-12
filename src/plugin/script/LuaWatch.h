#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

// Changes of the watched values from one look to the next. The first look
// only remembers, and a value nobody listens to is forgotten.
namespace LuaWatch {

struct Change {
  std::string name;
  const char *status;
  const char *old;
};

class Value {
public:
  // true if it differs from the last look, old gets what was there
  bool Look(int now, int *old = nullptr) {
    const bool changed = known && now != last;
    if (old)
      *old = last;
    known = true;
    last = now;
    return changed;
  }
  void Forget() { known = false; }

private:
  bool known = false;
  int last = 0;
};

class Text {
public:
  bool Look(const std::string &now, std::string *old) {
    const bool changed = !last.empty() && now != last;
    if (changed)
      *old = last;
    last = now;
    return changed;
  }
  void Forget() { last.clear(); }

private:
  std::string last;
};

class Quests {
public:
  // active are the names of the quests under way, completed tells what became
  // of one that is gone
  std::vector<Change> Look(const std::vector<std::string> &active,
                           const std::function<bool(const std::string &)> &completed) {
    std::vector<Change> changes;
    if (known) {
      for (const std::string &name : active) {
        if (!Has(last, name))
          changes.push_back({name, "active", "inactive"});
      }
      for (const std::string &name : last) {
        if (!Has(active, name))
          changes.push_back({name, completed(name) ? "completed" : "inactive", "active"});
      }
    }
    known = true;
    last = active;
    return changes;
  }
  void Forget() { known = false; }

private:
  static bool Has(const std::vector<std::string> &list, const std::string &name) {
    return std::find(list.begin(), list.end(), name) != list.end();
  }

  bool known = false;
  std::vector<std::string> last;
};

} // namespace LuaWatch
