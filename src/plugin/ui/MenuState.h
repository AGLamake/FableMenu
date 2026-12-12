#pragma once
#include "LayoutSpec.h"
#include <set>

// What the panel of the new menu shows and where it stands, apart from drawing
namespace MenuState {

inline bool Shown(bool devOnly, bool developer) { return !devOnly || developer; }

// The section with this id; the first one a player can see otherwise
inline int FindSection(const std::vector<LayoutSpec::Section> &layout, const std::string &id, bool developer) {
  int first = -1;
  for (int i = 0; i < (int)layout.size(); i++) {
    if (!Shown(layout[i].dev, developer))
      continue;
    if (layout[i].id == id)
      return i;
    if (first < 0)
      first = i;
  }
  return first < 0 ? 0 : first;
}

// The wanted tab if it can be seen; the first one that can otherwise
inline int FindTab(const LayoutSpec::Section &section, int wanted, bool developer) {
  if (wanted >= 0 && wanted < (int)section.tabs.size() && Shown(section.tabs[wanted].dev, developer))
    return wanted;
  for (int i = 0; i < (int)section.tabs.size(); i++)
    if (Shown(section.tabs[i].dev, developer))
      return i;
  return 0;
}

inline std::vector<const LayoutSpec::Item *> ShownItems(const LayoutSpec::Block &block, bool developer) {
  std::vector<const LayoutSpec::Item *> items;
  if (!Shown(block.dev, developer))
    return items;
  for (const LayoutSpec::Item &item : block.items)
    if (Shown(item.dev, developer))
      items.push_back(&item);
  return items;
}

inline bool FindItem(const LayoutSpec::Section &section, const std::string &id, int &tab, std::string &block) {
  for (int i = 0; i < (int)section.tabs.size(); i++)
    for (const LayoutSpec::Block &each : section.tabs[i].blocks)
      for (const LayoutSpec::Item &item : each.items)
        if (item.id == id) {
          tab = i;
          block = each.title;
          return true;
        }
  return false;
}

// "a,b,c" of an ini value
inline std::set<std::string> ParseList(const std::string &text) {
  std::set<std::string> list;
  std::string word;
  for (size_t i = 0; i <= text.size(); i++) {
    if (i < text.size() && text[i] != ',') {
      if (text[i] != ' ')
        word += text[i];
      continue;
    }
    if (!word.empty())
      list.insert(word);
    word.clear();
  }
  return list;
}

inline std::string JoinList(const std::set<std::string> &list) {
  std::string text;
  for (const std::string &word : list)
    text += (text.empty() ? "" : ",") + word;
  return text;
}

// toggled lists the blocks the player left otherwise than the layout has them
inline bool IsOpen(const std::set<std::string> &toggled, const std::string &block, bool folded) {
  return folded == (toggled.count(block) != 0);
}

struct Panel {
  float x, y, width, height, rail;
};

// Sizes follow the font; a panel too big for the screen is cut to it
inline Panel PanelRect(float screenWidth, float screenHeight, float fontSize, bool right) {
  const float margin = (std::min)(fontSize * 0.75f, screenWidth * 0.02f);
  Panel panel;
  panel.width = (std::min)(fontSize * 40.0f, screenWidth - 2.0f * margin);
  panel.height = screenHeight - 2.0f * margin;
  panel.x = right ? screenWidth - margin - panel.width : margin;
  panel.y = margin;
  panel.rail = (std::min)(fontSize * 10.0f, panel.width * 0.3f);
  return panel;
}

} // namespace MenuState
