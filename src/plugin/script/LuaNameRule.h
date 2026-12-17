#pragma once
#include <cctype>
#include <cstring>

// How a script may name an entry of a list: the definition, the definition
// without its prefix or the English name, in any case
namespace LuaNameRule {

inline bool Same(const char *a, const char *b) {
  while (*a && *b && std::tolower(static_cast<unsigned char>(*a)) == std::tolower(static_cast<unsigned char>(*b))) {
    ++a;
    ++b;
  }
  return !*a && !*b;
}

inline bool Matches(const char *given, const char *definition, const char *prefix, const char *english) {
  const size_t length = std::strlen(prefix);
  return Same(given, definition) || (!std::strncmp(definition, prefix, length) && Same(given, definition + length)) ||
         (english && Same(given, english));
}

} // namespace LuaNameRule
