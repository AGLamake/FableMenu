#include "menu/MenuCommon.h"

std::map<std::string, Translation> object_dir;
std::map<std::string, Translation> crt_dir;
std::map<std::string, Translation> attack_dir;
std::map<std::string, Translation> brain_dir;
std::map<std::string, Translation> expressions_dir;
std::map<std::string, Translation> creature_animations_dir;
std::map<std::string, Translation> factions_dir;
std::map<std::string, Translation> building_dir;
std::map<std::string, Translation> holysites_dir;
std::map<std::string, Translation> quests_dir;
std::map<std::string, Translation> weapons_dir;

std::map<std::string, Translation> creature_modes_dir;
std::map<std::string, Translation> player_modes_dir;

std::map<std::string, std::string> object_original_to_id;
std::map<std::string, std::string> crt_original_to_id;
int dictionaryGeneration = 0;

std::pair<std::string, Translation>
getById(const std::map<std::string, Translation> &map, int id) {
  std::string key = std::to_string(id);
  auto it = map.find(key);
  if (it != map.end()) {
    return *it;
  }
  return std::pair<std::string, Translation>();
}

static void RegisterReverseLookup(const std::string &id, const Translation &trans,
                                  const std::string &filename) {
  if (filename == "obj.csv") {
    object_original_to_id[trans.original] = id;
  } else if (filename == "crt.csv") {
    crt_original_to_id[trans.original] = id;
  }
}

// internal name -> (translation, note) from FableMenu\lang\<code>\<list>.csv
static std::map<std::string, std::pair<std::string, std::string>>
LoadNames(const std::string &filename) {
  std::map<std::string, std::pair<std::string, std::string>> names;
  if (GetLang().Code() == "en")
    return names;

  // a language may leave lists out, those keep the internal names
  CCsvReader reader(
      (GetModDir() + "lang\\" + GetLang().Code() + "\\" + filename).c_str(),
      true);
  if (!reader.OpenCsv()) {
    LogDebug("No %s for %s, internal names are shown", filename.c_str(),
             GetLang().Code().c_str());
    return names;
  }

  std::vector<std::string> columns;
  while (!(columns = reader.ReadLine()).empty()) {
    if (columns.size() >= 2 && !columns[1].empty())
      names.emplace(
          columns[0],
          std::make_pair(columns[1], columns.size() > 2 ? columns[2] : ""));
  }
  return names;
}

static bool LoadDictionary(DictionaryInfo &dictInfo) {
  CCsvReader reader((GetModDir() + "data\\" + dictInfo.filename).c_str(), true);
  if (!reader.OpenCsv()) {
    LogError("Failed to open %sdata\\%s", GetModDir().c_str(),
             dictInfo.filename.c_str());
    Notifications->SetNotificationTime(5000);
    Notifications->PushNotification(
        GetLang()
            .ReadString("Lists", "list_open_failed", "Failed to open %s")
            .c_str(),
        dictInfo.filename.c_str());
    return false;
  }

  auto names = LoadNames(dictInfo.filename);
  int translated = 0;
  std::vector<std::string> columns;
  while (!(columns = reader.ReadLine()).empty()) {
    if (columns.size() < 2)
      continue;
    int id = 0;
    if (!EntryId(columns[0], id)) {
      LogWarning("%s: the id of %s is not a number, skipped", dictInfo.filename.c_str(),
                 columns[1].c_str());
      continue;
    }

    // id, internal name, then optional crash and limited flags
    Translation trans;
    trans.original = columns[1];
    trans.translate = columns[1];
    auto name = names.find(columns[1]);
    if (name != names.end()) {
      trans.translate = name->second.first;
      trans.note = name->second.second;
      translated++;
    }
    trans.crash = columns.size() > 2 ? columns[2] : "";
    trans.limited = columns.size() > 3 ? columns[3] : "0";

    dictInfo.dictionary[columns[0]] = trans;
    RegisterReverseLookup(columns[0], trans, dictInfo.filename);
  }

  LogDebug("%s: %d entries, %d translated", dictInfo.filename.c_str(),
           (int)dictInfo.dictionary.size(), translated);
  return true;
}

void LoadAllDictionaries() {
  std::vector<DictionaryInfo> dictionaries = {
      {"creature_animations.csv", creature_animations_dir},
      {"factions.csv", factions_dir},
      {"expressions.csv", expressions_dir},
      {"player_modes.csv", player_modes_dir},
      {"creature_modes.csv", creature_modes_dir},
      {"brain.csv", brain_dir},
      {"attack.csv", attack_dir},
      {"building.csv", building_dir},
      {"holysites.csv", holysites_dir},
      {"obj.csv", object_dir},
      {"crt.csv", crt_dir},
      {"quests.csv", quests_dir},
      {"weapons.csv", weapons_dir}};

  object_original_to_id.clear();
  crt_original_to_id.clear();
  for (auto &dict : dictionaries) {
    dict.dictionary.clear();
    LoadDictionary(dict);
  }
  ++dictionaryGeneration;

  // The weapon picker shows names by row id, so the table must follow the list
  for (int i = 0; i < NUM_CREATURE_WEAPONS; ++i) {
    const auto entry = getById(weapons_dir, i);
    if (!isPairEmpty(entry) && entry.second.original != szCreatureWeapons[i]) {
      LogWarning("weapons.csv row %d is %s, expected %s", i, entry.second.original.c_str(),
                 szCreatureWeapons[i]);
      break;
    }
  }
}
