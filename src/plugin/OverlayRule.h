#pragma once
#include "GameTime.h"
#include <cstdio>
#include <string>
#include <vector>

// The lines of the values shown over the game and the corner they stand in
namespace OverlayRule {

enum Item { Position, Health, Will, Time, Region, Village, Count };
constexpr int allItems = (1 << Count) - 1;

enum { TopLeft, TopRight, BottomLeft, BottomRight, CornerCount };

struct Values {
  bool hero = false;
  float x = 0, y = 0, z = 0;
  int health = 0, maxHealth = 0;
  bool stats = false;
  int will = 0, maxWill = 0;
  bool clock = false;
  float time = 0; // of day, 0 to 1
  std::string region;
  // EScriptVillageAttitude of the nearest village, -1 without one
  int village = -1;
};

struct Labels {
  std::string name[Count];
  std::string attitude[3];
};

// only of the chosen items that the game has a value for
inline std::vector<std::string> Lines(int items, const Values &values, const Labels &labels) {
  std::vector<std::string> lines;
  char text[64];
  auto add = [&](Item item, const std::string &value) { lines.push_back(labels.name[item] + ": " + value); };
  auto chosen = [items](Item item) { return (items & (1 << item)) != 0; };

  if (chosen(Position) && values.hero) {
    std::snprintf(text, sizeof(text), "%.1f %.1f %.1f", values.x, values.y, values.z);
    add(Position, text);
  }
  if (chosen(Health) && values.hero) {
    std::snprintf(text, sizeof(text), "%d / %d", values.health, values.maxHealth);
    add(Health, text);
  }
  if (chosen(Will) && values.stats) {
    std::snprintf(text, sizeof(text), "%d / %d", values.will, values.maxWill);
    add(Will, text);
  }
  if (chosen(Time) && values.clock) {
    char time[6];
    FormatGameTime(values.time, time);
    add(Time, time);
  }
  if (chosen(Region) && !values.region.empty())
    add(Region, values.region);
  if (chosen(Village) && values.village >= 0 && values.village < 3)
    add(Village, labels.attitude[values.village]);
  return lines;
}

struct Place {
  float x, y, pivotX, pivotY;
};

inline Place Corner(int corner, float width, float height, float margin) {
  const bool right = corner == TopRight || corner == BottomRight;
  const bool bottom = corner == BottomLeft || corner == BottomRight;
  return {right ? width - margin : margin, bottom ? height - margin : margin, right ? 1.0f : 0.0f,
          bottom ? 1.0f : 0.0f};
}

} // namespace OverlayRule
