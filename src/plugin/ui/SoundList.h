#pragma once
#include "../SoundRule.h"
#include <string>
#include <vector>

// The sounds of sounds.csv as the menu lists them
namespace SoundList {

struct Row {
  std::string tag, shown, english, search;
  SoundRule::Group group;
  bool looped;
};

// sorted by the name shown, made again when the dictionaries change
const std::vector<Row> &Rows();
// those that go round, what a shield can sound like
const std::vector<const Row *> &Looped();

} // namespace SoundList
