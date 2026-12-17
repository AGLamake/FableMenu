#include "ApiObjects.h"

#include "../LuaMenu.h"
#include "../LuaNameRule.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

namespace Api {

namespace {

const char *const metaName = "fm.api";
const char *const axes[] = {"x", "y", "z"};
const char *const channels[] = {"r", "g", "b"};
const int busyFrames = 600;

Model model;
Host host;
std::map<std::string, Native> &Natives() {
  static std::map<std::string, Native> all;
  return all;
}
std::map<std::string, Items> &Sources() {
  static std::map<std::string, Items> all;
  return all;
}
int busyCount = 0;

std::string Text(const std::string &key, const std::string &english) {
  return host.text ? host.text(key, english) : english;
}

std::string Fill(const std::string &text, const std::string &first, const std::string &second) {
  std::string result;
  for (size_t i = 0; i < text.size(); i++) {
    if (text[i] == '%' && i + 1 < text.size() && (text[i + 1] == '1' || text[i + 1] == '2'))
      result += text[++i] == '1' ? first : second;
    else
      result += text[i];
  }
  return result;
}

std::string Short(float value) {
  char text[32];
  snprintf(text, sizeof(text), "%g", value);
  return text;
}

Object *Self(lua_State *L) { return static_cast<Object *>(luaL_checkudata(L, 1, metaName)); }

const Items *SourceOf(const std::string &key) {
  const auto found = Sources().find(key);
  return found == Sources().end() ? nullptr : &found->second;
}

const Native *NativeOf(const Member &member) {
  const auto found = Natives().find(member.source);
  return found == Natives().end() ? nullptr : &found->second;
}

const MenuFunction *Function(const std::string &id) { return host.find ? host.find(id) : nullptr; }

int Unavailable(lua_State *L, const std::string &name) {
  if (host.inGame && !host.inGame())
    return Fail(L, "no_hero", "api_no_hero", "there is no hero now");
  return Fail(L, "unavailable", "api_unavailable", "'%1' can't be used now", name);
}

// the menu function behind the member, an error if it can't be used now
const MenuFunction &Menu(lua_State *L, const Member &member) {
  const MenuFunction *fn = LuaMenu::Ready() ? Function(member.source) : nullptr;
  if (!fn || fn->kind == FnKind::Block || !LuaMenu::Usable(*fn))
    Unavailable(L, member.name);
  return *fn;
}

std::vector<std::string> OptionIds(const Member &member, int owner) {
  if (member.list.empty())
    return member.options;
  std::vector<std::string> ids;
  if (const Items *items = SourceOf(member.list)) {
    const int count = items->count(owner);
    for (int i = 0; i < count; i++)
      ids.push_back(items->id(owner, i));
  }
  return ids;
}

void PushValue(lua_State *L, const Member &member, const MenuFunction &fn, const Object &self) {
  const LuaMenu::Value value = LuaMenu::Read(fn);
  switch (fn.kind) {
  case FnKind::Toggle:
    lua_pushboolean(L, value.on != member.inverted);
    break;
  case FnKind::Number:
  case FnKind::Slider:
    if (member.type == Type::Int)
      lua_pushinteger(L, static_cast<lua_Integer>(std::floor(value.number / member.scale + 0.5f)));
    else
      lua_pushnumber(L, value.number / member.scale);
    break;
  case FnKind::Choice: {
    const std::vector<std::string> ids = OptionIds(member, self.item);
    lua_pushstring(L, value.choice >= 0 && value.choice < static_cast<int>(ids.size()) ? ids[value.choice].c_str()
                                                                                       : "");
    break;
  }
  case FnKind::Text:
    lua_pushstring(L, value.text.c_str());
    break;
  case FnKind::Color:
    PushTriple(L, value.floats, channels);
    break;
  case FnKind::Vector:
    PushTriple(L, value.floats, axes);
    break;
  default:
    Unavailable(L, member.name);
  }
}

// the value at 3 as the menu takes it
LuaMenu::Value Convert(lua_State *L, int index, const Member &member, const MenuFunction &fn, const Object &self) {
  LuaMenu::Value value;
  const char *name = member.name.c_str();
  switch (fn.kind) {
  case FnKind::Toggle:
    value.on = Boolean(L, index, name) != member.inverted;
    break;
  case FnKind::Number:
  case FnKind::Slider: {
    const double given = member.type == Type::Int ? Integer(L, index, name) : Number(L, index, name);
    float min = fn.min, max = fn.max;
    if (fn.range)
      fn.range(min, max);
    float raw = static_cast<float>(given) * member.scale;
    if (fn.step >= 1.0f)
      raw = std::floor(raw + 0.5f);
    // past the ends only where the menu takes a typed number
    if (!(fn.flags & FnTyped) && (raw < min - 0.0001f || raw > max + 0.0001f))
      Fail(L, "out_of_range", "api_out_of_range", "'%1' takes %2", member.name,
           Short(min / member.scale) + " .. " + Short(max / member.scale));
    value.number = raw;
    break;
  }
  case FnKind::Choice: {
    const std::vector<std::string> ids = OptionIds(member, self.item);
    if (!member.list.empty()) {
      value.choice = ItemArg(L, index, member.list, self.item);
    } else {
      const std::string given = String(L, index, name);
      value.choice = -1;
      for (size_t i = 0; i < ids.size(); i++) {
        if (LuaNameRule::Same(given.c_str(), ids[i].c_str()))
          value.choice = static_cast<int>(i);
      }
      if (value.choice < 0)
        Fail(L, "bad_value", "api_no_option", "'%1' has no option '%2'", member.name, given);
    }
    if (LuaMenu::Direct() && value.choice >= static_cast<int>(fn.choices().size()))
      Unavailable(L, member.name);
    break;
  }
  case FnKind::Text:
    value.text = String(L, index, name);
    break;
  case FnKind::Color:
  case FnKind::Vector:
    Vector(L, index, name, value.floats);
    break;
  default:
    Unavailable(L, member.name);
  }
  return value;
}

int Done(lua_State *L, int, lua_KContext) {
  (void)L;
  return 0;
}

// a script on another thread than the menu waits a frame for it
int Settle(lua_State *L) {
  if (!LuaMenu::Direct() && lua_isyieldable(L))
    return lua_yieldk(L, 0, 0, Done);
  return 0;
}

void PushObject(lua_State *L, const Object &object, int parent) {
  if (parent)
    parent = lua_absindex(L, parent);
  *static_cast<Object *>(lua_newuserdatauv(L, sizeof(Object), 1)) = object;
  if (parent) {
    lua_pushvalue(L, parent);
    lua_setiuservalue(L, -2, 1);
  }
  luaL_setmetatable(L, metaName);
}

// an entry of the set object at 'parent', or of a set by its class
void PushEntry(lua_State *L, const Class &set, int item, int owner, void *data, int parent) {
  const Items *items = SourceOf(set.items);
  std::string name = items && items->cls ? items->cls(owner, item) : std::string();
  const Class *cls = model.Find(name.empty() ? set.itemClass : name);
  PushObject(L, {cls ? cls : model.Find(set.itemClass), &set, item, owner, data, nullptr}, parent);
}

// -1 when the set has no such entry
int FindItem(const Items &items, int owner, const char *key) {
  const int count = items.count(owner);
  for (int i = 0; i < count; i++) {
    if (LuaNameRule::Same(key, items.id(owner, i).c_str()) ||
        (items.definition && LuaNameRule::Same(key, items.definition(owner, i).c_str())))
      return i;
  }
  return -1;
}

int PushProperty(lua_State *L, const Member &member) {
  Object &self = *Self(L);
  if (member.native) {
    const Native *native = NativeOf(member);
    if (!native || !native->get)
      return Unavailable(L, member.name);
    lua_settop(L, 1);
    return native->get(L);
  }
  PushValue(L, member, Menu(L, member), self);
  return 1;
}

const Member *MemberArg(lua_State *L, const Class &cls, int index) {
  const std::string name = String(L, index, "name");
  const Member *member = model.FindMember(cls, name);
  if (!member)
    Fail(L, "not_found", "api_no_member", "no '%1' here", name);
  return member;
}

// whether the property can be read right now
bool Readable(lua_State *L, int object, const std::string &name) {
  object = lua_absindex(L, object);
  lua_pushcfunction(L, [](lua_State *L) -> int {
    lua_gettable(L, 1);
    return 1;
  });
  lua_pushvalue(L, object);
  lua_pushstring(L, name.c_str());
  const bool read = lua_pcall(L, 2, 1, 0) == LUA_OK;
  lua_pop(L, 1);
  return read;
}

bool Usable(lua_State *L, int object, const Member &member) {
  if (member.kind == Kind::Property)
    return Readable(L, object, member.name);
  if (member.kind == Kind::Method && !member.native) {
    const MenuFunction *fn = LuaMenu::Ready() ? Function(member.source) : nullptr;
    return fn && LuaMenu::Usable(*fn);
  }
  return true;
}

std::string Description(const Class &cls, const Member &member) {
  std::string text = Text(cls.name + "." + member.name, member.text);
  if (text.empty() && !member.native && host.hint) {
    if (const MenuFunction *fn = Function(member.source))
      text = host.hint(*fn);
  }
  return text;
}

// the class of the chain the member is written in
const Class &Owner(const Class &cls, const Member &member) {
  for (const Class *at = &cls; at; at = at->base.empty() ? nullptr : model.Find(at->base)) {
    for (const Member &own : at->members) {
      if (&own == &member)
        return *at;
    }
  }
  return cls;
}

const char *TypeName(Type type) {
  static const char *const names[] = {"", "boolean", "number", "integer", "string", "choice", "color", "vector", "any"};
  return names[static_cast<int>(type)];
}

void SetField(lua_State *L, const char *key, const std::string &value) {
  lua_pushstring(L, value.c_str());
  lua_setfield(L, -2, key);
}

void SetFlag(lua_State *L, const char *key, bool value) {
  lua_pushboolean(L, value);
  lua_setfield(L, -2, key);
}

void PushInfo(lua_State *L, int object, const Member &member) {
  object = lua_absindex(L, object);
  const Object self = *static_cast<Object *>(lua_touserdata(L, object));
  const Class &owner = Owner(*self.cls, member);
  lua_createtable(L, 0, 8);
  const Class *child = member.kind == Kind::Child ? model.Find(member.childClass) : nullptr;
  SetField(L, "kind", member.kind == Kind::Property  ? "property"
                      : member.kind == Kind::Method ? "method"
                      : child && !child->items.empty() ? "set"
                                                       : "object");
  std::string text = Description(owner, member);
  if (text.empty() && child)
    text = Text(child->name, child->text);
  SetField(L, "text", text);
  if (member.kind == Kind::Child)
    return;
  if (member.kind == Kind::Method)
    SetField(L, "args", member.args);
  else {
    SetField(L, "type", TypeName(member.type));
    SetFlag(L, "read_only", member.readOnly);
    if (!member.unit.empty())
      SetField(L, "unit", member.unit);
    if (member.type == Type::Choice) {
      const std::vector<std::string> ids = OptionIds(member, self.item);
      lua_createtable(L, static_cast<int>(ids.size()), 0);
      for (size_t i = 0; i < ids.size(); i++) {
        lua_pushstring(L, ids[i].c_str());
        lua_rawseti(L, -2, static_cast<int>(i) + 1);
      }
      lua_setfield(L, -2, "options");
    }
    const MenuFunction *fn = member.native ? nullptr : Function(member.source);
    if (fn && (fn->kind == FnKind::Number || fn->kind == FnKind::Slider)) {
      float min = fn->min, max = fn->max;
      if (fn->range && LuaMenu::Usable(*fn))
        fn->range(min, max);
      if (!(fn->flags & FnTyped)) {
        lua_pushnumber(L, min / member.scale);
        lua_setfield(L, -2, "min");
        lua_pushnumber(L, max / member.scale);
        lua_setfield(L, -2, "max");
      }
    }
  }
  SetFlag(L, "danger", member.danger);
  SetFlag(L, "wait", member.wait);
  SetFlag(L, "available", Usable(L, object, member));
}

// object:info([name])
int Info(lua_State *L) {
  Object &self = *Self(L);
  if (!lua_isnoneornil(L, 2)) {
    PushInfo(L, 1, *MemberArg(L, *self.cls, 2));
    return 1;
  }
  lua_newtable(L);
  for (const Member *member : model.Members(*self.cls)) {
    PushInfo(L, 1, *member);
    lua_setfield(L, -2, member->name.c_str());
  }
  return 1;
}

// object:available(name)
int Available(lua_State *L) {
  const Member &member = *MemberArg(L, *Self(L)->cls, 2);
  lua_pushboolean(L, Usable(L, 1, member));
  return 1;
}

// object:options(name)
int Options(lua_State *L) {
  Object &self = *Self(L);
  const Member &member = *MemberArg(L, *self.cls, 2);
  if (member.type != Type::Choice)
    Fail(L, "bad_value", "api_no_options", "'%1' has no options", member.name);
  const std::vector<std::string> ids = OptionIds(member, self.item);
  lua_createtable(L, static_cast<int>(ids.size()), 0);
  for (size_t i = 0; i < ids.size(); i++) {
    lua_pushstring(L, ids[i].c_str());
    lua_rawseti(L, -2, static_cast<int>(i) + 1);
  }
  return 1;
}

// object:reset(name) puts the game's own value back; a class may have a reset
// of its own for a call without a property
int Reset(lua_State *L) {
  Object &self = *Self(L);
  const Member *member = lua_type(L, 2) == LUA_TSTRING ? model.FindMember(*self.cls, lua_tostring(L, 2)) : nullptr;
  if (!member || member->kind != Kind::Property) {
    const Member *own = model.FindMember(*self.cls, "reset");
    const Native *native = own && own->kind == Kind::Method && own->native ? NativeOf(*own) : nullptr;
    if (native && native->call)
      return native->call(L);
    member = MemberArg(L, *self.cls, 2);
  }
  if (member->reset.empty())
    Fail(L, "bad_value", "api_no_reset", "'%1' can't be reset", member->name);
  if (member->reset[0] == '@') {
    const auto found = Natives().find(member->reset.substr(1));
    if (found == Natives().end() || !found->second.reset)
      return Unavailable(L, member->name);
    lua_settop(L, 1);
    return found->second.reset(L);
  }
  const bool off = member->reset.compare(0, 4, "off=") == 0;
  const MenuFunction *fn = LuaMenu::Ready() ? Function(off ? member->reset.substr(4) : member->reset) : nullptr;
  if (!fn || !LuaMenu::Usable(*fn))
    return Unavailable(L, member->name);
  if (off)
    LuaMenu::Write(*fn, LuaMenu::Value(), member->saved);
  else
    LuaMenu::Press(*fn, member->saved);
  return Settle(L);
}

// set:list()
int List(lua_State *L) {
  Object &self = *Self(L);
  const Items *items = SourceOf(self.cls->items);
  if (!items)
    Fail(L, "bad_value", "api_not_set", "this is not a list");
  const int count = items->count(self.item);
  lua_createtable(L, count, 0);
  for (int i = 0; i < count; i++) {
    PushEntry(L, *self.cls, i, self.item, self.data, 1);
    lua_rawseti(L, -2, i + 1);
  }
  return 1;
}

int Method(lua_State *L) {
  const Member &member = *static_cast<const Member *>(lua_touserdata(L, lua_upvalueindex(1)));
  Object *self = Test(L, 1);
  if (!self || model.FindMember(*self->cls, member.name) != &member)
    Fail(L, "bad_value", "api_use_colon", "write object:%1(), with a colon", member.name);
  if (member.native) {
    const Native *native = NativeOf(member);
    if (!native || !native->call)
      return Unavailable(L, member.name);
    busyCount = 0;
    return native->call(L);
  }
  LuaMenu::Press(Menu(L, member), member.saved);
  return Settle(L);
}

int Index(lua_State *L) {
  Object &self = *Self(L);
  if (lua_type(L, 2) == LUA_TNUMBER) {
    const Member *at = model.FindMember(*self.cls, "[]");
    const Native *native = at ? NativeOf(*at) : nullptr;
    if (native && native->get)
      return native->get(L);
  }
  if (lua_type(L, 2) != LUA_TSTRING) {
    Fail(L, "not_found", "api_no_member", "no '%1' here", luaL_tolstring(L, 2, nullptr));
  }
  const std::string key = lua_tostring(L, 2);
  const Member *member = key == "reset" ? nullptr : model.FindMember(*self.cls, key);
  if (member) {
    switch (member->kind) {
    case Kind::Property:
      return PushProperty(L, *member);
    case Kind::Method:
      lua_pushlightuserdata(L, const_cast<Member *>(member));
      lua_pushcclosure(L, Method, 1);
      return 1;
    case Kind::Child:
      if (member->native) {
        const Native *native = NativeOf(*member);
        bool there = false;
        if (native && native->get) {
          lua_pushcfunction(L, native->get);
          lua_pushvalue(L, 1);
          lua_call(L, 1, 1);
          there = lua_toboolean(L, -1) != 0;
          lua_pop(L, 1);
        }
        if (!there) {
          lua_pushnil(L);
          return 1;
        }
      }
      PushObject(L, {model.Find(member->childClass), nullptr, self.item, self.owner, self.data, nullptr}, 1);
      return 1;
    }
  }
  static const struct {
    const char *name;
    lua_CFunction fn;
  } common[] = {{"info", Info}, {"available", Available}, {"reset", Reset}, {"options", Options}};
  for (const auto &each : common) {
    if (key == each.name) {
      lua_pushcfunction(L, each.fn);
      return 1;
    }
  }
  if (self.set && (key == "id" || key == "name")) {
    const Items *items = SourceOf(self.set->items);
    const std::string value = key == "id" ? items->id(self.owner, self.item) : items->name(self.owner, self.item);
    lua_pushstring(L, value.c_str());
    return 1;
  }
  if (!self.cls->items.empty()) {
    if (key == "list") {
      lua_pushcfunction(L, List);
      return 1;
    }
    const Items *items = SourceOf(self.cls->items);
    const int item = items ? FindItem(*items, self.item, key.c_str()) : -1;
    if (item >= 0) {
      PushEntry(L, *self.cls, item, self.item, self.data, 1);
      return 1;
    }
  }
  return Fail(L, "not_found", "api_no_member", "no '%1' here", key);
}

int NewIndex(lua_State *L) {
  Object *self = Self(L);
  std::string key = luaL_tolstring(L, 2, nullptr);
  lua_pop(L, 1);
  // [] takes the number and the value
  const bool indexed = lua_type(L, 2) == LUA_TNUMBER;
  const Member *member = model.FindMember(*self->cls, indexed ? "[]" : key.c_str());
  if (!member && !self->cls->items.empty()) {
    // set.name = x is set.name.value = x
    const Items *items = SourceOf(self->cls->items);
    const int item = items ? FindItem(*items, self->item, key.c_str()) : -1;
    if (item >= 0) {
      PushEntry(L, *self->cls, item, self->item, self->data, 1);
      lua_replace(L, 1);
      self = Self(L);
      member = model.FindMember(*self->cls, "value");
    }
  }
  if (!member)
    return Fail(L, "not_found", "api_no_member", "no '%1' here", key);
  if (member->kind != Kind::Property || member->readOnly)
    return Fail(L, "read_only", "api_read_only", "'%1' can't be changed", key);
  if (member->native) {
    const Native *native = NativeOf(*member);
    if (!native || !native->set)
      return Unavailable(L, key);
    if (!indexed)
      lua_remove(L, 2);
    busyCount = 0;
    return native->set(L);
  }
  const MenuFunction &fn = Menu(L, *member);
  const LuaMenu::Value value = Convert(L, 3, *member, fn, *self);
  LuaMenu::Write(fn, value, member->saved);
  return Settle(L);
}

int ToString(lua_State *L) {
  Object &self = *Self(L);
  std::string text;
  if (self.set)
    text = SourceOf(self.set->items)->id(self.owner, self.item);
  else if (host.describe)
    text = host.describe(self);
  if (text.empty())
    text = self.cls->name;
  lua_pushstring(L, text.c_str());
  return 1;
}

int Equals(lua_State *L) {
  const Object *first = Test(L, 1), *second = Test(L, 2);
  bool same = first && second && first->cls == second->cls && first->item == second->item &&
              first->owner == second->owner;
  if (same && first->data != second->data)
    same = host.same && host.same(*first, *second);
  lua_pushboolean(L, same);
  return 1;
}

int Collect(lua_State *L) {
  Object *self = static_cast<Object *>(lua_touserdata(L, 1));
  if (self->release && self->data)
    self->release(self->data);
  self->data = nullptr;
  return 0;
}

int Next(lua_State *L) {
  Object &self = *Self(L);
  const Items *items = SourceOf(self.cls->items);
  const int item = static_cast<int>(lua_tointeger(L, lua_upvalueindex(1)));
  if (!items || item >= items->count(self.item))
    return 0;
  lua_pushinteger(L, item + 1);
  lua_replace(L, lua_upvalueindex(1));
  lua_pushstring(L, items->id(self.item, item).c_str());
  PushEntry(L, *self.cls, item, self.item, self.data, 1);
  return 2;
}

int Pairs(lua_State *L) {
  if (Self(L)->cls->items.empty())
    Fail(L, "bad_value", "api_not_set", "this is not a list");
  lua_pushinteger(L, 0);
  lua_pushcclosure(L, Next, 1);
  lua_pushvalue(L, 1);
  lua_pushnil(L);
  return 3;
}

// the global objects can't be overwritten by a script
int GlobalIndex(lua_State *L) {
  lua_pushvalue(L, 2);
  lua_rawget(L, lua_upvalueindex(1));
  return 1;
}

int GlobalNewIndex(lua_State *L) {
  lua_pushvalue(L, 2);
  if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL)
    return Fail(L, "read_only", "api_read_only", "'%1' can't be changed", luaL_tolstring(L, 2, nullptr));
  lua_pop(L, 1);
  lua_rawset(L, 1);
  return 0;
}

int ErrorText(lua_State *L) {
  lua_getfield(L, 1, "text");
  return 1;
}

int ReadOnlyCopy(lua_State *L) {
  return Fail(L, "read_only", "api_copy", "'%1' is a copy, assign the whole value", luaL_tolstring(L, 2, nullptr));
}

int PrintTriple(lua_State *L) {
  std::string text;
  for (const char *const *keys : {axes, channels}) {
    if (lua_getfield(L, 1, keys[0]) == LUA_TNIL) {
      lua_pop(L, 1);
      continue;
    }
    lua_pop(L, 1);
    for (int i = 0; i < 3; i++) {
      lua_getfield(L, 1, keys[i]);
      char part[32];
      snprintf(part, sizeof(part), "%s%s=%.2f", i ? " " : "", keys[i], lua_tonumber(L, -1));
      lua_pop(L, 1);
      text += part;
    }
  }
  lua_pushstring(L, text.c_str());
  return 1;
}

void Walk(const Class &cls, const std::string &path, int depth, std::vector<std::string> &names) {
  if (depth > 4)
    return;
  for (const Member *member : model.Members(cls)) {
    const std::string name = path + "." + member->name;
    names.push_back(name);
    if (member->kind == Kind::Child)
      Walk(*model.Find(member->childClass), name, depth + 1, names);
  }
  const Items *items = SourceOf(cls.items);
  if (!items)
    return;
  const int count = items->count(-1);
  for (int i = 0; i < count; i++) {
    const std::string name = path + "." + items->id(-1, i);
    names.push_back(name);
    std::string own = items->cls ? items->cls(-1, i) : std::string();
    if (const Class *item = model.Find(own.empty() ? cls.itemClass : own))
      Walk(*item, name, depth + 2, names);
  }
}

} // namespace

void Bind(const std::string &key, const Native &native) { Natives()[key] = native; }

void Source(const std::string &key, const Items &items) { Sources()[key] = items; }

const Model &Description() { return model; }

int Applied(lua_State *L) { return Settle(L); }

std::string ItemId(const std::string &source, int i) {
  const Items *items = SourceOf(source);
  return items && i >= 0 && i < items->count(-1) ? items->id(-1, i) : std::string();
}

bool Open(lua_State *L, const char *spec, const Host &with, std::string &error) {
  if (!Parse(spec, model, error))
    return false;
  host = with;

  if (luaL_newmetatable(L, metaName)) {
    const luaL_Reg events[] = {{"__index", Index},   {"__newindex", NewIndex}, {"__tostring", ToString},
                               {"__eq", Equals},     {"__gc", Collect},        {"__pairs", Pairs},
                               {nullptr, nullptr}};
    luaL_setfuncs(L, events, 0);
    // scripts can't reach the metatable and break the object
    lua_pushstring(L, "fm.object");
    lua_setfield(L, -2, "__metatable");
  }
  lua_pop(L, 1);

  lua_newtable(L);
  for (const Global &global : model.globals) {
    PushObject(L, {model.Find(global.cls), nullptr, -1, -1, nullptr, nullptr}, 0);
    lua_setfield(L, -2, global.name.c_str());
  }
  lua_pushglobaltable(L);
  lua_createtable(L, 0, 3);
  lua_pushvalue(L, -3);
  lua_pushcclosure(L, GlobalIndex, 1);
  lua_setfield(L, -2, "__index");
  lua_pushvalue(L, -3);
  lua_pushcclosure(L, GlobalNewIndex, 1);
  lua_setfield(L, -2, "__newindex");
  lua_pushboolean(L, 0);
  lua_setfield(L, -2, "__metatable");
  lua_setmetatable(L, -2);
  lua_pop(L, 2);
  return true;
}

void Push(lua_State *L, const char *cls, void *data, void (*release)(void *)) {
  PushObject(L, {model.Find(cls), nullptr, -1, -1, data, release}, 0);
}

void PushItem(lua_State *L, const char *set, int item, int owner) {
  PushEntry(L, *model.Find(set), item, owner, nullptr, 0);
}

bool PushItemById(lua_State *L, const char *set, const char *id) {
  const Class *cls = model.Find(set);
  const Items *items = cls ? SourceOf(cls->items) : nullptr;
  const int item = items ? FindItem(*items, -1, id) : -1;
  if (item < 0)
    return false;
  PushItem(L, set, item);
  return true;
}

Object *Test(lua_State *L, int index) { return static_cast<Object *>(luaL_testudata(L, index, metaName)); }

Object &Check(lua_State *L, int index, const char *cls) {
  Object *object = Test(L, index);
  if (!object || !model.Is(*object->cls, cls))
    Fail(L, "bad_value", "api_need", "a %1 is needed here", cls);
  return *object;
}

int ItemArg(lua_State *L, int index, const std::string &source, int owner) {
  const Items *items = SourceOf(source);
  if (!items)
    return Unavailable(L, source), 0;
  if (const Object *object = Test(L, index)) {
    if (object->set && object->set->items == source)
      return object->item;
  }
  if (lua_type(L, index) != LUA_TSTRING)
    Fail(L, "bad_value", "api_need_id", "an id is needed here, like '%1'",
         items->count(owner) ? items->id(owner, 0) : source);
  const char *key = lua_tostring(L, index);
  const int item = FindItem(*items, owner, key);
  if (item < 0)
    Fail(L, "not_found", "api_no_item", "nothing named '%1'", key);
  return item;
}

int Fail(lua_State *L, const char *code, const char *key, const char *english, const std::string &first,
         const std::string &second) {
  const std::string message = Fill(Text(key, english), first, second);
  lua_createtable(L, 0, 3);
  SetField(L, "code", code);
  SetField(L, "message", message);
  luaL_where(L, 1);
  const std::string where = lua_tostring(L, -1);
  lua_pop(L, 1);
  SetField(L, "text", where + message);
  if (luaL_newmetatable(L, "fm.error")) {
    lua_pushcfunction(L, ErrorText);
    lua_setfield(L, -2, "__tostring");
  }
  lua_setmetatable(L, -2);
  return lua_error(L);
}

double Number(lua_State *L, int index, const char *name) {
  if (lua_type(L, index) != LUA_TNUMBER || !std::isfinite(lua_tonumber(L, index)))
    Fail(L, "bad_value", "api_need_number", "'%1' needs a number", name);
  return lua_tonumber(L, index);
}

int Integer(lua_State *L, int index, const char *name) {
  const double value = Number(L, index, name);
  if (value != std::floor(value) || value > 2147483647.0 || value < -2147483647.0)
    Fail(L, "bad_value", "api_need_integer", "'%1' needs a whole number", name);
  return static_cast<int>(value);
}

bool Boolean(lua_State *L, int index, const char *name) {
  if (!lua_isboolean(L, index))
    Fail(L, "bad_value", "api_need_boolean", "'%1' needs true or false", name);
  return lua_toboolean(L, index) != 0;
}

std::string String(lua_State *L, int index, const char *name) {
  if (lua_type(L, index) != LUA_TSTRING)
    Fail(L, "bad_value", "api_need_string", "'%1' needs a string", name);
  return lua_tostring(L, index);
}

void Vector(lua_State *L, int index, const char *name, float (&vector)[3]) {
  index = lua_absindex(L, index);
  float value[3];
  bool good = lua_istable(L, index);
  for (int i = 0; good && i < 3; i++) {
    // {x=}, {r=} or {1, 2, 3}
    if (lua_getfield(L, index, axes[i]) == LUA_TNIL) {
      lua_pop(L, 1);
      if (lua_getfield(L, index, channels[i]) == LUA_TNIL) {
        lua_pop(L, 1);
        lua_geti(L, index, i + 1);
      }
    }
    good = lua_type(L, -1) == LUA_TNUMBER && std::isfinite(lua_tonumber(L, -1));
    value[i] = static_cast<float>(lua_tonumber(L, -1));
    lua_pop(L, 1);
  }
  if (!good)
    Fail(L, "bad_value", "api_need_vector", "'%1' needs three numbers {x, y, z}", name);
  // all of it or nothing
  memcpy(vector, value, sizeof(value));
}

void PushTriple(lua_State *L, const float *values, const char *const *keys) {
  lua_newtable(L);
  lua_createtable(L, 0, 4);
  lua_createtable(L, 0, 3);
  for (int i = 0; i < 3; i++) {
    lua_pushnumber(L, values[i]);
    lua_setfield(L, -2, keys[i]);
  }
  lua_setfield(L, -2, "__index");
  lua_pushcfunction(L, ReadOnlyCopy);
  lua_setfield(L, -2, "__newindex");
  lua_pushcfunction(L, PrintTriple);
  lua_setfield(L, -2, "__tostring");
  lua_pushboolean(L, 0);
  lua_setfield(L, -2, "__metatable");
  lua_setmetatable(L, -2);
}

void PushVector(lua_State *L, float x, float y, float z) {
  const float values[] = {x, y, z};
  PushTriple(L, values, axes);
}

int Busy(lua_State *L, lua_CFunction action) {
  if (!lua_isyieldable(L) || busyCount >= busyFrames)
    return Fail(L, "busy", "api_busy", "the game is busy, try again later");
  lua_pushinteger(L, busyCount + 1);
  lua_pushlightuserdata(L, reinterpret_cast<void *>(action));
  return lua_yieldk(L, 0, 0, [](lua_State *L, int, lua_KContext) -> int {
    const lua_CFunction again = reinterpret_cast<lua_CFunction>(lua_touserdata(L, -1));
    busyCount = static_cast<int>(lua_tointeger(L, -2));
    lua_pop(L, 2);
    return again(L);
  });
}

std::vector<std::string> Names() {
  std::vector<std::string> names;
  for (const Global &global : model.globals) {
    names.push_back(global.name);
    Walk(*model.Find(global.cls), global.name, 0, names);
  }
  return names;
}

std::vector<std::string> Describe(lua_State *L, int index, const std::string &member) {
  Object *self = Test(L, index);
  std::vector<std::string> lines;
  if (!self)
    return lines;
  for (const Member *each : model.Members(*self->cls)) {
    if (!member.empty() && each->name != member)
      continue;
    const Class &owner = Owner(*self->cls, *each);
    std::string text = Description(owner, *each);
    if (text.empty() && each->kind == Kind::Child) {
      const Class *child = model.Find(each->childClass);
      text = Text(child->name, child->text);
    }
    std::string line = (each->kind == Kind::Method ? ":" : ".") + each->name + each->args;
    if (!text.empty())
      line += " - " + text;
    lines.push_back(line);
  }
  return lines;
}

} // namespace Api
