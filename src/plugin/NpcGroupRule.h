#pragma once
#include "NpcNameRule.h"
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

// Groups of creatures made by the player, with settings for all of their members.
// A creature is known by its uid and its definition, another savegame may give the
// uid to another kind. A creature is in one group at most.
namespace NpcGroupRule {

constexpr int maxXp = 1000000;
constexpr size_t maxGroups = 50;
constexpr size_t maxMembers = 2000;

struct Group {
  int id = 0;
  std::string name;
  // experience for the kill, -1 when the group leaves it to the kind
  int xp = -1;
  bool hideName = false;
  // the name over the members, empty for the game's one
  std::string ownName;
};

struct Member {
  uint64_t uid = 0;
  int def = 0;
  int group = 0;
  // whether the creature left orbs before it joined, for when the group lets it go
  bool wasOrbs = false;
};

struct Table {
  std::vector<Group> groups;
  std::vector<Member> members;
};

inline Group *FindGroup(Table &table, int id) {
  for (Group &group : table.groups)
    if (group.id == id)
      return &group;
  return nullptr;
}

inline const Group *FindGroup(const Table &table, int id) {
  return FindGroup(const_cast<Table &>(table), id);
}

inline Member *FindMember(Table &table, uint64_t uid, int def) {
  for (Member &member : table.members)
    if (member.uid == uid && member.def == def)
      return &member;
  return nullptr;
}

inline const Member *FindMember(const Table &table, uint64_t uid, int def) {
  return FindMember(const_cast<Table &>(table), uid, def);
}

inline int ClampXp(int xp) { return xp < 0 ? 0 : (xp > maxXp ? maxXp : xp); }

inline bool NameTaken(const Table &table, const std::string &name, int except) {
  for (const Group &group : table.groups)
    if (group.id != except && group.name == name)
      return true;
  return false;
}

// 0 when the name is empty or taken, or there are too many groups
inline int Create(Table &table, const std::string &name) {
  const std::string clean = NpcNameRule::Clean(name);
  if (clean.empty() || NameTaken(table, clean, 0) || table.groups.size() >= maxGroups)
    return 0;
  int id = 1;
  for (const Group &group : table.groups)
    if (group.id >= id)
      id = group.id + 1;
  Group group;
  group.id = id;
  group.name = clean;
  table.groups.push_back(group);
  return id;
}

inline bool Rename(Table &table, int id, const std::string &name) {
  Group *group = FindGroup(table, id);
  const std::string clean = NpcNameRule::Clean(name);
  if (!group || clean.empty() || NameTaken(table, clean, id))
    return false;
  group->name = clean;
  return true;
}

// the members go with it, they are returned
inline std::vector<Member> Delete(Table &table, int id) {
  std::vector<Member> released;
  for (size_t i = 0; i < table.groups.size(); ++i)
    if (table.groups[i].id == id) {
      table.groups.erase(table.groups.begin() + i);
      break;
    }
  for (size_t i = 0; i < table.members.size();) {
    if (table.members[i].group == id) {
      released.push_back(table.members[i]);
      table.members.erase(table.members.begin() + i);
    } else {
      ++i;
    }
  }
  return released;
}

// the group of the creature, 0 to take it out; the one it was taken out of is returned
inline bool Assign(Table &table, uint64_t uid, int def, int id, bool wasOrbs, Member *left) {
  if (id && !FindGroup(table, id))
    return false;
  Member *member = FindMember(table, uid, def);
  if (member) {
    if (left)
      *left = *member;
    if (!id) {
      table.members.erase(table.members.begin() + (member - table.members.data()));
      return true;
    }
    member->group = id;
    return true;
  }
  if (!id)
    return true;
  if (table.members.size() >= maxMembers)
    return false;
  table.members.push_back({uid, def, id, wasOrbs});
  return true;
}

inline int GroupOf(const Table &table, uint64_t uid, int def) {
  const Member *member = FindMember(table, uid, def);
  return member ? member->group : 0;
}

inline void SetXp(Table &table, int id, int xp) {
  if (Group *group = FindGroup(table, id))
    group->xp = xp < 0 ? -1 : ClampXp(xp);
}

// what the group gives to a member: -1 when it gives nothing
inline int XpOf(const Table &table, uint64_t uid, int def) {
  const Member *member = FindMember(table, uid, def);
  const Group *group = member ? FindGroup(table, member->group) : nullptr;
  return group ? group->xp : -1;
}

// what the group does with the name of a member
inline NpcNameRule::Show NameOf(const Table &table, uint64_t uid, int def, std::string &name) {
  const Member *member = FindMember(table, uid, def);
  const Group *group = member ? FindGroup(table, member->group) : nullptr;
  if (!group)
    return NpcNameRule::Show::Game;
  if (group->hideName)
    return NpcNameRule::Show::Hidden;
  if (group->ownName.empty())
    return NpcNameRule::Show::Game;
  name = group->ownName;
  return NpcNameRule::Show::Own;
}

// G: id, name, xp, hide, own name; M: uid, def, group, was orbs
inline std::string Serialize(const Table &table) {
  std::string text;
  for (const Group &group : table.groups)
    text += "G\t" + std::to_string(group.id) + "\t" + group.name + "\t" + std::to_string(group.xp) + "\t" +
            (group.hideName ? "1" : "0") + "\t" + group.ownName + "\n";
  for (const Member &member : table.members)
    text += "M\t" + std::to_string(member.uid) + "\t" + std::to_string(member.def) + "\t" +
            std::to_string(member.group) + "\t" + (member.wasOrbs ? "1" : "0") + "\n";
  return text;
}

inline std::vector<std::string> Split(const std::string &line, size_t parts) {
  std::vector<std::string> result;
  size_t from = 0;
  while (result.size() + 1 < parts) {
    const size_t tab = line.find('\t', from);
    if (tab == std::string::npos)
      break;
    result.push_back(line.substr(from, tab - from));
    from = tab + 1;
  }
  result.push_back(line.substr(from));
  return result;
}

inline bool ReadInt(const std::string &text, long &value) {
  char *stop = nullptr;
  value = strtol(text.c_str(), &stop, 10);
  return !text.empty() && !*stop;
}

// what cannot be read is left out; the groups come before their members
inline Table Parse(const std::string &text) {
  Table table;
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos)
      end = text.size();
    std::string line = text.substr(start, end - start);
    start = end + 1;
    if (!line.empty() && line.back() == '\r')
      line.pop_back();

    if (line.rfind("G\t", 0) == 0) {
      const std::vector<std::string> parts = Split(line, 6);
      long id, xp;
      if (parts.size() != 6 || !ReadInt(parts[1], id) || id <= 0 || !ReadInt(parts[3], xp) ||
          (parts[4] != "0" && parts[4] != "1") || table.groups.size() >= maxGroups)
        continue;
      Group group;
      group.id = static_cast<int>(id);
      group.name = NpcNameRule::Clean(parts[2]);
      if (group.name.empty() || FindGroup(table, group.id) || NameTaken(table, group.name, 0))
        continue;
      group.xp = xp < 0 || xp > maxXp ? -1 : static_cast<int>(xp);
      group.hideName = parts[4] == "1";
      group.ownName = NpcNameRule::Clean(parts[5]);
      table.groups.push_back(group);
    } else if (line.rfind("M\t", 0) == 0) {
      const std::vector<std::string> parts = Split(line, 5);
      long def, id;
      if (parts.size() != 5 || !ReadInt(parts[2], def) || !ReadInt(parts[3], id) ||
          (parts[4] != "0" && parts[4] != "1") || table.members.size() >= maxMembers)
        continue;
      char *stop = nullptr;
      const uint64_t uid = _strtoui64(parts[1].c_str(), &stop, 10);
      if (parts[1].empty() || *stop || !FindGroup(table, static_cast<int>(id)) ||
          FindMember(table, uid, static_cast<int>(def)))
        continue;
      table.members.push_back({uid, static_cast<int>(def), static_cast<int>(id), parts[4] == "1"});
    }
  }
  return table;
}

} // namespace NpcGroupRule
