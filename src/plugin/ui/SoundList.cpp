#include "SoundList.h"
#include "../menu/MenuCommon.h"
#include <algorithm>

namespace SoundList {
namespace {

std::vector<Row> rows;
std::vector<const Row *> looped;
int generation = -1;

void Load() {
  if (generation == dictionaryGeneration)
    return;
  generation = dictionaryGeneration;
  rows.clear();
  looped.clear();
  for (const auto &entry : sounds_dir) {
    Row row;
    row.tag = entry.second.original;
    row.english = SoundRule::EnglishName(row.tag);
    // the list without a translation has the event's own name
    row.shown = entry.second.translate == row.tag ? row.english : entry.second.translate;
    const std::string all = row.shown + " " + row.english + " " + row.tag;
    row.search = ToLowerUTF8(all.c_str());
    row.group = SoundRule::GroupOf(row.tag);
    // the third column of sounds.csv marks the looping ones
    row.looped = entry.second.crash == "1";
    rows.push_back(row);
  }
  std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.shown < b.shown; });
  for (const Row &row : rows)
    if (row.looped)
      looped.push_back(&row);
}

} // namespace

const std::vector<Row> &Rows() {
  Load();
  return rows;
}

const std::vector<const Row *> &Looped() {
  Load();
  return looped;
}

} // namespace SoundList
