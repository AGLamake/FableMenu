#include "Sections.h"
#include "../FunctionRegistry.h"
#include "../NameRule.h"
#include "../SoundList.h"
#include "../Strings.h"
#include "../Widgets.h"
#include "../../Menu.h"
#include "../../menu/MenuCommon.h"

namespace {

using NameRule::Row;

struct NameList {
  // key of [NewMenu]
  const char *title;
  const std::map<std::string, Translation> *names;
};

const NameList lists[] = {{"names_creatures", &crt_dir},
                          {"names_objects", &object_dir},
                          {"names_buildings", &building_dir},
                          {"names_effects", nullptr},
                          {"names_sounds", &sounds_dir},
                          {"names_quests", &quests_dir},
                          {"names_places", &holysites_dir},
                          {"names_factions", &factions_dir},
                          {"names_brains", &brain_dir},
                          {"names_attacks", &attack_dir},
                          {"names_weapons", &weapons_dir},
                          {"names_expressions", &expressions_dir},
                          {"names_animations", &creature_animations_dir},
                          {"names_creature_modes", &creature_modes_dir},
                          {"names_player_modes", &player_modes_dir}};
const int listCount = IM_ARRAYSIZE(lists);

std::vector<Row> rows;
std::vector<int> found;
int generation = -1;
char query[96] = {};
// -1 for all of them
int list = -1;
std::string searched;
int searchedList = -2;
int chosen = -1;

const std::string &Own(const char *key) { return NewMenuText("NewMenu", key); }

void Add(Row row) {
  const std::string all = row.shown + " " + row.internal + " " + std::to_string(row.id);
  row.search = ToLowerUTF8(all.c_str());
  rows.push_back(std::move(row));
}

void Load() {
  if (generation == dictionaryGeneration)
    return;
  generation = dictionaryGeneration;
  rows.clear();
  chosen = -1;
  searchedList = -2;
  for (int i = 0; i < listCount; i++) {
    const size_t first = rows.size();
    if (!lists[i].names) {
      int id = 0;
      for (const char *name : szParticleList) {
        Row row;
        row.list = i;
        row.id = id++;
        row.shown = row.internal = name;
        Add(row);
      }
      continue;
    }
    for (const auto &entry : *lists[i].names) {
      Row row;
      row.list = i;
      row.id = std::atoi(entry.first.c_str());
      row.internal = entry.second.original;
      row.shown = entry.second.translate;
      row.note = entry.second.note;
      // the third column of sounds.csv marks the looping ones, not the crashing
      if (lists[i].names == &sounds_dir) {
        row.looped = entry.second.crash == "1";
        if (row.shown == row.internal)
          row.shown = SoundRule::EnglishName(row.internal);
      } else {
        row.crash = entry.second.crash == "1";
        row.limited = entry.second.limited == "1";
      }
      Add(row);
    }
    std::sort(rows.begin() + first, rows.end(), [](const Row &a, const Row &b) { return a.id < b.id; });
  }
}

void Filter() {
  const std::string lowered = ToLowerUTF8(query);
  if (lowered == searched && list == searchedList)
    return;
  searched = lowered;
  searchedList = list;
  found = NameRule::Find(rows, list, lowered);
}

void Value(const char *label, const std::string &value) {
  if (value.empty())
    return;
  ImGui::PushID(label);
  if (StyledButton(Own("names_copy").c_str(), ButtonLook::Small))
    ImGui::SetClipboardText(value.c_str());
  ImGui::SameLine();
  ImGui::TextDisabled("%s:", Own(label).c_str());
  ImGui::SameLine();
  ImGui::TextWrapped("%s", value.c_str());
  ImGui::PopID();
}

std::string Flags(const Row &row) {
  std::string text;
  const auto add = [&text](bool on, const char *key) {
    if (on)
      text += (text.empty() ? "" : ", ") + Own(key);
  };
  add(row.crash, "names_crash");
  add(row.limited, "names_limited");
  add(row.looped, "snd_looped");
  return text;
}

void Chosen() {
  if (chosen < 0) {
    ImGui::TextDisabled("%s", Own("names_pick").c_str());
    return;
  }
  const Row &row = rows[chosen];
  Value("names_id", std::to_string(row.id));
  Value("names_internal", row.internal);
  Value("names_name", row.shown);
  Value("names_note", row.note);
  Value("names_flags", Flags(row));
}

void NameRow(int index, float idWidth, float nameWidth) {
  const Row &row = rows[index];
  ImGui::PushID(index);
  const float from = ImGui::GetCursorPosX();
  if (ImGui::Selectable("##row", index == chosen))
    chosen = index;
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", Own(lists[row.list].title).c_str());
  ImGui::SameLine(from);
  ImGui::Text("%d", row.id);
  ImGui::SameLine(from + idWidth);
  if (row.crash)
    ImGui::TextColored(ThemeColor::dangerText, "%s", row.shown.c_str());
  else
    ImGui::TextUnformatted(row.shown.c_str());
  if (row.internal != row.shown) {
    ImGui::SameLine((std::max)(from + idWidth + nameWidth,
                               from + idWidth + ImGui::CalcTextSize(row.shown.c_str()).x +
                                   ImGui::GetStyle().ItemSpacing.x * 2));
    ImGui::TextDisabled("%s", row.internal.c_str());
  }
  ImGui::PopID();
}

void DrawNames(const std::string &) {
  Load();
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
  ImGui::InputTextWithHint("##find", Own("names_search").c_str(), query, sizeof(query));
  ImGui::SameLine();
  ImGui::SetNextItemWidth(-1);
  if (ImGui::BeginCombo("##list", Own(list < 0 ? "names_all" : lists[list].title).c_str(),
                        ImGuiComboFlags_HeightLargest)) {
    for (int i = -1; i < listCount; i++)
      if (ImGui::Selectable(Own(i < 0 ? "names_all" : lists[i].title).c_str(), i == list))
        list = i;
    ImGui::EndCombo();
  }
  Filter();
  Chosen();
  ImGui::TextDisabled("%s %d", Own("names_found").c_str(), (int)found.size());

  const float idWidth = ImGui::CalcTextSize("000000").x;
  ImGui::BeginChild("##names", {0.0f, ListHeight((int)found.size(), ImGui::GetTextLineHeightWithSpacing())});
  const float nameWidth = ImGui::GetContentRegionAvail().x * 0.4f;
  ImGuiListClipper clipper;
  clipper.Begin((int)found.size());
  while (clipper.Step())
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
      NameRow(found[i], idWidth, nameWidth);
  ImGui::EndChild();
  ListDone();
}

} // namespace

void RegisterNamesSection() {
  RegisterFunctions({
      FnBlock("~names", 0, DrawNames),
  });
}
