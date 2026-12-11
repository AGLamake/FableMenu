#include "Placement.h"
#include "../fable/GameAccess.h"
#include <algorithm>
#include <unordered_map>
#include "BuildGhost.h"
#include "HeroPreview.h"
#include "PlacementList.h"
#include "ReadableText.h"
#include "ThingTransform.h"
#include "menu/MenuCommon.h"
#include "../fable/WorldMap.h"

namespace Placement {
namespace {

using namespace PlacementList;

// world updates to wait after a loading screen, and between passes
constexpr int settle = 30;
constexpr int interval = 15;

std::vector<Record> records;
// per record: done for as long as its place stays loaded
std::vector<char> applied;
bool unsaved = false;
bool read = false;
bool applyOnce = false;
int wait = settle;

std::wstring Path(const std::string &name) {
  const std::string path = GetModDir() + "maps\\";
  wchar_t folder[MAX_PATH] = {}, file[MAX_PATH] = {};
  MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, folder, MAX_PATH);
  MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, file, MAX_PATH);
  return std::wstring(folder) + file + L".ini";
}

uint64_t Uid(CThing *thing) { return *reinterpret_cast<const uint64_t *>(reinterpret_cast<const char *>(thing) + 0x18); }

std::string DefName(CThing *thing) {
  const CDefString def = thing->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, def.tablePos);
  const char *name = buffer.GetStringData();
  return name ? name : "";
}

bool IsHero(CThing *thing) {
  CPlayer *player = Game::MainPlayer();
  return player && player->GetCharacterThing() == thing;
}

bool ReadPose(CThing *thing, Pose &pose) {
  ThingTransform::State state;
  if (!ThingTransform::Read(thing, state))
    return false;
  pose = {{state.position.X, state.position.Y, state.position.Z},
          {state.orientation.Forward.X, state.orientation.Forward.Y, state.orientation.Forward.Z},
          {state.orientation.Up.X, state.orientation.Up.Y, state.orientation.Up.Z}};
  return true;
}

ThingTransform::State ToState(const Pose &pose) {
  ThingTransform::State state;
  state.position = CVector(pose.position[0], pose.position[1], pose.position[2]);
  state.orientation.Forward = CVector(pose.forward[0], pose.forward[1], pose.forward[2]);
  state.orientation.Up = CVector(pose.up[0], pose.up[1], pose.up[2]);
  return state;
}

void ApplyText(CThing *thing, const Record &record) {
  if (!record.text.empty() && !ReadableText::Write(thing, record.text))
    LogWarning("Layout: %s cannot be read, its text is skipped", record.def.c_str());
}

void Forget() {
  applied.assign(records.size(), 0);
  wait = settle;
}

void Changed(bool changed) {
  if (!changed)
    return;
  unsaved = true;
  // what the editor just did is in the world already
  applied.resize(records.size(), 1);
}

// Only what the lists know is created
bool Spawnable(const Record &record) {
  if (!dictionaryGeneration)
    LoadAllDictionaries();
  auto entry = findValue(record.creature ? crt_dir : object_dir, record.def);
  if (!record.creature && isPairEmpty(entry))
    entry = findValue(building_dir, record.def);
  if (isPairEmpty(entry) || entry.second.original != record.def)
    return false;
  if (entry.second.crash == "1")
    LogWarning("Layout: %s is marked as crashing the game", record.def.c_str());
  return true;
}

bool Loaded(CWorldMap *map, const Pose &pose) {
  if (!map)
    return false;
  return ThingTransform::MapLoadedAt(CVector(pose.position[0], pose.position[1], pose.position[2]));
}

void Apply() {
  std::unordered_map<uint64_t, CThing *> things;
  CThing *ghost = BuildGhost::Thing();
  CThing *preview = HeroPreview::Thing();
  for (int type : {1, 3, 5})
    for (CThing *thing : GetRegionThings(type))
      if (thing != ghost && thing != preview && !IsDeadOrBody(thing))
        things[Uid(thing)] = thing;

  // made things already standing for a record
  std::vector<uint64_t> taken;
  for (const Record &record : records) {
    if (record.action != Action::Create)
      continue;
    const auto found = things.find(record.uid);
    if (record.uid && found != things.end() && DefName(found->second) == record.def)
      taken.push_back(record.uid);
  }

  CWorldMap *map = CThing::GetWorldMap();
  for (size_t i = 0; i < records.size(); ++i) {
    Record &record = records[i];
    if (record.action != Action::Create) {
      const auto found = things.find(record.uid);
      if (found == things.end() || DefName(found->second) != record.def) {
        applied[i] = 0;
        continue;
      }
      if (applied[i] || IsHero(found->second))
        continue;
      applied[i] = 1;
      if (record.action == Action::Move)
        ThingTransform::Write(found->second, ToState(record.pose));
      else if (record.action == Action::Delete && CanDelete(found->second))
        found->second->Kill(false);
      ApplyText(found->second, record);
      continue;
    }

    if (!Loaded(map, record.pose)) {
      applied[i] = 0;
      continue;
    }
    if (applied[i])
      continue;
    applied[i] = 1;
    if (std::find(taken.begin(), taken.end(), record.uid) != taken.end()) {
      ApplyText(things[record.uid], record);
      continue;
    }

    std::vector<Standing> standing;
    std::vector<uint64_t> uids;
    for (const auto &entry : things) {
      if (IsMapThing(entry.first) || DefName(entry.second) != record.def)
        continue;
      const CVector *position = entry.second->GetPosition();
      const bool used = std::find(taken.begin(), taken.end(), entry.first) != taken.end();
      standing.push_back({{position->X, position->Y, position->Z}, used});
      uids.push_back(entry.first);
    }
    const int index = Find(standing, record.pose);
    if (index >= 0) {
      record.uid = uids[index];
      ApplyText(things[record.uid], record);
    } else if (!Spawnable(record)) {
      LogWarning("Layout: %s is unknown, skipped", record.def.c_str());
      continue;
    } else if (CThing *thing = BuildGhost::Spawn(record.def, record.creature, ToState(record.pose))) {
      record.uid = Uid(thing);
      ApplyText(thing, record);
    } else {
      LogWarning("Layout: the game did not create %s", record.def.c_str());
      continue;
    }
    taken.push_back(record.uid);
  }
}

bool ReadFile(const std::string &name) {
  if (!ValidName(name))
    return false;
  FILE *file = nullptr;
  if (_wfopen_s(&file, Path(name).c_str(), L"rb") || !file) {
    LogWarning("Layout %s cannot be opened", name.c_str());
    return false;
  }
  std::string text;
  char buffer[4096];
  for (size_t size; (size = fread(buffer, 1, sizeof(buffer), file)) > 0 && text.size() < 4 * 1024 * 1024;)
    text.append(buffer, size);
  fclose(file);
  int skipped = 0;
  records = Parse(text, skipped);
  Forget();
  unsaved = false;
  LogInfo("Layout %s: %d entries, %d skipped", name.c_str(), (int)records.size(), skipped);
  return true;
}

void Remember(const std::string &name) {
  SettingsMgr->layoutName = name;
  SettingsMgr->SaveLayout();
}

} // namespace

void Placed(CThing *thing, int type) {
  Pose pose;
  if (thing && ReadPose(thing, pose))
    Changed(PlacementList::Placed(records, DefName(thing), type == 1, Uid(thing), pose));
}

void Moved(CThing *thing, int type) {
  Pose pose;
  if (thing && !IsHero(thing) && ReadPose(thing, pose))
    Changed(PlacementList::Moved(records, DefName(thing), type == 1, Uid(thing), pose));
}

void Deleted(CThing *thing) {
  if (!thing || IsHero(thing))
    return;
  const std::string def = DefName(thing);
  const uint64_t uid = Uid(thing);
  const int index = IndexOf(records, def, uid);
  if (index >= 0 && records[index].action == Action::Create)
    applied.erase(applied.begin() + index);
  Changed(PlacementList::Deleted(records, def, uid));
}

void TextSet(CThing *thing, const std::string &text, const std::string &original) {
  // the file is read in developer mode only: a record made before that would replace it
  if (thing && DeveloperMode())
    Changed(PlacementList::TextSet(records, DefName(thing), Uid(thing), text, original));
}

void TextReset(CThing *thing) {
  if (!thing)
    return;
  const std::string def = DefName(thing);
  const uint64_t uid = Uid(thing);
  const int index = IndexOf(records, def, uid);
  const bool only = index >= 0 && records[index].action == Action::Text;
  if (!PlacementList::TextReset(records, def, uid))
    return;
  if (only && index < (int)applied.size())
    applied.erase(applied.begin() + index);
  Changed(true);
}

bool OriginalText(CThing *thing, std::string &original) {
  const int index = thing && !records.empty() ? IndexOf(records, DefName(thing), Uid(thing)) : -1;
  if (index < 0 || records[index].text.empty())
    return false;
  original = records[index].original;
  return true;
}

void Update(CWorld *world) {
  if (!world || world->isLoadSave()) {
    // another savegame: nothing made before is there
    for (Record &record : records)
      if (record.action == Action::Create)
        record.uid = 0;
    Forget();
    return;
  }
  if (world->isLoadRegion()) {
    Forget();
    return;
  }
  if (!DeveloperMode())
    return;
  if (!read) {
    // read even with applying off, so that saving keeps what is in the file
    read = true;
    if (!SettingsMgr->layoutName.empty() && records.empty())
      ReadFile(SettingsMgr->layoutName);
  }
  if (wait > 0) {
    --wait;
    return;
  }
  if (records.empty() || (!SettingsMgr->bApplyLayout && !applyOnce))
    return;
  wait = interval;
  applyOnce = false;
  Apply();
}

bool Save(const std::string &name) {
  if (!ValidName(name))
    return false;
  CreateDirectoryA((GetModDir() + "maps").c_str(), NULL);
  const std::wstring path = Path(name), temp = path + L".tmp";
  FILE *file = nullptr;
  if (_wfopen_s(&file, temp.c_str(), L"wb") || !file) {
    LogWarning("Layout %s cannot be written", name.c_str());
    return false;
  }
  const std::string text = Write(records);
  const bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
  const bool closed = fclose(file) == 0;
  // the previous file stays as .bak
  CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
  if (!written || !closed || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
    LogWarning("Layout %s cannot be written", name.c_str());
    return false;
  }
  unsaved = false;
  Remember(name);
  LogInfo("Layout %s saved, %d entries", name.c_str(), (int)records.size());
  return true;
}

bool Load(const std::string &name) {
  if (!ReadFile(name))
    return false;
  read = true;
  applyOnce = true;
  wait = 0;
  Remember(name);
  return true;
}

bool Exists(const std::string &name) {
  return ValidName(name) && GetFileAttributesW(Path(name).c_str()) != INVALID_FILE_ATTRIBUTES;
}

const std::string &Name() { return SettingsMgr->layoutName; }
int Count() { return (int)records.size(); }
bool Unsaved() { return unsaved; }

} // namespace Placement
