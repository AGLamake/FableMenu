#include "FunctionRegistry.h"
#include <deque>
#include <unordered_map>

namespace {

// a deque keeps the entries in place when more are added
std::deque<MenuFunction> &Entries() {
  static std::deque<MenuFunction> entries;
  return entries;
}

std::unordered_map<std::string, const MenuFunction *> &Index() {
  static std::unordered_map<std::string, const MenuFunction *> index;
  return index;
}

} // namespace

void RegisterFunctions(std::initializer_list<MenuFunction> list) {
  for (const MenuFunction &fn : list) {
    if (Index().count(fn.id))
      continue;
    Entries().push_back(fn);
    Index()[fn.id] = &Entries().back();
  }
}

const MenuFunction *FindFunction(const std::string &id) {
  const auto found = Index().find(id);
  return found == Index().end() ? nullptr : found->second;
}

std::vector<const MenuFunction *> AllFunctions() {
  std::vector<const MenuFunction *> all;
  for (const MenuFunction &fn : Entries())
    all.push_back(&fn);
  return all;
}
