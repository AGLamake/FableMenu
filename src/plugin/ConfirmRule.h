#pragma once
#include <string>

// What a question is remembered as when the player asks not to see it again:
// the same for every thing it is asked about
inline std::string ConfirmKind(const std::string &id) {
  const auto digits = [&id](size_t from) {
    return from < id.size() && id.find_first_not_of("0123456789", from) == std::string::npos;
  };
  if (id.compare(0, 5, "card:") == 0) {
    const std::string what = id.substr(id.rfind(':') + 1);
    return what == "crash" ? what : "card:" + what;
  }
  // placing by mouse asks only about what crashes the game
  if (id.compare(0, 5, "mouse") == 0 && digits(5))
    return "crash";
  if (id.size() > 2 && id[0] == 'q' && (id[1] == 'a' || id[1] == 'c' || id[1] == 'd') && digits(2))
    return id.substr(0, 2);
  if (id.compare(0, 4, "del_") == 0)
    return "del";
  std::string kind;
  for (const char c : id)
    if (c != ' ' && c != ',')
      kind += c;
  return kind;
}
