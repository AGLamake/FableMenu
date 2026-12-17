#include "Sections.h"
#include "HeroCommon.h"
#include "../FunctionRegistry.h"
#include "../SoundList.h"
#include "../Strings.h"
#include "../Widgets.h"
#include "../../Sounds.h"
#include "../../menu/MenuCommon.h"
#include <algorithm>

namespace {

using SoundList::Row;

// keys of [NewMenu], in the order of SoundRule::Group
const char *const groupKeys[SoundRule::groupCount] = {"snd_abilities", "snd_effects",    "snd_creatures",
                                                      "snd_footsteps", "snd_collisions", "snd_gestures",
                                                      "snd_interface", "snd_games",      "snd_other"};

std::vector<int> found;
int generation = -1;
char query[96] = {};
// -1 for all of them
int group = -1;
std::string searched;
int searchedGroup = -2;

const std::string &Own(const char *key) { return NewMenuText("NewMenu", key); }

void Filter() {
  const std::vector<Row> &rows = SoundList::Rows();
  const std::string lowered = ToLowerUTF8(query);
  if (lowered == searched && group == searchedGroup && generation == dictionaryGeneration)
    return;
  generation = dictionaryGeneration;
  searched = lowered;
  searchedGroup = group;
  found.clear();
  for (int i = 0; i < (int)rows.size(); i++)
    if ((group < 0 || rows[i].group == group) && SoundRule::Matches(rows[i].search, lowered))
      found.push_back(i);
}

void SoundRow(const Row &row) {
  const bool playing = Sounds::Playing(row.tag);
  const bool available = Sounds::Available(row.tag);
  const float width = (std::max)(ImGui::CalcTextSize(Own("snd_play").c_str()).x,
                                 ImGui::CalcTextSize(Own("snd_stop").c_str()).x) +
                      ImGui::GetStyle().FramePadding.x * 2;
  ImGui::PushID(row.tag.c_str());
  ImGui::BeginDisabled(!available && !playing);
  if (StyledButton(Own(playing ? "snd_stop" : "snd_play").c_str(), ButtonLook::Small,
                   {width, ImGui::GetFrameHeight()})) {
    if (playing)
      Sounds::Stop(row.tag);
    else
      Sounds::Play(row.tag, row.looped);
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::AlignTextToFramePadding();
  if (available)
    ImGui::TextUnformatted(row.shown.c_str());
  else
    ImGui::TextDisabled("%s", row.shown.c_str());
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("%s\n%s", row.english.c_str(), row.tag.c_str());
  if (row.looped || !available) {
    ImGui::SameLine();
    ImGui::TextDisabled("%s", Own(available ? "snd_looped" : "snd_missing").c_str());
  }
  ImGui::PopID();
}

void DrawSounds(const std::string &) {
  if (!Sounds::Install()) {
    ImGui::TextDisabled("%s", Own("snd_unsupported").c_str());
    return;
  }
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
  ImGui::InputTextWithHint("##find", Own("snd_search").c_str(), query, sizeof(query));
  ImGui::SameLine();
  ImGui::SetNextItemWidth(-1);
  if (ImGui::BeginCombo("##group", Own(group < 0 ? "snd_all" : groupKeys[group]).c_str(),
                        ImGuiComboFlags_HeightLargest)) {
    for (int i = -1; i < SoundRule::groupCount; i++)
      if (ImGui::Selectable(Own(i < 0 ? "snd_all" : groupKeys[i]).c_str(), i == group))
        group = i;
    ImGui::EndCombo();
  }
  Filter();
  ImGui::TextDisabled("%s %d", Own("snd_found").c_str(), (int)found.size());

  ImGui::BeginChild("##sounds", {0.0f, ListHeight((int)found.size(), ImGui::GetFrameHeightWithSpacing())});
  ImGuiListClipper clipper;
  clipper.Begin((int)found.size());
  while (clipper.Step())
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
      SoundRow(SoundList::Rows()[found[i]]);
  ImGui::EndChild();
  ListDone();
}

} // namespace

void RegisterSoundSection() {
  RegisterFunctions({
      FnBlock("~sounds", FnInGame, DrawSounds),
      When(Sounds::Install, FnButton("sndstop", FnInGame, Sounds::StopAll)),
  });
}
