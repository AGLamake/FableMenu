#include "MenuCommon.h"
#include "../HeroPreview.h"

namespace {

struct ListRow {
  std::string original;
  std::string display;
  std::string search; // lower case
};

// The entries of a dictionary and the ones that pass the filter, made again
// only when the dictionaries or the filter text change
class FilteredRows {
public:
  const std::vector<const ListRow *> &
  Get(const std::map<std::string, Translation> &dir, SearchFilter &filter) {
    const bool reload = generation != dictionaryGeneration || size != dir.size();
    if (reload) {
      generation = dictionaryGeneration;
      size = dir.size();
      rows.clear();
      for (const auto &pair : dir) {
        const Translation &trans = pair.second;
        std::string display = trans.translate == trans.original
                                  ? trans.original
                                  : trans.translate + " [" + trans.original + "]";
        std::string search = ToLowerUTF8(display.c_str());
        rows.push_back({trans.original, std::move(display), std::move(search)});
      }
    }
    if (reload || text != filter.Text()) {
      text = filter.Text();
      shown.clear();
      for (const ListRow &row : rows) {
        if (filter.Pass(row.search))
          shown.push_back(&row);
      }
    }
    return shown;
  }

private:
  int generation = -1;
  size_t size = 0;
  std::string text;
  std::vector<ListRow> rows;
  std::vector<const ListRow *> shown;
};

// only the visible rows are drawn
void DrawCopyList(const std::vector<const ListRow *> &rows, std::string *clicked = nullptr) {
  ImGuiListClipper clipper;
  clipper.Begin((int)rows.size());
  while (clipper.Step()) {
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
      const ListRow &row = *rows[i];
      if (ImGui::Selectable(row.display.c_str(), false)) {
        char name[256] = {};
        char description[512] = {};
        snprintf(name, sizeof(name), "%s", row.original.c_str());
        snprintf(description, sizeof(description), "%s", row.display.c_str());
        CopyToClipboard(name, description);
        if (clicked)
          *clicked = row.original;
      }
    }
  }
}

} // namespace

void FableMenu::DrawCreatureList() {
  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(GetLang()
                   .ReadString("Creatures", "crt_list_text", "Creatures List")
                   .c_str(),
               &m_bSubmenuActive[SM_Creature_List]);

  static std::string chosen;
  DrawCreaturePreviewToggle();
  if (previewCreatures)
    HeroPreview::Show(chosen, true);
  static SearchFilter filter;
  ImGui::TextWrapped("%s", GetLang()
                         .ReadString("Creatures", "crt_list_text_copy",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      "%s", GetLang().ReadString("Creatures", "crt_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##wclist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  static FilteredRows rows;
  DrawCopyList(rows.Get(crt_dir, filter), &chosen);

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}

void FableMenu::DrawObjectList() {
  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(
      GetLang().ReadString("Objects", "obj_list_text", "Object List").c_str(),
      &m_bSubmenuActive[SM_Object_List]);

  static SearchFilter filter;
  ImGui::TextWrapped("%s", GetLang()
                         .ReadString("Lists", "list_copy_hint",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      "%s", GetLang().ReadString("Objects", "obj_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("##wolist");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##olist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  static FilteredRows rows;
  DrawCopyList(rows.Get(object_dir, filter));

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}

void FableMenu::DrawParticleList() {
  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(GetLang()
                   .ReadString("Particles", "part_list_text", "Particle List")
                   .c_str(),
               &m_bSubmenuActive[SM_Particle_List]);

  static ImGuiTextFilter filter;
  ImGui::TextWrapped("%s", GetLang()
                         .ReadString("Lists", "list_copy_hint",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      "%s", GetLang().ReadString("Particles", "part_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("##wplist");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##plist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  static int selectID = 0;
  static std::vector<int> shown;
  static std::string shownFilter;
  if (shown.empty() || shownFilter != filter.InputBuf) {
    shownFilter = filter.InputBuf;
    shown.clear();
    for (int n = 0; n < IM_ARRAYSIZE(szParticleList); n++) {
      if (filter.PassFilter(szParticleList[n]))
        shown.push_back(n);
    }
  }
  ImGuiListClipper clipper;
  clipper.Begin((int)shown.size());
  while (clipper.Step()) {
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
      const int n = shown[i];
      if (ImGui::Selectable(szParticleList[n], selectID == n)) {
        selectID = n;

        char name[256] = {};
        snprintf(name, sizeof(name), "%s", szParticleList[selectID]);
        CopyToClipboard(name);
      }
    }
  }

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}
