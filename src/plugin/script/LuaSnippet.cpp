#include "LuaSnippet.h"
#include <cmath>
#include <cstdio>
#include <deque>
#include <set>

namespace LuaSnippet {
namespace {

// the shortest way from a global object to the member of the function
struct Found {
  std::string path;
  const Api::Member *member = nullptr;
  // the member only gets its own value back by the function
  bool reset = false;
};

Found Find(const Api::Model &model, const std::string &id) {
  std::deque<std::pair<std::string, const Api::Class *>> waiting;
  std::set<const Api::Class *> seen;
  for (const Api::Global &global : model.globals)
    waiting.push_back({global.name, model.Find(global.cls)});

  Found reset;
  while (!waiting.empty()) {
    const std::string path = waiting.front().first;
    const Api::Class *cls = waiting.front().second;
    waiting.pop_front();
    if (!cls || !seen.insert(cls).second)
      continue;
    for (const Api::Member *member : model.Members(*cls)) {
      if (member->kind == Api::Kind::Child) {
        waiting.push_back({path + "." + member->name, model.Find(member->childClass)});
        continue;
      }
      if (!member->native && member->source == id)
        return {path, member, false};
      if (!reset.member && (member->reset == id || member->reset == "off=" + id))
        reset = {path, member, true};
    }
  }
  return reset;
}

std::string Number(float value) {
  char text[32];
  snprintf(text, sizeof(text), "%.6g", value);
  return text;
}

std::string Quoted(const std::string &text) {
  std::string out = "\"";
  for (const char symbol : text) {
    if (symbol == '"' || symbol == '\\')
      out += '\\';
    if (symbol == '\n')
      out += "\\n";
    else if (symbol != '\r')
      out += symbol;
  }
  return out + "\"";
}

std::string Triple(const MenuFunction &fn, const char *const *keys) {
  float values[3] = {};
  fn.getFloats(values);
  std::string out = "{";
  for (int i = 0; i < 3; i++)
    out += (i ? ", " : "") + std::string(keys[i]) + "=" + Number(values[i]);
  return out + "}";
}

std::string Value(const Api::Member &member, const MenuFunction &fn, const ItemId &itemId) {
  static const char *const axes[] = {"x", "y", "z"};
  static const char *const channels[] = {"r", "g", "b"};
  switch (fn.kind) {
  case FnKind::Toggle:
    return fn.getBool() != member.inverted ? "true" : "false";
  case FnKind::Number:
  case FnKind::Slider: {
    const float value = fn.getNumber() / member.scale;
    if (member.type == Api::Type::Int)
      return std::to_string(static_cast<long long>(std::floor(value + 0.5f)));
    return Number(value);
  }
  case FnKind::Choice: {
    const int choice = fn.getChoice();
    if (choice < 0)
      return std::string();
    if (!member.list.empty()) {
      const std::string id = itemId(member.list, choice);
      return id.empty() ? id : Quoted(id);
    }
    return choice < static_cast<int>(member.options.size()) ? Quoted(member.options[choice]) : std::string();
  }
  case FnKind::Text:
    return Quoted(fn.getText());
  case FnKind::Color:
    return Triple(fn, channels);
  case FnKind::Vector:
    return Triple(fn, axes);
  default:
    return std::string();
  }
}

} // namespace

std::string Command(const Api::Model &model, const MenuFunction &fn, const ItemId &itemId) {
  const Found found = Find(model, fn.id);
  if (!found.member)
    return std::string();
  const Api::Member &member = *found.member;
  if (found.reset) {
    // a switch of the game's own value only has a command when it is off
    if (fn.kind == FnKind::Toggle ? fn.getBool() : fn.kind != FnKind::Button)
      return std::string();
    return found.path + ":reset(" + Quoted(member.name) + ")";
  }
  if (member.kind == Api::Kind::Method)
    return fn.kind == FnKind::Button ? found.path + ":" + member.name + "()" : std::string();
  const std::string value = Value(member, fn, itemId);
  return value.empty() ? value : found.path + "." + member.name + " = " + value;
}

} // namespace LuaSnippet
