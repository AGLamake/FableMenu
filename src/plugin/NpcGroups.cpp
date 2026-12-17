#include "NpcGroups.h"
#include "NpcNames.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/ModPaths.h"
#include <cstring>
#include <fstream>
#include <mutex>
#include <sstream>

namespace NpcGroups {
namespace {

std::mutex mutex;
NpcGroupRule::Table table;
bool loaded = false;
std::vector<NpcGroupRule::Member> released;

std::string FilePath() { return GetModDir() + "npc_groups.txt"; }

// call with the mutex taken
void Load() {
  if (loaded)
    return;
  loaded = true;
  std::ifstream file(FilePath(), std::ios::binary);
  if (!file)
    return;
  std::stringstream text;
  text << file.rdbuf();
  table = NpcGroupRule::Parse(text.str());
}

void Save() {
  const std::string text = NpcGroupRule::Serialize(table);
  std::ofstream file(FilePath(), std::ios::binary | std::ios::trunc);
  if (!file || !file.write(text.data(), text.size()))
    LogWarning("Cannot save the groups of creatures");
}

uint64_t Uid(const CThing *thing) {
  uint64_t uid;
  memcpy(&uid, reinterpret_cast<const char *>(thing) + 0x18, sizeof(uid));
  return uid;
}

void Release(const NpcGroupRule::Member &member) { released.push_back(member); }

void ReleaseGroup(int id) {
  for (const NpcGroupRule::Member &member : table.members)
    if (member.group == id)
      Release(member);
}

} // namespace

std::vector<NpcGroupRule::Group> List() {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  return table.groups;
}

int Create(const std::string &name) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  const int id = NpcGroupRule::Create(table, name);
  if (id)
    Save();
  return id;
}

bool Rename(int id, const std::string &name) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  if (!NpcGroupRule::Rename(table, id, name))
    return false;
  Save();
  return true;
}

void Remove(int id) {
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    ReleaseGroup(id);
    NpcGroupRule::Delete(table, id);
    Save();
  }
  NpcNames::Refresh();
}

void Assign(CThing *creature, int id) {
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    NpcGroupRule::Member left;
    left.group = 0;
    if (!NpcGroupRule::Assign(table, Uid(creature), creature->GetDefIndex(), id, creature->LeavesExperienceOrbs(), &left))
      return;
    // the one it leaves had its experience, now it has the new group's or its kind's
    if (left.group && left.group != id)
      Release(left);
    Save();
  }
  NpcNames::Refresh();
}

int GroupOf(CThing *creature) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  return NpcGroupRule::GroupOf(table, Uid(creature), creature->GetDefIndex());
}

void SetXp(int id, int xp) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  const NpcGroupRule::Group *group = NpcGroupRule::FindGroup(table, id);
  if (!group)
    return;
  if (xp < 0 && group->xp >= 0)
    ReleaseGroup(id);
  NpcGroupRule::SetXp(table, id, xp);
  Save();
}

void SetHideName(int id, bool hide) {
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    NpcGroupRule::Group *group = NpcGroupRule::FindGroup(table, id);
    if (!group)
      return;
    group->hideName = hide;
    Save();
  }
  NpcNames::Refresh();
}

void SetOwnName(int id, const std::string &name) {
  {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    NpcGroupRule::Group *group = NpcGroupRule::FindGroup(table, id);
    if (!group)
      return;
    group->ownName = NpcNameRule::Clean(name);
    Save();
  }
  NpcNames::Refresh();
}

int Xp(unsigned long long uid, int def) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  return NpcGroupRule::XpOf(table, uid, def);
}

bool AnyXp() {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  for (const NpcGroupRule::Group &group : table.groups)
    if (group.xp >= 0)
      return true;
  return false;
}

NpcNameRule::Show Name(unsigned long long uid, int def, std::string &name) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  return NpcGroupRule::NameOf(table, uid, def, name);
}

std::vector<NpcGroupRule::Member> TakeReleased() {
  std::lock_guard<std::mutex> lock(mutex);
  std::vector<NpcGroupRule::Member> result;
  result.swap(released);
  return result;
}

} // namespace NpcGroups
