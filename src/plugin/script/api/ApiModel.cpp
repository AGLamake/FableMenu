#include "ApiModel.h"

#include <cstdlib>
#include <cstring>

namespace Api {

const Class *Model::Find(const std::string &name) const {
  for (const Class &cls : classes) {
    if (cls.name == name)
      return &cls;
  }
  return nullptr;
}

const Member *Model::FindMember(const Class &cls, const std::string &name) const {
  for (const Class *at = &cls; at; at = at->base.empty() ? nullptr : Find(at->base)) {
    for (const Member &member : at->members) {
      if (member.name == name)
        return &member;
    }
  }
  return nullptr;
}

std::vector<const Member *> Model::Members(const Class &cls) const {
  std::vector<const Member *> all;
  if (const Class *base = cls.base.empty() ? nullptr : Find(cls.base))
    all = Members(*base);
  for (const Member &member : cls.members) {
    bool replaced = false;
    for (const Member *&known : all) {
      if (known->name == member.name) {
        known = &member;
        replaced = true;
      }
    }
    if (!replaced)
      all.push_back(&member);
  }
  return all;
}

bool Model::Is(const Class &cls, const std::string &base) const {
  for (const Class *at = &cls; at; at = at->base.empty() ? nullptr : Find(at->base)) {
    if (at->name == base)
      return true;
  }
  return false;
}

namespace {

std::string Trim(const std::string &text) {
  const size_t first = text.find_first_not_of(" \t\r");
  if (first == std::string::npos)
    return "";
  return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

// the next word; brackets keep their spaces
std::string Word(const std::string &line, size_t &at) {
  while (at < line.size() && line[at] == ' ')
    at++;
  const size_t start = at;
  int depth = 0;
  for (; at < line.size() && (depth > 0 || line[at] != ' '); at++) {
    if (line[at] == '(')
      depth++;
    else if (line[at] == ')')
      depth--;
  }
  return line.substr(start, at - start);
}

std::vector<std::string> Split(const std::string &text) {
  std::vector<std::string> parts;
  for (size_t start = 0; start <= text.size();) {
    const size_t end = text.find(',', start);
    const std::string part = Trim(text.substr(start, end == std::string::npos ? end : end - start));
    if (!part.empty())
      parts.push_back(part);
    if (end == std::string::npos)
      break;
    start = end + 1;
  }
  return parts;
}

bool ReadType(const std::string &word, Member &member) {
  static const struct {
    const char *name;
    Type type;
  } types[] = {{"bool", Type::Bool},   {"num", Type::Number},    {"int", Type::Int}, {"text", Type::Text},
               {"color", Type::Color}, {"vector", Type::Vector}, {"any", Type::Any}};
  for (const auto &type : types) {
    if (word == type.name) {
      member.type = type.type;
      return true;
    }
  }
  if (word.compare(0, 7, "choice(") != 0 || word.back() != ')')
    return false;
  member.type = Type::Choice;
  const std::string inside = word.substr(7, word.size() - 8);
  if (!inside.empty() && inside[0] == '@')
    member.list = inside.substr(1);
  else
    member.options = Split(inside);
  return true;
}

bool ReadSource(const std::string &word, Member &member) {
  if (word.size() < 2 || (word[0] != '=' && word[0] != '@'))
    return false;
  member.native = word[0] == '@';
  member.source = word.substr(1);
  return true;
}

bool ReadFlag(const std::string &word, Member &member) {
  if (word == "ro")
    member.readOnly = true;
  else if (word == "inverted")
    member.inverted = true;
  else if (word == "wait")
    member.wait = true;
  else if (word == "danger")
    member.danger = true;
  else if (word == "saved")
    member.saved = true;
  else if (word.compare(0, 6, "scale:") == 0)
    member.scale = static_cast<float>(std::atof(word.c_str() + 6));
  else if (word.compare(0, 5, "unit:") == 0)
    member.unit = word.substr(5);
  else if (word.compare(0, 6, "reset:") == 0)
    member.reset = word.substr(6);
  else
    return false;
  return member.scale > 0;
}

bool ReadMember(std::string line, Member &member) {
  const size_t comment = line.find(" -- ");
  if (comment != std::string::npos) {
    member.text = Trim(line.substr(comment + 4));
    line = line.substr(0, comment);
  }
  size_t at = 0;
  const std::string name = Word(line, at);
  const size_t open = name.find('(');
  if (open != std::string::npos) {
    if (name.back() != ')')
      return false;
    member.kind = Kind::Method;
    member.name = name.substr(0, open);
    member.args = name.substr(open);
    if (!ReadSource(Word(line, at), member))
      return false;
  } else {
    member.name = name;
    const std::string second = Word(line, at);
    if (second.empty())
      return false;
    if (!ReadType(second, member)) {
      member.kind = Kind::Child;
      member.childClass = second;
    } else if (!ReadSource(Word(line, at), member)) {
      return false;
    }
  }
  for (std::string word = Word(line, at); !word.empty(); word = Word(line, at)) {
    if (member.kind == Kind::Child && ReadSource(word, member))
      continue;
    if (!ReadFlag(word, member))
      return false;
  }
  return !member.name.empty();
}

} // namespace

bool Parse(const char *spec, Model &model, std::string &error) {
  model = Model();
  int number = 0;
  Class *current = nullptr;
  const auto fail = [&](const std::string &reason) {
    error = "line " + std::to_string(number) + ": " + reason;
    return false;
  };
  for (const char *start = spec; start && *start;) {
    const char *end = strchr(start, '\n');
    const std::string raw(start, end ? end - start : strlen(start));
    start = end ? end + 1 : nullptr;
    number++;
    std::string line = Trim(raw);
    if (line.empty() || line[0] == '#')
      continue;
    if (raw[0] == ' ') {
      Member member;
      if (!current || !ReadMember(line, member))
        return fail("bad member: " + line);
      for (const Member &known : current->members) {
        if (known.name == member.name)
          return fail("twice: " + member.name);
      }
      current->members.push_back(member);
      continue;
    }
    std::string text;
    const size_t comment = line.find(" -- ");
    if (comment != std::string::npos) {
      text = Trim(line.substr(comment + 4));
      line = line.substr(0, comment);
    }
    size_t at = 0;
    const std::string head = Word(line, at), name = Word(line, at), next = Word(line, at);
    if (head == "global") {
      model.globals.push_back({name, next});
      continue;
    }
    if ((head != "class" && head != "set") || name.empty())
      return fail("unknown: " + line);
    if (model.Find(name))
      return fail("twice: " + name);
    Class cls;
    cls.name = name;
    cls.text = text;
    if (head == "class") {
      if (next == ":")
        cls.base = Word(line, at);
    } else {
      // set Name of ItemClass = key [: Base]
      cls.itemClass = Word(line, at);
      const std::string equals = Word(line, at);
      cls.items = Word(line, at);
      if (next != "of" || equals != "=" || cls.items.empty())
        return fail("bad set: " + line);
    }
    model.classes.push_back(cls);
    current = &model.classes.back();
  }

  number = 0;
  for (const Class &cls : model.classes) {
    if (!cls.base.empty() && !model.Find(cls.base))
      return fail("no class " + cls.base);
    if (!cls.itemClass.empty() && !model.Find(cls.itemClass))
      return fail("no class " + cls.itemClass);
    for (const Member &member : cls.members) {
      if (member.kind == Kind::Child && !model.Find(member.childClass))
        return fail("no class " + member.childClass);
    }
  }
  for (const Global &global : model.globals) {
    if (!model.Find(global.cls))
      return fail("no class " + global.cls);
  }
  return true;
}

} // namespace Api
