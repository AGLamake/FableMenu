#include "Favorites.h"
#include "FavoriteList.h"
#include "../utils/IniReader.h"
#include "../utils/ModPaths.h"
#include <map>

namespace Favorites {

namespace {

// what a new profile has marked
const char *Default(const std::string &group) {
  if (group == "items")
    return "OBJECT_HEALTH_POTION,OBJECT_WILL_POTION,OBJECT_RESURRECTION_PHIAL";
  if (group == "creatures")
    return "CREATURE_BANDIT_GRUNT,CREATURE_HOBBE_GRUNT,CREATURE_BALVERINE_01";
  if (group == "objects")
    return "OBJECT_CHEST_OPENABLE,OBJECT_BARREL_BREAKABLE";
  if (group == "places")
    return "GuildHSP,OakvaleHSP,BowerstoneSlumsHSP,KnotholeGladeHSP";
  return "";
}

std::vector<std::string> &Group(const char *group) {
  static std::map<std::string, std::vector<std::string>> groups;
  auto found = groups.find(group);
  if (found == groups.end()) {
    CIniReader user((char *)MOD_USER_INI);
    found = groups.emplace(group, FavoriteList::Parse(user.ReadString("Favorites", group, Default(group)))).first;
  }
  return found->second;
}

} // namespace

bool Has(const char *group, const std::string &name) { return FavoriteList::Has(Group(group), name); }

void Toggle(const char *group, const std::string &name) {
  std::vector<std::string> &names = Group(group);
  if (!FavoriteList::Toggle(names, name))
    return;
  CIniReader user((char *)MOD_USER_INI);
  user.WriteString("Favorites", group, FavoriteList::Join(names).c_str());
}

} // namespace Favorites
