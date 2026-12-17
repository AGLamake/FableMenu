#pragma once
#include "ThemeSpec.h"
#include <map>
#include <utility>

// A theme being edited. The files of its values are the full paths they are
// taken from, saving copies them into the folder of the theme.
namespace ThemeDraft {

struct Draft {
  std::string name;
  // the name_<code> lines of the theme, kept while its name stays
  std::vector<std::pair<std::string, std::string>> localNames;
  ThemeSpec::Theme values;
  // icons\<name>.png
  std::map<std::string, std::string> icons;
};

inline std::string Extension(const std::string &path) {
  const size_t dot = path.find_last_of(".\\/");
  return dot == std::string::npos || path[dot] != '.' ? std::string() : ThemeSpec::Lower(path.substr(dot));
}

// what a file of the draft is called inside the theme, empty if there is none
inline std::string FileName(const char *what, const std::string &source) {
  return source.empty() ? std::string() : what + Extension(source);
}

inline std::string Serialize(const Draft &draft) {
  const ThemeSpec::Theme &values = draft.values;
  std::string ini = "[Theme]\nname=" + draft.name + "\n";
  for (const auto &line : draft.localNames)
    ini += line.first + "=" + line.second + "\n";

  std::string section;
  for (int i = 0; i < ThemeSpec::colorCount; i++) {
    if (!values.hasColor[i])
      continue;
    int part[4];
    for (int n = 0; n < 4; n++) {
      const float value = values.color[i][n];
      part[n] = value <= 0 ? 0 : value >= 1 ? 255 : static_cast<int>(value * 255 + 0.5f);
    }
    char text[16];
    if (part[3] == 255)
      snprintf(text, sizeof(text), "#%02X%02X%02X", part[0], part[1], part[2]);
    else
      snprintf(text, sizeof(text), "#%02X%02X%02X%02X", part[0], part[1], part[2], part[3]);
    section += std::string(ThemeSpec::ColorKey(i)) + "=" + text + "\n";
  }
  if (!section.empty())
    ini += "\n[Colors]\n" + section;

  section.clear();
  for (int i = 0; i < ThemeSpec::sizeCount; i++) {
    const ThemeSpec::SizeInfo &info = ThemeSpec::Info(i);
    float value = values.size[i];
    value = value < info.min ? info.min : value > info.max ? info.max : value;
    if (value == info.standard)
      continue;
    char text[32];
    snprintf(text, sizeof(text), "%g", value);
    section += std::string(info.key) + "=" + text + "\n";
  }
  if (!section.empty())
    ini += "\n[Sizes]\n" + section;

  const auto files = [&ini](const char *title, std::initializer_list<std::pair<const char *, const std::string *>> list) {
    std::string lines;
    for (const auto &file : list)
      if (!file.second->empty())
        lines += std::string(file.first) + "=" + FileName(file.first, *file.second) + "\n";
    if (!lines.empty())
      ini += std::string("\n[") + title + "]\n" + lines;
  };
  files("Fonts", {{"text", &values.textFont}, {"button", &values.buttonFont}, {"title", &values.titleFont}});
  files("Images", {{"logo", &values.logo}, {"header", &values.header}});
  return ini;
}

inline bool Same(const Draft &a, const Draft &b) {
  return Serialize(a) == Serialize(b) && a.icons == b.icons && a.values.textFont == b.values.textFont &&
         a.values.buttonFont == b.values.buttonFont && a.values.titleFont == b.values.titleFont &&
         a.values.logo == b.values.logo && a.values.header == b.values.header;
}

inline std::vector<std::pair<std::string, std::string>> LocalNames(const std::string &ini) {
  std::vector<std::pair<std::string, std::string>> names;
  std::string section;
  size_t at = ini.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
  while (at < ini.size()) {
    size_t end = ini.find('\n', at);
    if (end == std::string::npos)
      end = ini.size();
    const std::string row = ThemeSpec::Trimmed(ini.substr(at, end - at));
    at = end + 1;
    if (!row.empty() && row[0] == '[') {
      section = ThemeSpec::Lower(row);
      continue;
    }
    const size_t equals = row.find('=');
    if (section != "[theme]" || equals == std::string::npos)
      continue;
    const std::string key = ThemeSpec::Lower(ThemeSpec::Trimmed(row.substr(0, equals)));
    const std::string value = ThemeSpec::Trimmed(row.substr(equals + 1));
    if (key.compare(0, 5, "name_") == 0 && !value.empty())
      names.push_back({key, value});
  }
  return names;
}

// the folder for a theme of this name, empty if it can't be one
inline std::string FolderName(const std::string &name) {
  std::string folder;
  for (const char c : name)
    if (static_cast<unsigned char>(c) >= 32 && !strchr("\\/:*?\"<>|", c))
      folder += c;
  folder = ThemeSpec::Trimmed(folder);
  constexpr size_t longest = 48;
  if (folder.size() > longest) {
    size_t end = longest;
    while (end && (static_cast<unsigned char>(folder[end]) & 0xC0) == 0x80)
      --end;
    folder.resize(end);
  }
  while (!folder.empty() && (folder.back() == '.' || folder.back() == ' '))
    folder.pop_back();
  // Windows keeps these for devices
  const std::string lower = ThemeSpec::Lower(folder.substr(0, folder.find('.')));
  const bool port = lower.size() == 4 && (lower.compare(0, 3, "com") == 0 || lower.compare(0, 3, "lpt") == 0) &&
                    isdigit(static_cast<unsigned char>(lower[3]));
  if (port || lower == "con" || lower == "prn" || lower == "aux" || lower == "nul" || folder.find("..") != std::string::npos)
    return {};
  return folder;
}

// the themes that come with the menu, an update writes them anew
inline bool Shipped(const std::string &folder) {
  const std::string lower = ThemeSpec::Lower(folder);
  return lower == "contrast" || lower == "fable1" || lower == "fable2" || lower == "fable3" || lower == "future";
}

} // namespace ThemeDraft
