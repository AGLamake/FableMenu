#pragma once
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

// A sound event of the game is named by its conditions, SI_HERO;SE_FOOTSTEP;
// MATERIAL_GRASS, or by one CS_ word of an effect. The English of the list and
// the group of a sound come from that name.
namespace SoundRule {

enum Group { abilities, effects, creatures, footsteps, collisions, gestures, interface_, games, other, groupCount };

inline bool Starts(const std::string &text, const char *start) { return text.compare(0, strlen(start), start) == 0; }

// GRASS_SNOW as "grass snow"
inline std::string Words(const std::string &name) {
  std::string words;
  for (const char c : name)
    words += c == '_' ? ' ' : static_cast<char>(tolower(static_cast<unsigned char>(c)));
  while (!words.empty() && words.back() == ' ')
    words.pop_back();
  return words;
}

inline std::string Capital(std::string text) {
  if (!text.empty())
    text[0] = static_cast<char>(toupper(static_cast<unsigned char>(text[0])));
  return text;
}

inline std::vector<std::string> Parts(const std::string &tag) {
  std::vector<std::string> parts;
  size_t at = 0;
  while (at < tag.size()) {
    size_t end = tag.find(';', at);
    if (end == std::string::npos)
      end = tag.size();
    parts.push_back(tag.substr(at, end - at));
    at = end + 1;
  }
  return parts;
}

inline std::string EnglishName(const std::string &tag) {
  std::string who, what, materials, voice;
  for (const std::string &part : Parts(tag)) {
    if (Starts(part, "SI_"))
      who = Capital(Words(part.substr(3)));
    else if (Starts(part, "MATERIAL_"))
      materials += (materials.empty() ? "" : ", ") + Words(part.substr(9));
    else if (Starts(part, "VOICE"))
      voice = ", voice " + Words(part.substr(5));
    else
      what = Words(part.substr(Starts(part, "SE_") || Starts(part, "CS_") ? 3 : 0));
  }
  std::string name = who.empty() ? Capital(what) : who + (what.empty() ? "" : ": " + what);
  if (!materials.empty())
    name += " (" + materials + ")";
  return name + voice;
}

inline Group GroupOf(const std::string &tag) {
  const auto has = [&tag](const char *part) { return tag.find(part) != std::string::npos; };
  if (has("SE_COLLISION"))
    return collisions;
  if (has("SE_FOOTSTEP"))
    return footsteps;
  if (Starts(tag, "SI_"))
    return creatures;
  if (Starts(tag, "CS_HERO_ABILITY_"))
    return abilities;
  if (has("PARTICLE_"))
    return effects;
  if (has("EXPRESSION_"))
    return gestures;
  if (has("TAVERN_GAME_") || has("MINIGAME") || has("FISHING_"))
    return games;
  if (has("CS_GUI_") || has("HIGHLIGHT_") || has("MULTIPLIER_"))
    return interface_;
  return other;
}

// whether the lower case text has every word of the lower case query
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

} // namespace SoundRule
