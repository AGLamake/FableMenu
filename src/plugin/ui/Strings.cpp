#include "Strings.h"
#include "../menu/MenuCommon.h"
#include <unordered_map>

namespace {

const char *English(const char *section, const std::string &key) {
  static const std::unordered_map<std::string, const char *> english = [] {
    std::unordered_map<std::string, const char *> table;
    for (int i = 0; i < englishStringCount; i++)
      table[std::string(englishStrings[i].section) + "/" + englishStrings[i].key] = englishStrings[i].text;
    return table;
  }();
  const auto found = english.find(std::string(section) + "/" + key);
  return found == english.end() ? "" : found->second;
}

} // namespace

const std::string &NewMenuText(const char *section, const std::string &key) {
  // CLang remembers the default by its address, so it has to be the same one every time
  const char *text = English(section, key);
  return strcmp(section, "Functions") == 0 ? GetLang().ReadString("Functions", key.c_str(), text)
                                           : GetLang().ReadString("NewMenu", key.c_str(), text);
}

std::string EnglishFunctionText(const std::string &key) { return English("Functions", key); }
