#pragma once
#include <string>
#include <vector>

// The API of the scripts as it is described in ApiSpec: classes, their
// properties and methods, sets and the global objects. Knows nothing about Lua.
namespace Api {

enum class Kind { Property, Method, Child };
enum class Type { None, Bool, Number, Int, Text, Choice, Color, Vector, Any };

struct Member {
  std::string name;
  Kind kind = Kind::Property;
  Type type = Type::None;
  // the id of a menu function or the key of a function of the mod
  std::string source;
  bool native = false;
  // Child: the class of the object; with a source the object may be missing
  std::string childClass;
  // Choice: the ids in the order of the menu, or the key of a list in 'list'
  std::vector<std::string> options;
  std::string list;
  std::string args;
  std::string text;
  std::string unit;
  // how reset() brings the game's own back: a menu button, "off=<toggle>" or "@key"
  std::string reset;
  // the value of the menu is the script's one times this
  float scale = 1.0f;
  bool readOnly = false;
  bool inverted = false;
  bool wait = false;
  bool danger = false;
  // kept between launches of the game, the settings of the mod itself
  bool saved = false;
};

struct Class {
  std::string name, base;
  // a set: the key of its items and their class
  std::string items, itemClass;
  std::string text;
  std::vector<Member> members;
};

struct Global {
  std::string name, cls;
};

struct Model {
  std::vector<Class> classes;
  std::vector<Global> globals;

  const Class *Find(const std::string &name) const;
  // also in the classes it comes from
  const Member *FindMember(const Class &cls, const std::string &name) const;
  // the base members first, a member of the class replaces one of its base
  std::vector<const Member *> Members(const Class &cls) const;
  bool Is(const Class &cls, const std::string &base) const;
};

// false with the line and the reason in error
bool Parse(const char *spec, Model &model, std::string &error);

} // namespace Api
