#include "MovedWindow.h"
#include "FunctionRegistry.h"
#include "Layout.h"
#include "MenuState.h"
#include "MovedTable.h"
#include "Strings.h"
#include "../menu/MenuCommon.h"

namespace {

bool shown = false;
SearchFilter filter;

// Section and tab of the new menu
std::string NewPlace(const MenuState::Place &place) {
  const LayoutSpec::Section &section = MenuLayout()[place.section];
  std::string path = NewMenuText("NewMenu", "sec_" + section.id);
  const std::string &tab = section.tabs[place.tab].title;
  if (!tab.empty())
    path += " \xE2\x80\xBA " + NewMenuText("NewMenu", tab);
  return path;
}

} // namespace

void ToggleMovedWindow() { shown = !shown; }

bool DrawMovedWindow(bool developer, std::string &id) {
  if (!shown)
    return false;
  const float font = ImGui::GetFontSize();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowSize({(std::min)(font * 46.0f, screen.x * 0.9f), (std::min)(font * 34.0f, screen.y * 0.9f)},
                           ImGuiCond_Once);
  ImGui::SetNextWindowPos({screen.x * 0.5f, screen.y * 0.5f}, ImGuiCond_Once, {0.5f, 0.5f});
  if (!ImGui::Begin((NewMenuText("NewMenu", "moved") + "###moved").c_str(), &shown, ImGuiWindowFlags_NoSavedSettings)) {
    ImGui::End();
    return false;
  }
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", NewMenuText("NewMenu", "moved_intro").c_str());
  ImGui::PopTextWrapPos();
  filter.DrawHint("##filter", NewMenuText("NewMenu", "moved_filter").c_str());

  bool chosen = false;
  if (ImGui::BeginTable("##moved", 3,
                        ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY)) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(NewMenuText("NewMenu", "moved_function").c_str());
    ImGui::TableSetupColumn(NewMenuText("NewMenu", "moved_was").c_str());
    ImGui::TableSetupColumn(NewMenuText("NewMenu", "moved_now").c_str());
    ImGui::TableHeadersRow();
    for (int i = 0; i < movedFunctionCount; i++) {
      const MovedFunction &moved = movedFunctions[i];
      MenuState::Place place;
      const MenuFunction *fn = FindFunction(moved.id);
      if (!MenuState::FindPlace(MenuLayout(), moved.id, place) ||
          !MenuState::Shown(place.dev || (fn && (fn->flags & FnDev)), developer))
        continue;
      const std::string &name = NewMenuText("Functions", moved.id);
      const std::string &old = NewMenuText("Functions", std::string(moved.id) + "_old");
      const std::string &was = NewMenuText("NewMenu", moved.place);
      const std::string now = NewPlace(place);
      if (!filter.Pass(ToLowerUTF8((name + " " + old + " " + was + " " + now).c_str())))
        continue;

      ImGui::PushID(i);
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextWrapped("%s", name.c_str());
      // the name it had, if it was another one
      if (!old.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", old.c_str());
        ImGui::PopTextWrapPos();
      }
      ImGui::TableNextColumn();
      ImGui::TextWrapped("%s", was.c_str());
      ImGui::TableNextColumn();
      if (ImGui::Selectable(now.c_str())) {
        id = moved.id;
        chosen = true;
        shown = false;
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  ImGui::End();
  return chosen;
}
