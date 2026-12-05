#include "MenuCommon.h"

void FableMenu::DrawCreatureList() {
  std::string selectID = "";

  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(GetLang()
                   .ReadString("Creatures", "crt_list_text", "Creatures List")
                   .c_str(),
               &m_bSubmenuActive[SM_Creature_List]);

  static ImGuiTextFilter filter;
  ImGui::TextWrapped(GetLang()
                         .ReadString("Creatures", "crt_list_text_copy",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      GetLang().ReadString("Creatures", "crt_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##wclist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  for (auto &pair : crt_dir) {
    const std::string key = pair.first;
    const std::string value = pair.second.original;
    const std::string display_text =
        pair.second.translate == pair.second.original
            ? pair.second.original
            : pair.second.translate + " [" + pair.second.original + "]";

    if (PassFilterNoCase(filter, display_text.c_str())) {
      bool is_selected = (selectID == key);
      if (ImGui::Selectable(display_text.c_str(), is_selected)) {
        selectID = key;

        char name[256] = {};
        char description[512] = {};
        sprintf(name, "%s", value.c_str());
        sprintf(description, "%s", display_text.c_str());
        CopyToClipboard(name, description);
      }
    }
  }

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

  static ImGuiTextFilter filter;
  ImGui::TextWrapped(GetLang()
                         .ReadString("Lists", "list_copy_hint",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      GetLang().ReadString("Objects", "obj_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("##wolist");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##olist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  std::string selectID = "";
  for (auto &pair : object_dir) {
    const std::string key = pair.first;
    const std::string value = pair.second.original;
    const std::string display_text =
        pair.second.translate == pair.second.original
            ? pair.second.original
            : pair.second.translate + " [" + pair.second.original + "]";

    if (PassFilterNoCase(filter, display_text.c_str())) {
      bool is_selected = (selectID == key);
      if (ImGui::Selectable(display_text.c_str(), is_selected)) {
        selectID = key;

        char name[256] = {};
        char description[512] = {};
        sprintf(name, "%s", value.c_str());
        sprintf(description, "%s", display_text.c_str());
        CopyToClipboard(name, description);
      }
    }
  }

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
  ImGui::TextWrapped(GetLang()
                         .ReadString("Lists", "list_copy_hint",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      GetLang().ReadString("Particles", "part_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("##wplist");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##plist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  static int selectID = 0;
  for (int n = 0; n < IM_ARRAYSIZE(szParticleList); n++) {
    if (filter.PassFilter(szParticleList[n])) {
      bool is_selected = (selectID == n);
      if (ImGui::Selectable(szParticleList[n], is_selected)) {
        selectID = n;

        char name[256] = {};
        sprintf(name, "%s", szParticleList[selectID]);
        CopyToClipboard(name);
      }
    }
  }

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}
