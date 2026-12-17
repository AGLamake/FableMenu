#include "LuaHelp.h"
#include "api/ApiModel.h"
#include "api/ApiObjects.h"
#include "api/ApiSpec.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace LuaHelp {

namespace {

struct Entry {
  // the name in scripts, also the key of [ConsoleHelp]
  const char *name;
  // "" for a value
  const char *args;
  const char *text;
};

// the functions of the scripts; the objects are described by the API
const Entry entries[] = {
    {"help", "([name])", "modules and functions, or one of them"},
    {"print", "(...)", "writes to the console and the log"},
    {"notify", "(text)", "a message on the screen"},
    {"wait", "(seconds)", "pauses the task, the game goes on"},
    {"wait_frames", "([count])", "pauses the task for frames"},
    {"spawn", "(fn)", "runs a function as a new task"},
    {"tasks", "()", "lists the tasks"},
    {"stop", "(id or name)", "stops tasks"},
    {"stopall", "()", "stops all other tasks"},
    {"on", "(event, fn)", "calls fn(e) on an event: load, region, hour, hero_death, quest, combat, hit, use, death, pickup, xp"},
    {"off", "(id)", "removes a handler of on()"},
    {"run", "(name, ...)", "runs a script of FableMenu\\scripts"},
    {"require", "(name)", "loads a script of FableMenu\\scripts as a module"},
    {"bind", "(key, fn or code or script)", "does it when the key is pressed"},
    {"unbind", "(key)", "removes a bind"},
    {"binds", "()", "lists the binds"},

    {"native.read", "(address, type)", "reads memory"},
    {"native.write", "(address, type, value)", "writes memory"},
    {"native.call", "(address, convention, result, ...)", "calls a function of the game"},
    {"native.hook", "(address, convention, signature, fn)", "calls fn instead of a function, returns an id"},
    {"native.unhook", "(id)", "takes a hook off"},
    {"call_original", "(...)", "in a hook: calls the function, without arguments with its own"},
};

// the items of a set that have a class of their own, by the name of the class
const struct {
  const char *cls, *id;
} namedItems[] = {{"SummonAbility", "summon"},
                  {"GhostSwordAbility", "ghost_sword"},
                  {"AssassinRushAbility", "assassin_rush"},
                  {"ShieldAbility", "physical_shield"}};

const Api::Model &Spec() {
  static const Api::Model model = [] {
    Api::Model parsed;
    std::string error;
    Api::Parse(Api::spec, parsed, error);
    return parsed;
  }();
  return model;
}

void AddMembers(std::vector<Info> &list, const Api::Class &cls, const std::string &path, int depth) {
  if (depth > 3)
    return;
  const Api::Model &model = Spec();
  for (const Api::Member *member : model.Members(cls)) {
    // the class that declares it names the text
    const Api::Class *owner = &cls;
    while (!owner->base.empty()) {
      bool declared = false;
      for (const Api::Member &own : owner->members)
        declared = declared || &own == member;
      if (declared)
        break;
      owner = model.Find(owner->base);
    }
    const std::string joint = member->kind == Api::Kind::Method ? ":" : ".";
    Info info = {path + joint + member->name, member->args, member->text, owner->name + "." + member->name,
                 member->native || member->source.empty() ? "" : member->source};
    if (member->kind == Api::Kind::Child) {
      const Api::Class &child = *model.Find(member->childClass);
      if (info.text.empty())
        info.text = child.text;
      list.push_back(info);
      AddMembers(list, child, info.name, depth + 1);
    } else {
      list.push_back(info);
    }
  }
  if (cls.itemClass.empty())
    return;
  const Api::Class &item = *model.Find(cls.itemClass);
  AddMembers(list, item, path + ".<id>", depth + 1);
  for (const auto &named : namedItems) {
    const Api::Class *own = model.Find(named.cls);
    if (!own || own->base != item.name)
      continue;
    for (const Api::Member &member : own->members)
      list.push_back({path + "." + named.id + (member.kind == Api::Kind::Method ? ":" : ".") + member.name,
                      member.args, member.text, own->name + "." + member.name,
                      member.native ? "" : member.source});
  }
}

struct State {
  Translate translate;
  Messages messages;
};

bool StartsWith(const std::string &text, const std::string &prefix) {
  return text.compare(0, prefix.size(), prefix) == 0;
}

std::string Format(const std::string &format, const char *value) {
  char text[512];
  snprintf(text, sizeof(text), format.c_str(), value);
  return text;
}

void Out(lua_State *L, const std::string &line) {
  LuaSandbox::Charge(L);
  LuaSandbox::Print(L, LuaSandbox::LineKind::Output, line);
}

void Line(lua_State *L, const State &state, const Entry &entry) {
  Out(L, std::string(entry.name) + entry.args + " - " + state.translate(entry.name, entry.text));
}

void Lines(lua_State *L, const std::vector<std::string> &lines) {
  for (const std::string &line : lines)
    Out(L, line);
}

// reads object[key] without stopping help() at an error
int Field(lua_State *L) {
  lua_gettable(L, 1);
  return 1;
}

bool Get(lua_State *L, const std::string &key) {
  lua_pushcfunction(L, Field);
  lua_insert(L, -2);
  lua_pushlstring(L, key.c_str(), key.size());
  if (lua_pcall(L, 2, 1, 0) == LUA_OK)
    return true;
  lua_pop(L, 1);
  return false;
}

// an object, or a property or method of one, by the path a script writes
bool Object(lua_State *L, const std::string &asked) {
  std::vector<std::string> parts;
  for (size_t start = 0; start <= asked.size();) {
    const size_t end = asked.find_first_of(".:", start);
    parts.push_back(asked.substr(start, end == std::string::npos ? end : end - start));
    if (end == std::string::npos)
      break;
    start = end + 1;
  }
  lua_getglobal(L, parts[0].c_str());
  for (size_t i = 1; i < parts.size(); i++) {
    if (!Api::Test(L, -1))
      break;
    const std::vector<std::string> member = Api::Describe(L, -1, parts[i]);
    if (i + 1 == parts.size() && !member.empty()) {
      Lines(L, member);
      lua_pop(L, 1);
      return true;
    }
    if (!Get(L, parts[i])) {
      return false;
    }
  }
  const bool found = Api::Test(L, -1) != nullptr;
  if (found)
    Lines(L, Api::Describe(L, -1));
  lua_pop(L, 1);
  return found;
}

int Help(lua_State *L) {
  const State &state = **static_cast<State **>(lua_touserdata(L, lua_upvalueindex(1)));
  if (lua_isnoneornil(L, 1)) {
    std::string list;
    for (const Api::Global &global : Spec().globals)
      list += global.name + ", ";
    LuaSandbox::Print(L, LuaSandbox::LineKind::Info, Format(state.messages.modules, (list + "native").c_str()));
    for (const Entry &entry : entries) {
      if (!strchr(entry.name, '.'))
        Line(L, state, entry);
    }
    return 0;
  }

  if (Api::Test(L, 1)) {
    Lines(L, Api::Describe(L, 1));
    return 0;
  }
  const std::string asked = luaL_checkstring(L, 1);
  bool found = false;
  for (const Entry &entry : entries) {
    if (asked == entry.name || StartsWith(entry.name, asked + ".")) {
      Line(L, state, entry);
      found = true;
    }
  }
  if (!found && !Object(L, asked))
    LuaSandbox::Print(L, LuaSandbox::LineKind::Error, Format(state.messages.unknown, asked.c_str()));
  return 0;
}

int Collect(lua_State *L) {
  delete *static_cast<State **>(lua_touserdata(L, 1));
  return 0;
}

// a name a script can write
bool IsName(const char *text) {
  if (!*text || (*text >= '0' && *text <= '9'))
    return false;
  for (; *text; text++) {
    if (!isalnum(static_cast<unsigned char>(*text)) && *text != '_')
      return false;
  }
  return true;
}

// the string keys of the table on top, without metamethods
template <typename Each> void ForKeys(lua_State *L, Each each) {
  lua_pushnil(L);
  while (lua_next(L, -2)) {
    if (lua_type(L, -2) == LUA_TSTRING && IsName(lua_tostring(L, -2)))
      each(lua_tostring(L, -2));
    lua_pop(L, 1);
  }
}

bool IsWordChar(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == ':'; }

} // namespace

void Install(lua_State *L, Translate translate, const Messages &texts) {
  // freed with the state
  *static_cast<State **>(lua_newuserdatauv(L, sizeof(State *), 0)) = new State{std::move(translate), texts};
  lua_createtable(L, 0, 1);
  lua_pushcfunction(L, Collect);
  lua_setfield(L, -2, "__gc");
  lua_setmetatable(L, -2);
  lua_pushcclosure(L, Help, 1);
  lua_setglobal(L, "help");
}

std::vector<std::string> Names(lua_State *L) {
  std::vector<std::string> names;
  lua_pushglobaltable(L);
  lua_pushnil(L);
  while (lua_next(L, -2)) {
    if (lua_type(L, -2) == LUA_TSTRING && IsName(lua_tostring(L, -2))) {
      const std::string global = lua_tostring(L, -2);
      names.push_back(global);
      if (lua_istable(L, -1) && global != "_G")
        ForKeys(L, [&](const char *key) { names.push_back(global + "." + key); });
    }
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
  for (const std::string &name : Api::Names())
    names.push_back(name);
  std::sort(names.begin(), names.end());
  return names;
}

Completion Complete(const std::vector<std::string> &names, const std::string &word) {
  Completion result{word, {}};
  if (word.empty())
    return result;
  const size_t dot = word.rfind('.');
  const size_t module = dot == std::string::npos ? 0 : dot + 1;
  std::vector<std::string> matches;
  for (const std::string &name : names) {
    if (StartsWith(name, word) && name.find('.', word.size()) == std::string::npos)
      matches.push_back(name);
  }
  if (matches.empty())
    return result;
  result.word = matches[0];
  for (const std::string &match : matches) {
    size_t same = 0;
    while (same < result.word.size() && same < match.size() && result.word[same] == match[same])
      same++;
    result.word.resize(same);
  }
  if (matches.size() > 1) {
    for (const std::string &match : matches)
      result.options.push_back(match.substr(module));
  }
  return result;
}

std::vector<Info> Entries() {
  std::vector<Info> list;
  for (const Entry &entry : entries)
    list.push_back({entry.name, entry.args, entry.text, entry.name, ""});
  for (const Api::Global &global : Spec().globals) {
    const Api::Class &cls = *Spec().Find(global.cls);
    AddMembers(list, cls, global.name, 0);
  }
  return list;
}

size_t WordStart(const char *text, size_t cursor) {
  while (cursor > 0 && IsWordChar(text[cursor - 1]))
    cursor--;
  return cursor;
}

} // namespace LuaHelp
