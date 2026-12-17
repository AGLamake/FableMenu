#pragma once
#include <cmath>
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

// The pages opened from this one
inline std::vector<int> ChildPages(const LayoutSpec::Section &section, int at, bool developer) {
  std::vector<int> pages;
  for (int i = 0; i < (int)section.tabs.size(); i++)
    if (i != at && section.tabs[i].parent == at && Shown(section.tabs[i].dev, developer))
      pages.push_back(i);
  return pages;
}

// The way down to a page, the page of the section left out
inline std::vector<int> PagePath(const LayoutSpec::Section &section, int at) {
  std::vector<int> path;
  for (int i = at; i >= 0 && i < (int)section.tabs.size() && section.tabs[i].depth > 0; i = section.tabs[i].parent)
    path.insert(path.begin(), i);
  return path;
}

// The page with this title, the first one of the section if there is none
inline int FindPage(const LayoutSpec::Section &section, const std::string &title) {
  for (int i = 0; i < (int)section.tabs.size(); i++)
    if (section.tabs[i].title == title)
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

// The tab and block of a function in the section; the block is empty for those
// drawn inside special blocks
inline bool FindItem(const LayoutSpec::Section &section, const std::string &id, int &tab, std::string &block) {
  for (int i = 0; i < (int)section.tabs.size(); i++) {
    for (const LayoutSpec::Block &each : section.tabs[i].blocks)
      for (const LayoutSpec::Item &item : each.items)
        if (item.id == id) {
          tab = i;
          block = each.title;
          return true;
        }
    for (const std::string &inner : section.tabs[i].inner)
      if (inner == id) {
        tab = i;
        block.clear();
        return true;
      }
  }
  return false;
}

struct Place {
  int section, tab;
  // only a developer gets to see it there
  bool dev;
};

inline bool FindPlace(const std::vector<LayoutSpec::Section> &layout, const std::string &id, Place &place) {
  for (int s = 0; s < (int)layout.size(); s++) {
    for (int t = 0; t < (int)layout[s].tabs.size(); t++) {
      const LayoutSpec::Tab &tab = layout[s].tabs[t];
      const bool dev = layout[s].dev || tab.dev;
      for (const LayoutSpec::Block &block : tab.blocks)
        for (const LayoutSpec::Item &item : block.items)
          if (item.id == id) {
            place = {s, t, dev || block.dev || item.dev};
            return true;
          }
      if (std::find(tab.inner.begin(), tab.inner.end(), id) != tab.inner.end()) {
        place = {s, t, dev};
        return true;
      }
    }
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

// the gap between the panel at its standard place and the edge of the screen
inline float PanelMargin(float screenWidth, float fontSize) {
  return (std::min)(fontSize * 0.75f, screenWidth * 0.02f);
}

// the narrowest and the lowest the rows of the menu still fit in
inline float PanelMinWidth(float screenWidth, float fontSize) {
  return (std::min)(fontSize * 32.0f, screenWidth - 2.0f * PanelMargin(screenWidth, fontSize));
}

inline float PanelMinHeight(float screenWidth, float screenHeight, float fontSize) {
  return (std::min)(fontSize * 30.0f, screenHeight - 2.0f * PanelMargin(screenWidth, fontSize));
}

inline float Within(float value, float low, float high) { return (std::max)(low, (std::min)(value, high)); }

inline float RailWidth(float panelWidth, float fontSize) {
  return (std::min)(fontSize * 10.0f, panelWidth * 0.3f);
}

// Sizes follow the font; a panel too big for the screen is cut to it. own is what
// the player has made of it: x, y, width and height as parts of the screen, x
// below zero at the chosen side, width zero for the standard place
inline Panel PanelRect(float screenWidth, float screenHeight, float fontSize, bool right,
                       const float *own = nullptr) {
  const float margin = PanelMargin(screenWidth, fontSize);
  Panel panel;
  panel.width = (std::min)(fontSize * 40.0f, screenWidth - 2.0f * margin);
  panel.height = screenHeight - 2.0f * margin;
  panel.y = margin;
  const bool sized = own && own[2] > 0.0f && own[3] > 0.0f;
  if (sized) {
    panel.width = Within(own[2] * screenWidth, PanelMinWidth(screenWidth, fontSize), screenWidth);
    panel.height = Within(own[3] * screenHeight, PanelMinHeight(screenWidth, screenHeight, fontSize), screenHeight);
    panel.y = Within(own[1] * screenHeight, 0.0f, screenHeight - panel.height);
  }
  panel.x = right ? screenWidth - margin - panel.width : margin;
  if (sized && own[0] >= 0.0f)
    panel.x = own[0] * screenWidth;
  panel.x = Within(panel.x, 0.0f, screenWidth - panel.width);
  panel.rail = RailWidth(panel.width, fontSize);
  return panel;
}

enum Edge { EdgeLeft = 1, EdgeRight = 2, EdgeTop = 4, EdgeBottom = 8 };

// the edges of the panel within grip of a point inside it
inline int EdgesAt(const Panel &panel, float x, float y, float grip) {
  if (x < panel.x || y < panel.y || x > panel.x + panel.width || y > panel.y + panel.height)
    return 0;
  return (x < panel.x + grip ? EdgeLeft : 0) | (x > panel.x + panel.width - grip ? EdgeRight : 0) |
         (y < panel.y + grip ? EdgeTop : 0) | (y > panel.y + panel.height - grip ? EdgeBottom : 0);
}

// the panel after the mouse has moved by dx, dy: moved whole with no edges
inline Panel Dragged(const Panel &from, int edges, float dx, float dy, float screenWidth, float screenHeight,
                     float fontSize) {
  Panel panel = from;
  const float minWidth = PanelMinWidth(screenWidth, fontSize);
  const float minHeight = PanelMinHeight(screenWidth, screenHeight, fontSize);
  if (!edges) {
    panel.x = Within(from.x + dx, 0.0f, screenWidth - from.width);
    panel.y = Within(from.y + dy, 0.0f, screenHeight - from.height);
  }
  if (edges & EdgeLeft) {
    panel.x = Within(from.x + dx, 0.0f, from.x + from.width - minWidth);
    panel.width = from.x + from.width - panel.x;
  }
  if (edges & EdgeRight)
    panel.width = Within(from.width + dx, minWidth, screenWidth - from.x);
  if (edges & EdgeTop) {
    panel.y = Within(from.y + dy, 0.0f, from.y + from.height - minHeight);
    panel.height = from.y + from.height - panel.y;
  }
  if (edges & EdgeBottom)
    panel.height = Within(from.height + dy, minHeight, screenHeight - from.y);
  panel.rail = RailWidth(panel.width, fontSize);
  return panel;
}

// what to keep of a panel. side is taken from it when it stands at an edge
inline void KeepPanel(const Panel &panel, float screenWidth, float screenHeight, float fontSize, float *own,
                      int &side) {
  const float margin = PanelMargin(screenWidth, fontSize);
  own[0] = panel.x / screenWidth;
  own[1] = panel.y / screenHeight;
  own[2] = panel.width / screenWidth;
  own[3] = panel.height / screenHeight;
  const bool left = std::fabs(panel.x - margin) < 2.0f;
  if (left || std::fabs(panel.x + panel.width - (screenWidth - margin)) < 2.0f) {
    own[0] = -1.0f;
    side = left ? 0 : 1;
  }
}

} // namespace MenuState
