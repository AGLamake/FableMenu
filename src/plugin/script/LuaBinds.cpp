#include "LuaBinds.h"
#include <Windows.h>
#include <cstdio>

namespace LuaBinds {

using LuaSandbox::LineKind;

namespace {

struct NamedKey {
  const char *name;
  int code;
};

// letters, digits, F1-F12 and Num0-Num9 are spelled out below
const NamedKey named[] = {{"Up", VK_UP},       {"Down", VK_DOWN},   {"Left", VK_LEFT}, {"Right", VK_RIGHT},
                          {"Ins", VK_INSERT},  {"Del", VK_DELETE},  {"Home", VK_HOME}, {"End", VK_END},
                          {"PgUp", VK_PRIOR},  {"PgDn", VK_NEXT}};

bool Same(const std::string &a, const char *b) { return _stricmp(a.c_str(), b) == 0; }

// the number after a prefix, -1 if the rest is not one
int Number(const std::string &name, size_t prefix) {
  if (name.size() <= prefix || name.size() > prefix + 2 ||
      name.find_first_not_of("0123456789", prefix) != std::string::npos)
    return -1;
  return std::stoi(name.substr(prefix));
}

int KeyCode(const std::string &name) {
  if (name.size() == 1) {
    const char c = static_cast<char>(toupper(static_cast<unsigned char>(name[0])));
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : 0;
  }
  for (const NamedKey &key : named) {
    if (Same(name, key.name))
      return key.code;
  }
  if (name[0] == 'f' || name[0] == 'F') {
    const int number = Number(name, 1);
    return number >= 1 && number <= 12 ? VK_F1 + number - 1 : 0;
  }
  if (Same(name.substr(0, 3), "Num")) {
    const int number = Number(name, 3);
    return number >= 0 && number <= 9 ? VK_NUMPAD0 + number : 0;
  }
  return 0;
}

std::string Format(const std::string &format, const char *first, const char *second = "") {
  char text[512];
  snprintf(text, sizeof(text), format.c_str(), first, second);
  return text;
}

Binds &Self(lua_State *L) { return *static_cast<Binds *>(lua_touserdata(L, lua_upvalueindex(1))); }

} // namespace

int ParseKey(const std::string &name) {
  int flags = 0;
  size_t start = 0;
  for (size_t plus; (plus = name.find('+', start)) != std::string::npos; start = plus + 1) {
    const std::string modifier = name.substr(start, plus - start);
    if (Same(modifier, "Ctrl"))
      flags |= ctrlFlag;
    else if (Same(modifier, "Shift"))
      flags |= shiftFlag;
    else if (Same(modifier, "Alt"))
      flags |= altFlag;
    else
      return 0;
  }
  const std::string key = name.substr(start);
  const int code = key.empty() ? 0 : KeyCode(key);
  return code ? code | flags : 0;
}

std::string KeyName(int key) {
  std::string name;
  if (key & ctrlFlag)
    name += "Ctrl+";
  if (key & shiftFlag)
    name += "Shift+";
  if (key & altFlag)
    name += "Alt+";
  const int code = key & 0xFF;
  for (const NamedKey &known : named) {
    if (known.code == code)
      return name + known.name;
  }
  if (code >= VK_F1 && code <= VK_F12)
    return name + "F" + std::to_string(code - VK_F1 + 1);
  if (code >= VK_NUMPAD0 && code <= VK_NUMPAD9)
    return name + "Num" + std::to_string(code - VK_NUMPAD0);
  return name + static_cast<char>(code);
}

Binds::Binds(lua_State *state, LuaTasks::Scheduler &tasks, const std::string &dir,
             const LuaScripts::Messages &scriptTexts, const Messages &texts, Owner keyOwner)
    : main(state), scheduler(tasks), scriptsDir(dir), scriptMessages(scriptTexts), messages(texts),
      owner(std::move(keyOwner)) {
  const luaL_Reg functions[] = {{"bind", LuaBind}, {"unbind", LuaUnbind}, {"binds", LuaList}};
  for (const luaL_Reg &function : functions) {
    lua_pushlightuserdata(main, this);
    lua_pushcclosure(main, function.func, 1);
    lua_setglobal(main, function.name);
  }
}

bool Binds::Has(int key) const {
  std::lock_guard<std::mutex> lock(mutex);
  return actions.count(key) != 0;
}

std::vector<std::pair<std::string, std::string>> Binds::List() const {
  std::lock_guard<std::mutex> lock(mutex);
  std::vector<std::pair<std::string, std::string>> list;
  for (const auto &bound : actions)
    list.push_back({KeyName(bound.first), bound.second.ref == LUA_NOREF ? bound.second.text : messages.function});
  return list;
}

void Binds::Fire(int key) {
  Action action;
  {
    std::lock_guard<std::mutex> lock(mutex);
    const auto found = actions.find(key);
    if (found == actions.end())
      return;
    action = found->second;
  }
  if (action.ref != LUA_NOREF) {
    lua_rawgeti(main, LUA_REGISTRYINDEX, action.ref);
    if (!scheduler.Start(main, 0, KeyName(key)))
      LuaSandbox::Print(main, LineKind::Error, messages.tooMany);
    return;
  }
  const std::string script = LuaScripts::CleanName(action.text);
  if (script.empty() || !LuaScripts::Exists(scriptsDir, script)) {
    scheduler.Run(action.text, KeyName(key));
    return;
  }
  if (!LuaScripts::Load(main, scriptsDir, script, scriptMessages)) {
    LuaSandbox::Print(main, LineKind::Error, lua_tostring(main, -1));
    lua_pop(main, 1);
  } else if (!scheduler.Start(main, 0, script)) {
    LuaSandbox::Print(main, LineKind::Error, messages.tooMany);
  }
}

void Binds::Remove(int key) {
  const auto found = actions.find(key);
  if (found == actions.end())
    return;
  luaL_unref(main, LUA_REGISTRYINDEX, found->second.ref);
  actions.erase(found);
}

int Binds::LuaBind(lua_State *L) {
  Binds &self = Self(L);
  const char *name = luaL_checkstring(L, 1);
  const bool isFunction = lua_isfunction(L, 2);
  if (!isFunction && lua_type(L, 2) != LUA_TSTRING)
    return luaL_argerror(L, 2, "function or string expected");

  const int key = ParseKey(name);
  std::string error;
  if (!key) {
    error = Format(self.messages.unknownKey, name);
  } else if (!(key & (ctrlFlag | shiftFlag | altFlag)) && self.owner) {
    const std::string owner = self.owner(key);
    if (!owner.empty())
      error = Format(self.messages.taken, KeyName(key).c_str(), owner.c_str());
  }
  if (!error.empty()) {
    lua_pushboolean(L, 0);
    lua_pushstring(L, error.c_str());
    return 2;
  }

  Action action{LUA_NOREF, ""};
  if (isFunction) {
    lua_settop(L, 2);
    action.ref = luaL_ref(L, LUA_REGISTRYINDEX);
  } else {
    action.text = lua_tostring(L, 2);
  }
  std::lock_guard<std::mutex> lock(self.mutex);
  self.Remove(key);
  self.actions[key] = action;
  lua_pushboolean(L, 1);
  return 1;
}

int Binds::LuaUnbind(lua_State *L) {
  Binds &self = Self(L);
  const int key = ParseKey(luaL_checkstring(L, 1));
  std::lock_guard<std::mutex> lock(self.mutex);
  const bool bound = self.actions.count(key) != 0;
  self.Remove(key);
  lua_pushboolean(L, bound);
  return 1;
}

int Binds::LuaList(lua_State *L) {
  Binds &self = Self(L);
  std::vector<std::string> list;
  {
    std::lock_guard<std::mutex> lock(self.mutex);
    for (const auto &bound : self.actions)
      list.push_back(KeyName(bound.first) + "  " +
                     (bound.second.ref == LUA_NOREF ? bound.second.text : self.messages.function));
  }
  if (list.empty())
    list.push_back(self.messages.none);
  for (const std::string &line : list)
    LuaSandbox::Print(L, LineKind::Output, line);
  return 0;
}

} // namespace LuaBinds
