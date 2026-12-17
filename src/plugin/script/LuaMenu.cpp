#include "LuaMenu.h"

#include <atomic>
#include <map>
#include <mutex>
#include <vector>

namespace LuaMenu {

namespace {

struct Action {
  const MenuFunction *fn;
  Value value;
  std::function<void()> call;
  bool saved;
};

Host host;
std::atomic<bool> ready{false};

std::mutex lock;
std::vector<Action> queue;
// what was set and not applied yet, so reading it back gives the new value
std::map<std::string, Value> waiting;

void Add(Action action) {
  {
    std::lock_guard<std::mutex> guard(lock);
    if (action.fn && action.fn->kind != FnKind::Button)
      waiting[action.fn->id] = action.value;
    queue.push_back(std::move(action));
  }
  if (Direct())
    Apply();
}

void Do(const Action &action) {
  if (action.call) {
    action.call();
    return;
  }
  const MenuFunction &fn = *action.fn;
  const Value &value = action.value;
  if (!Usable(fn)) {
    if (host.failed)
      host.failed(fn.id);
    return;
  }
  // a switch already there is left alone, as a click would not happen
  if (fn.kind == FnKind::Toggle && fn.getBool() == value.on)
    return;
  if (fn.kind == FnKind::Choice && value.choice >= static_cast<int>(fn.choices().size())) {
    if (host.failed)
      host.failed(fn.id);
    return;
  }
  if (host.changing && fn.kind != FnKind::Button)
    host.changing(fn);
  switch (fn.kind) {
  case FnKind::Toggle: fn.setBool(value.on); break;
  case FnKind::Number:
  case FnKind::Slider: fn.setNumber(value.number); break;
  case FnKind::Choice: fn.setChoice(value.choice); break;
  case FnKind::Text: fn.setText(value.text); break;
  case FnKind::Color:
  case FnKind::Vector: fn.setFloats(value.floats); break;
  case FnKind::Button: fn.run(); break;
  case FnKind::Block: break;
  }
}

} // namespace

void Configure(const Host &with) { host = with; }

void SetReady() { ready = true; }

bool Ready() { return ready; }

bool Usable(const MenuFunction &fn) { return !host.usable || host.usable(fn); }

bool Direct() { return !host.direct || host.direct(); }

Value Read(const MenuFunction &fn) {
  Value value;
  {
    std::lock_guard<std::mutex> guard(lock);
    const auto found = waiting.find(fn.id);
    if (found != waiting.end())
      return found->second;
  }
  switch (fn.kind) {
  case FnKind::Toggle: value.on = fn.getBool(); break;
  case FnKind::Number:
  case FnKind::Slider: value.number = fn.getNumber(); break;
  case FnKind::Choice: value.choice = fn.getChoice(); break;
  case FnKind::Text: value.text = fn.getText(); break;
  case FnKind::Color:
  case FnKind::Vector: fn.getFloats(value.floats); break;
  default: break;
  }
  return value;
}

void Write(const MenuFunction &fn, const Value &value, bool saved) { Add({&fn, value, nullptr, saved}); }

void Press(const MenuFunction &fn, bool saved) { Add({&fn, Value(), nullptr, saved}); }

void Post(std::function<void()> call) { Add({nullptr, Value(), std::move(call), false}); }

void Apply() {
  std::vector<Action> actions;
  {
    std::lock_guard<std::mutex> guard(lock);
    actions.swap(queue);
  }
  for (const Action &action : actions) {
    if (host.quiet)
      host.quiet(!action.saved);
    Do(action);
    if (host.quiet)
      host.quiet(false);
  }
  std::lock_guard<std::mutex> guard(lock);
  // what was queued meanwhile still waits
  for (const Action &action : actions) {
    if (action.fn)
      waiting.erase(action.fn->id);
  }
  for (const Action &action : queue) {
    if (action.fn && action.fn->kind != FnKind::Button)
      waiting[action.fn->id] = action.value;
  }
}

void Clear() {
  std::lock_guard<std::mutex> guard(lock);
  queue.clear();
  waiting.clear();
}

} // namespace LuaMenu
