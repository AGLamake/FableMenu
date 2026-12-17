#pragma once
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// What a theme.ini may say. Everything is optional, a value that can't be read
// is left as in the standard theme.
namespace ThemeSpec {

enum Color {
  text,
  muted,
  panel,
  field,
  raised,
  line,
  track,
  knob,
  chosen,
  dangerText,
  dangerLine,
  dangerHover,
  dangerFill,
  accent,
  colorCount
};

inline const char *ColorKey(int color) {
  static const char *const keys[colorCount] = {"text",        "muted",       "panel",        "field",       "raised",
                                               "line",        "track",       "knob",         "chosen",      "danger_text",
                                               "danger_line", "danger_hover", "danger_fill", "accent"};
  return keys[color];
}

enum Size {
  fontText,
  fontHeading,
  fontTitle,
  fontClock,
  panelRounding,
  windowRounding,
  frameRounding,
  tabRounding,
  scrollbarSize,
  spacingX,
  spacingY,
  paddingX,
  paddingY,
  windowPaddingX,
  windowPaddingY,
  border,
  headerHeight,
  sizeCount
};

struct SizeInfo {
  const char *key;
  float standard, min, max;
};

// in pixels at the menu size 1
inline const SizeInfo &Info(int size) {
  static const SizeInfo sizes[sizeCount] = {
      {"font", 16, 12, 24},           {"heading", 20, 12, 32},          {"title", 24, 12, 40},
      {"clock", 46, 20, 64},          {"panel_rounding", 12, 0, 24},    {"window_rounding", 8, 0, 16},
      {"frame_rounding", 7, 0, 16},   {"tab_rounding", 6, 0, 16},       {"scrollbar", 11, 6, 24},
      {"spacing_x", 8, 2, 20},        {"spacing_y", 7, 2, 20},          {"padding_x", 9, 2, 24},
      {"padding_y", 5, 1, 16},        {"window_padding_x", 12, 4, 32},  {"window_padding_y", 10, 4, 32},
      {"border", 1, 0, 2},            {"header_height", 80, 20, 240}};
  return sizes[size];
}

struct Theme {
  std::string name;
  // name_<code> of the language of the menu, wins over name
  std::string language, localName;
  bool hasColor[colorCount] = {};
  // red, green, blue, alpha
  float color[colorCount][4] = {};
  float size[sizeCount];
  // file names inside the folder of the theme
  std::string textFont, buttonFont, titleFont, logo, header;
  std::vector<std::string> errors;

  Theme() {
    for (int i = 0; i < sizeCount; i++)
      size[i] = Info(i).standard;
  }
};

// a path that stays inside the folder it is in
inline bool SafeName(const std::string &file) {
  if (file.empty() || file.size() > 120 || file[0] == '\\' || file[0] == '/')
    return false;
  return file.find("..") == std::string::npos && file.find(':') == std::string::npos;
}

inline std::string Trimmed(const std::string &value) {
  const size_t from = value.find_first_not_of(" \t\r");
  if (from == std::string::npos)
    return "";
  return value.substr(from, value.find_last_not_of(" \t\r") - from + 1);
}

inline std::string Lower(std::string value) {
  for (char &c : value)
    c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  return value;
}

// #RRGGBB or #RRGGBBAA
inline bool ParseColor(const std::string &value, float *color) {
  if ((value.size() != 7 && value.size() != 9) || value[0] != '#')
    return false;
  for (size_t i = 1; i < value.size(); i++)
    if (!isxdigit(static_cast<unsigned char>(value[i])))
      return false;
  for (int i = 0; i < 4; i++)
    color[i] = 2 * i + 3 <= static_cast<int>(value.size())
                   ? strtoul(value.substr(2 * i + 1, 2).c_str(), nullptr, 16) / 255.0f
                   : 1.0f;
  return true;
}

inline void Set(Theme &theme, const std::string &section, const std::string &key, const std::string &value) {
  const auto wrong = [&] { theme.errors.push_back("[" + section + "] " + key + "=" + value); };
  if (section == "theme") {
    if (key == "name")
      theme.name = value;
    else if (!theme.language.empty() && key == "name_" + theme.language)
      theme.localName = value;
  } else if (section == "colors") {
    int color = 0;
    while (color < colorCount && key != ColorKey(color))
      color++;
    float parsed[4];
    if (color == colorCount || !ParseColor(value, parsed))
      return wrong();
    memcpy(theme.color[color], parsed, sizeof(parsed));
    theme.hasColor[color] = true;
  } else if (section == "sizes") {
    for (int i = 0; i < sizeCount; i++) {
      if (key != Info(i).key)
        continue;
      char *end = nullptr;
      const float number = static_cast<float>(strtod(value.c_str(), &end));
      if (end == value.c_str() || *end || !(number >= Info(i).min && number <= Info(i).max))
        return wrong();
      theme.size[i] = number;
      return;
    }
    wrong();
  } else if (section == "fonts" || section == "images") {
    std::string *file = nullptr;
    if (section == "fonts")
      file = key == "text" ? &theme.textFont : key == "button" ? &theme.buttonFont
             : key == "title" ? &theme.titleFont : nullptr;
    else
      file = key == "logo" ? &theme.logo : key == "header" ? &theme.header : nullptr;
    if (!file || !SafeName(value))
      return wrong();
    *file = value;
  }
}

// the text of a theme.ini, UTF-8 with or without the mark
inline Theme Parse(const std::string &ini, const std::string &language = std::string()) {
  Theme theme;
  theme.language = language;
  std::string section;
  size_t at = ini.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
  while (at < ini.size()) {
    size_t end = ini.find('\n', at);
    if (end == std::string::npos)
      end = ini.size();
    const std::string row = Trimmed(ini.substr(at, end - at));
    at = end + 1;
    if (row.empty() || row[0] == ';' || row[0] == '#')
      continue;
    if (row[0] == '[') {
      section = Lower(row.substr(1, row.find(']') == std::string::npos ? std::string::npos : row.find(']') - 1));
      continue;
    }
    const size_t equals = row.find('=');
    if (equals == std::string::npos)
      continue;
    const std::string value = Trimmed(row.substr(equals + 1));
    if (!value.empty())
      Set(theme, section, Lower(Trimmed(row.substr(0, equals))), value);
  }
  if (!theme.localName.empty())
    theme.name = theme.localName;
  return theme;
}

// A TrueType font whose tables are all inside the file: the font builder trusts
// what it is given and a damaged file would crash it
inline bool LooksLikeFont(const unsigned char *data, size_t size) {
  const auto word = [data](size_t at) {
    return static_cast<unsigned>(data[at] << 24 | data[at + 1] << 16 | data[at + 2] << 8 | data[at + 3]);
  };
  if (size < 12 || (word(0) != 0x00010000 && word(0) != 0x74727565))
    return false;
  const unsigned count = data[4] << 8 | data[5];
  if (!count || count > 100 || 12 + 16 * static_cast<size_t>(count) > size)
    return false;
  static const char *const needed[] = {"cmap", "glyf", "head", "hhea", "hmtx", "loca", "maxp"};
  unsigned found = 0;
  for (unsigned i = 0; i < count; i++) {
    const size_t record = 12 + 16 * static_cast<size_t>(i);
    const unsigned offset = word(record + 8), length = word(record + 12);
    if (offset > size || length > size - offset)
      return false;
    for (int n = 0; n < 7; n++)
      if (!memcmp(data + record, needed[n], 4))
        found |= 1u << n;
  }
  return found == 0x7F;
}

} // namespace ThemeSpec
