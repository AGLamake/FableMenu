#pragma once
#include "MenuFunction.h"
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

// Where each function of the new menu stands: sections, tabs and blocks, read
// from a short text (src/plugin/ui/Layout.cpp). Titles are lang.ini keys of
// [NewMenu]; "-" means no title. One entry per line:
//
//   | hero                 the following sections form the group grp_hero ("|" alone: no title)
//   @ hero hero            section sec_hero with the icon "hero"; "@?" only in developer mode
//   # hero_state           page of the section; "#?" only in developer mode
//   # -                    the page of the section itself
//   ## hero_state          page under the last "#" one, "###" under the last "##"
//   = hero_gold : a b ~c   block with its functions; "=>" folded, "=?" developer, "=>?" both
//   + hp maxhp             functions drawn inside the tab's special blocks
//
// "?id" is a function only for developers, "~id" a special block, "~id:arg"
// one that gets an argument.
namespace LayoutSpec {

struct Item {
  std::string id;
  std::string arg;
  bool special = false;
  bool dev = false;
};

struct Block {
  std::string title;
  bool folded = false;
  bool dev = false;
  std::vector<Item> items;
};

// A page of a section. They go down a tree: the first one, with no title, is the
// section itself
struct Tab {
  std::string title;
  bool dev = false;
  // the page it is opened from, -1 for the page of the section
  int parent = -1;
  int depth = 0;
  std::vector<Block> blocks;
  std::vector<std::string> inner;
};

struct Section {
  std::string id;
  std::string icon;
  std::string group;
  bool dev = false;
  std::vector<Tab> tabs;
};

inline bool ValidId(const std::string &id) {
  if (id.empty() || id.size() > 24)
    return false;
  return std::all_of(id.begin(), id.end(),
                     [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

inline std::vector<std::string> Words(const std::string &text) {
  std::istringstream in(text);
  std::vector<std::string> words;
  std::string word;
  while (in >> word)
    words.push_back(word);
  return words;
}

inline std::vector<Section> ParseLayout(const char *text, std::vector<std::string> *errors = nullptr) {
  std::vector<Section> layout;
  std::string group;
  std::istringstream in(text);
  std::string line;
  int number = 0;
  auto fail = [&](const std::string &what) {
    if (errors)
      errors->push_back("line " + std::to_string(number) + ": " + what);
  };
  auto title = [](const std::string &word) { return word == "-" ? std::string() : word; };
  while (std::getline(in, line)) {
    ++number;
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    const std::vector<std::string> words = Words(line);
    if (words.empty())
      continue;
    const char kind = words[0][0];
    std::string marks = words[0].substr(1);
    const bool dev = marks.find('?') != std::string::npos;
    const bool folded = marks.find('>') != std::string::npos;
    if (kind == '|') {
      group = words.size() > 1 ? words[1] : "";
      continue;
    }
    if (kind == '@') {
      if (words.size() != 3 || !ValidId(words[1])) {
        fail("a section needs an id and an icon");
        continue;
      }
      Section section;
      section.id = words[1];
      section.icon = words[2];
      section.group = group;
      section.dev = dev;
      layout.push_back(section);
      continue;
    }
    if (layout.empty()) {
      fail("no section above");
      continue;
    }
    std::vector<Tab> &tabs = layout.back().tabs;
    if (kind == '#') {
      if (words.size() != 2) {
        fail("a tab needs one title");
        continue;
      }
      Tab tab;
      tab.title = title(words[1]);
      tab.dev = dev;
      if (!tab.title.empty()) {
        tab.depth = (int)std::count(words[0].begin(), words[0].end(), '#');
        for (int i = (int)tabs.size() - 1; i >= 0 && tab.parent < 0; i--)
          if (tabs[i].depth == tab.depth - 1)
            tab.parent = i;
        if (tab.parent < 0 && tab.depth > 1) {
          fail("no page above");
          continue;
        }
        // nobody but a developer gets below a developer page
        tab.dev = dev || (tab.parent >= 0 && tabs[tab.parent].dev);
      }
      tabs.push_back(tab);
      continue;
    }
    if (tabs.empty()) {
      fail("no tab above");
      continue;
    }
    if (kind == '+') {
      bool ok = true;
      for (size_t i = 1; i < words.size(); i++)
        ok = ok && ValidId(words[i]);
      if (!ok) {
        fail("not a function id");
        continue;
      }
      tabs.back().inner.insert(tabs.back().inner.end(), words.begin() + 1, words.end());
      continue;
    }
    if (kind != '=') {
      fail("unknown line");
      continue;
    }
    if (words.size() < 4 || words[2] != ":") {
      fail("a block needs a title, ':' and its functions");
      continue;
    }
    Block block;
    block.title = title(words[1]);
    block.folded = folded;
    block.dev = dev;
    bool ok = true;
    for (size_t i = 3; i < words.size(); i++) {
      Item item;
      std::string word = words[i];
      if (word[0] == '?') {
        item.dev = true;
        word = word.substr(1);
      }
      if (!word.empty() && word[0] == '~') {
        item.special = true;
        const size_t colon = word.find(':');
        if (colon != std::string::npos) {
          item.arg = word.substr(colon + 1);
          word = word.substr(0, colon);
        }
        ok = ok && ValidId(word.substr(1));
      } else {
        ok = ok && ValidId(word);
      }
      item.id = word;
      block.items.push_back(item);
    }
    if (!ok) {
      fail("not a function id");
      continue;
    }
    tabs.back().blocks.push_back(block);
  }
  return layout;
}

// Functions of the section a player can see, without the special blocks
inline std::vector<std::string> VisibleIds(const Section &section, bool developer) {
  std::vector<std::string> ids;
  if (section.dev && !developer)
    return ids;
  for (const Tab &tab : section.tabs) {
    if (tab.dev && !developer)
      continue;
    for (const Block &block : tab.blocks) {
      if (block.dev && !developer)
        continue;
      for (const Item &item : block.items)
        if (!item.special && (!item.dev || developer))
          ids.push_back(item.id);
    }
    ids.insert(ids.end(), tab.inner.begin(), tab.inner.end());
  }
  return ids;
}

} // namespace LayoutSpec
