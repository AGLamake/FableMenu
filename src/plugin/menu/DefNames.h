#pragma once
#include "MenuCommon.h"
#include <unordered_map>

// How a thing's definition is named in the lists. The name depends only on the definition, so it is read
// from the game once per definition and again only when the dictionaries change, not for every row
// of every frame.
struct DefName {
  std::string internal;
  std::string display;
  // display and internal name together in lower case, for the search
  std::string search;
  bool crashes = false;
};

class DefNameCache {
public:
  // fallback is shown when the game has no name
  const DefName &Get(CThing *thing, const std::map<std::string, Translation> &dir,
                     const char *fallback = "?") {
    if (generation != dictionaryGeneration) {
      names.clear();
      generation = dictionaryGeneration;
    }
    const int index = thing->GetDefIndex();
    auto found = names.find(index);
    if (found != names.end())
      return found->second;

    const CDefString defName = thing->GetDefName();
    CCharString buffer;
    CDefString::GetString(&buffer, defName.tablePos);
    const char *internal = buffer.unk ? buffer.GetStringData() : nullptr;
    DefName entry;
    entry.internal = internal ? internal : fallback;
    entry.display = entry.internal;
    auto result = findValue(dir, entry.internal);
    if (!isPairEmpty(result)) {
      entry.display = result.second.translate;
      entry.crashes = result.second.crash == "1";
    }
    entry.search = ToLowerUTF8((entry.display + " " + entry.internal).c_str());
    return names.emplace(index, std::move(entry)).first->second;
  }

private:
  int generation = -1;
  std::unordered_map<int, DefName> names;
};
