#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

// What the editor changed and how it is written to a layout file
namespace PlacementList {

enum class Action { Create, Move, Delete, Text };

struct Pose {
  float position[3];
  float forward[3];
  float up[3];
};

struct Record {
  Action action = Action::Create;
  std::string def;
  bool creature = false;
  // Move and Delete: the thing of the map. Create: the thing made in this
  // run, not written to the file
  uint64_t uid = 0;
  Pose pose = {};
  // what a sign says instead of its own text, UTF-8; empty if not changed
  std::string text;
  std::string original;
};

// Things of the level files keep their uid between runs, things made by the
// game start with 0xFFFF
inline bool IsMapThing(uint64_t uid) { return uid != 0 && (uid >> 48) != 0xFFFF; }

// The record of the thing: by uid, the def has to agree
inline int IndexOf(const std::vector<Record> &list, const std::string &def, uint64_t uid) {
  for (size_t i = 0; i < list.size(); ++i)
    if (uid && list[i].uid == uid && list[i].def == def)
      return (int)i;
  return -1;
}

inline bool Placed(std::vector<Record> &list, const std::string &def, bool creature, uint64_t uid, const Pose &pose) {
  list.push_back({Action::Create, def, creature, uid, pose});
  return true;
}

// False if the thing is not one to keep
inline bool Moved(std::vector<Record> &list, const std::string &def, bool creature, uint64_t uid, const Pose &pose) {
  const int index = IndexOf(list, def, uid);
  if (index >= 0) {
    if (list[index].action == Action::Text)
      list[index].action = Action::Move;
    list[index].pose = pose;
    return true;
  }
  if (!IsMapThing(uid))
    return false;
  list.push_back({Action::Move, def, creature, uid, pose});
  return true;
}

inline bool Deleted(std::vector<Record> &list, const std::string &def, uint64_t uid) {
  const int index = IndexOf(list, def, uid);
  if (index >= 0 && list[index].action == Action::Create) {
    list.erase(list.begin() + index);
    return true;
  }
  if (!IsMapThing(uid))
    return false;
  if (index >= 0) {
    list[index].action = Action::Delete;
    list[index].text.clear();
    list[index].original.clear();
  } else {
    list.push_back({Action::Delete, def, false, uid, {}});
  }
  return true;
}

// original is taken with the first text only
inline bool TextSet(std::vector<Record> &list, const std::string &def, uint64_t uid, const std::string &text,
                    const std::string &original) {
  int index = IndexOf(list, def, uid);
  if (index >= 0 && list[index].action == Action::Delete)
    return false;
  if (index < 0) {
    if (!IsMapThing(uid))
      return false;
    list.push_back({Action::Text, def, false, uid, {}});
    index = (int)list.size() - 1;
  }
  if (list[index].text.empty())
    list[index].original = original;
  list[index].text = text;
  return true;
}

inline bool TextReset(std::vector<Record> &list, const std::string &def, uint64_t uid) {
  const int index = IndexOf(list, def, uid);
  if (index < 0 || list[index].text.empty())
    return false;
  if (list[index].action == Action::Text) {
    list.erase(list.begin() + index);
  } else {
    list[index].text.clear();
    list[index].original.clear();
  }
  return true;
}

// The file keeps a text in one line
inline std::string OneLine(std::string text) {
  for (char &c : text)
    if ((unsigned char)c < 32)
      c = ' ';
  return text.find_first_not_of(' ') == std::string::npos ? "" : text;
}

// A made thing that may stand for a Create record
struct Standing {
  float position[3];
  bool taken;
};

// The nearest free one at the record's place, or -1. Height is not compared:
// items settle on the ground
inline int Find(const std::vector<Standing> &things, const Pose &pose) {
  int found = -1;
  float best = 0.7f * 0.7f;
  for (size_t i = 0; i < things.size(); ++i) {
    const float dx = things[i].position[0] - pose.position[0];
    const float dy = things[i].position[1] - pose.position[1];
    if (!things[i].taken && dx * dx + dy * dy <= best) {
      best = dx * dx + dy * dy;
      found = (int)i;
    }
  }
  return found;
}

inline std::string Write(const std::vector<Record> &list) {
  static const char *actions[] = {"create", "move", "delete", "text"};
  std::string text = "; FableMenu layout\r\n";
  char line[256];
  auto vector = [&](const char *key, const float v[3]) {
    snprintf(line, sizeof(line), "%s=%.9g,%.9g,%.9g\r\n", key, v[0], v[1], v[2]);
    text += line;
  };
  for (size_t i = 0; i < list.size(); ++i) {
    const Record &record = list[i];
    snprintf(line, sizeof(line), "\r\n[%u]\r\naction=%s\r\n", (unsigned)(i + 1), actions[(int)record.action]);
    text += line;
    text += "def=" + record.def + "\r\n";
    if (record.creature)
      text += "creature=1\r\n";
    if (record.action != Action::Create) {
      snprintf(line, sizeof(line), "uid=%llx\r\n", (unsigned long long)record.uid);
      text += line;
    }
    if (!record.text.empty()) {
      text += "text=" + OneLine(record.text) + "\r\n";
      text += "original=" + OneLine(record.original) + "\r\n";
    }
    if (record.action == Action::Create || record.action == Action::Move) {
      vector("pos", record.pose.position);
      vector("forward", record.pose.forward);
      vector("up", record.pose.up);
    }
  }
  return text;
}

inline bool ReadVector(const std::string &value, float out[3]) {
  const char *at = value.c_str();
  for (int i = 0; i < 3; ++i) {
    char *end;
    out[i] = std::strtof(at, &end);
    if (end == at || !std::isfinite(out[i]) || std::fabs(out[i]) > 1e6f || *end != (i < 2 ? ',' : '\0'))
      return false;
    at = end + 1;
  }
  return true;
}

// Entries that make no sense are counted in skipped and left out
inline std::vector<Record> Parse(const std::string &text, int &skipped) {
  struct Entry {
    std::string action, def, creature, uid, pos, forward, up, text, original;
  };
  std::vector<Entry> entries;
  std::istringstream stream(text);
  std::string line;
  while (std::getline(stream, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (line.empty() || line[0] == ';')
      continue;
    if (line[0] == '[') {
      entries.push_back({});
      continue;
    }
    const size_t equals = line.find('=');
    if (entries.empty() || equals == std::string::npos)
      continue;
    const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
    Entry &entry = entries.back();
    std::string *field = key == "action" ? &entry.action : key == "def" ? &entry.def
        : key == "creature" ? &entry.creature : key == "uid" ? &entry.uid : key == "pos" ? &entry.pos
        : key == "forward" ? &entry.forward : key == "up" ? &entry.up : key == "text" ? &entry.text
        : key == "original" ? &entry.original : nullptr;
    if (field)
      *field = value;
  }

  std::vector<Record> list;
  skipped = 0;
  for (const Entry &entry : entries) {
    Record record;
    record.def = entry.def;
    record.creature = entry.creature == "1";
    record.text = OneLine(entry.text);
    record.original = entry.original;
    bool ok = !entry.def.empty() && (entry.action == "create" || entry.action == "move" || entry.action == "delete" ||
                                     (entry.action == "text" && !record.text.empty()));
    if (ok && entry.action != "create") {
      record.action = entry.action == "move" ? Action::Move : entry.action == "text" ? Action::Text : Action::Delete;
      record.uid = std::strtoull(entry.uid.c_str(), nullptr, 16);
      ok = IsMapThing(record.uid);
    }
    if (ok && (record.action == Action::Create || record.action == Action::Move))
      ok = ReadVector(entry.pos, record.pose.position) && ReadVector(entry.forward, record.pose.forward) &&
           ReadVector(entry.up, record.pose.up);
    if (ok)
      list.push_back(record);
    else
      ++skipped;
  }
  return list;
}

// A layout name that is a plain file name
inline bool ValidName(const std::string &name) {
  if (name.find_first_not_of(' ') == std::string::npos || name.back() == '.' || name.back() == ' ')
    return false;
  for (char c : name)
    if ((unsigned char)c < 32 || std::string("\\/:*?\"<>|").find(c) != std::string::npos)
      return false;
  std::string upper = name.substr(0, name.find('.'));
  for (char &c : upper)
    if (c >= 'a' && c <= 'z')
      c -= 'a' - 'A';
  if (upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL")
    return false;
  return !(upper.size() == 4 && (upper.compare(0, 3, "COM") == 0 || upper.compare(0, 3, "LPT") == 0) &&
           upper[3] >= '0' && upper[3] <= '9');
}

} // namespace PlacementList
