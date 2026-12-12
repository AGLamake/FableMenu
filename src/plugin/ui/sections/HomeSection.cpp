#include "Sections.h"
#include "../FunctionRegistry.h"
#include "../Layout.h"
#include "../MenuState.h"
#include "../MovedWindow.h"
#include "../NewMenu.h"
#include "../Rows.h"
#include "../Strings.h"
#include "../../menu/MenuCommon.h"

namespace {

void Pinned(const std::string &) {
  // a copy, a row can unpin itself
  const std::vector<std::string> pins = NewMenu::Pins();
  bool drawn = false;
  for (const std::string &id : pins) {
    const MenuFunction *fn = FindFunction(id);
    MenuState::Place place;
    if (!fn || !MenuState::FindPlace(MenuLayout(), id, place) ||
        !MenuState::Shown(place.dev || (fn->flags & FnDev), DeveloperMode()))
      continue;
    DrawRow(*fn);
    drawn = true;
  }
  if (!drawn) {
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", NewMenuText("NewMenu", "no_pins").c_str());
    ImGui::PopTextWrapPos();
  }
  ImGui::Spacing();
  if (ImGui::Button(NewMenuText("NewMenu", "moved").c_str()))
    ToggleMovedWindow();
}

} // namespace

void RegisterHomeSection() { RegisterFunctions({FnBlock("~home", 0, Pinned)}); }
