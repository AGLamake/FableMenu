#pragma once
#include "MenuCommon.h"
#include <functional>

// A combo box with a search field above its rows

struct SearchRow {
  int id;
  std::string value; // internal name, may be empty
  std::string shown;
  std::string search; // lower case
  bool crashes;
};
using SearchRows = std::vector<SearchRow>;

void AddSearchRow(SearchRows &rows, int id, const std::string &name, const std::string &value = "",
                  bool crashes = false);
// All of a dictionary by name, with its ids
void AddSearchRows(SearchRows &rows, const std::map<std::string, Translation> &dir, bool crashing = true);

// Rows of a long list, made again only when the dictionaries change
class SearchList {
public:
  template <typename Fill> const SearchRows &Get(Fill fill) {
    if (generation != dictionaryGeneration) {
      generation = dictionaryGeneration;
      rows.clear();
      fill(rows);
    }
    return rows;
  }

private:
  int generation = -1;
  SearchRows rows;
};

struct SearchPick {
  int id = -1;
  std::string value;
  // by hand, so there is no row and no id
  bool typed = false;
};

// The entries known to crash the game are left out of the lists unless asked for.
// The old menu shows them as it always did
bool HideCrashing();

// True when something is picked. With manual the player may also enter a name
// that is not in the list. With a favorites group the rows have stars, and the
// marked ones stand first
bool SearchCombo(const char *label, const std::string &preview, const SearchRows &rows, int current,
                 SearchPick &pick, bool manual = false, int flags = 0, const char *favorites = nullptr);
// the same, the rows are made only while the list is open
bool SearchCombo(const char *label, const std::string &preview, const std::function<void(SearchRows &)> &fill,
                 int current, SearchPick &pick, bool manual = false, int flags = 0,
                 const char *favorites = nullptr);

// A definition from what was typed, a name or a number. Zero or less if the
// game has none
int TypedDef(const std::string &text);
// the translation, or the name itself
std::string ListName(const std::map<std::string, Translation> &dir, const std::string &name);
