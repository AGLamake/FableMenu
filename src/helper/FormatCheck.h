#pragma once
#include <cstring>
#include <string>

// Many strings of a translation are used as printf formats, and one with
// other arguments than the English text can crash the game
namespace FormatCheck {

// the conversions of a format in order, '?' for a lone percent sign
inline std::string Arguments(const char *text) {
  std::string found;
  for (const char *at = std::strchr(text, '%'); at; at = std::strchr(at, '%')) {
    ++at;
    if (*at == '%') {
      ++at;
      continue;
    }
    while (*at && std::strchr("-+ #0", *at))
      ++at;
    while (*at && std::strchr("*.0123456789", *at)) {
      // the width is an argument of its own
      if (*at++ == '*')
        found += '*';
    }
    while (*at && std::strchr("hlLzjt", *at))
      found += *at++;
    if (*at && std::strchr("diouxXeEfFgGaAcspn", *at))
      found += *at++;
    else
      found += '?';
  }
  return found;
}

inline bool Same(const char *translated, const char *original) {
  return Arguments(translated) == Arguments(original);
}

} // namespace FormatCheck
