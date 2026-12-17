#pragma once
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

// Rows of the names page and how they are found
namespace NameRule {

struct Row {
  int list = 0;
  int id = 0;
  std::string shown, internal, note;
  // name, internal name and number in lower case
  std::string search;
  bool crash = false;
  bool limited = false;
  bool looped = false;
};

// every word of the query has to be there
inline bool Matches(const std::string &text, const std::string &query) {
  size_t at = 0;
  while (at < query.size()) {
    size_t end = query.find(' ', at);
    if (end == std::string::npos)
      end = query.size();
    if (end > at && text.find(query.substr(at, end - at)) == std::string::npos)
      return false;
    at = end + 1;
  }
  return true;
}

// -1 unless the query is nothing but a number
inline int Number(const std::string &query) {
  if (query.empty() || query.size() > 9 || query.find_first_not_of("0123456789") != std::string::npos)
    return -1;
  return std::atoi(query.c_str());
}

// indices of the rows of the list, or of all of them for -1; the asked number comes first
inline std::vector<int> Find(const std::vector<Row> &rows, int list, const std::string &query) {
  std::vector<int> found;
  for (int i = 0; i < (int)rows.size(); i++)
    if ((list < 0 || rows[i].list == list) && Matches(rows[i].search, query))
      found.push_back(i);
  const int number = Number(query);
  if (number >= 0)
    std::stable_partition(found.begin(), found.end(), [&](int i) { return rows[i].id == number; });
  return found;
}

} // namespace NameRule
