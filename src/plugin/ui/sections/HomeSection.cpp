#include "Sections.h"
#include "../FunctionRegistry.h"
#include "../Layout.h"
#include "../MenuState.h"
#include "../Changes.h"
#include "../MovedWindow.h"
#include "../NewMenu.h"
#include "../Rows.h"
#include "../Strings.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "../../script/ConsoleWindow.h"
#include "../../script/LuaHost.h"
#include "../../script/LuaScripts.h"
#include "../../script/ScriptFiles.h"
#include "../../menu/MenuCommon.h"

namespace {

const std::string &Own(const char *key) { return NewMenuText("NewMenu", key); }

void Heading(const std::string &text) {
  ImGui::PushFont(HeadingFont());
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopFont();
}

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

void BlockEnd() {
  ImGui::Spacing();
  ThinLine();
  ImGui::Spacing();
}

// its place in the menu is open to the player
bool Listed(const MenuFunction &fn) {
  MenuState::Place place;
  return MenuState::FindPlace(MenuLayout(), fn.id, place) &&
         MenuState::Shown(place.dev || (fn.flags & FnDev), DeveloperMode());
}

bool Usable(const MenuFunction &fn) {
  return IsAvailable(fn.flags, InGame(), DeveloperMode()) && (!fn.ready || fn.ready());
}

bool Among(const std::string &id, std::initializer_list<const char *> ids) {
  for (const char *each : ids)
    if (id == each)
      return true;
  return false;
}

// what the game itself has turned on
bool OnByDefault(const std::string &id) {
  return Among(id, {"canweapon", "canwill", "grav", "coll", "physon", "vguards", "hud", "decay", "qreg",
                    "parton", "updai", "updobj"});
}

// a setting of the menu or of the game, not something done to the game
bool Setting(const std::string &id) {
  return Among(id, {"remember", "showcrash", "dev", "islow", "iwin", "inative", "ilog", "minvx", "minvy", "mabs",
                    "lauto", "bfollow", "gsnap", "qcore", "qopt", "qscr", "qloc", "givemodel", "cadv", "cmodel",
                    "cfollow", "aloop", "aphys", "amove", "alook", "alast", "await", "reinit", "destroydrop",
                    "hion", "teen", "buildwin", "campos", "lon", "minimap"});
}

// the toggles that are not as in the usual game, each can be put back
void Changed() {
  std::vector<const MenuFunction *> changed;
  for (const MenuFunction *fn : AllFunctions())
    if (fn->kind == FnKind::Toggle && !Setting(fn->id) && Usable(*fn) &&
        fn->getBool() != OnByDefault(fn->id) && Listed(*fn))
      changed.push_back(fn);

  Heading(Own(changed.empty() ? "home_usual" : "home_changed"));
  if (changed.empty()) {
    Note(Own("home_usual_note"));
    return;
  }
  bool first = true;
  const auto chip = [&first](const std::string &label) {
    if (!first)
      FlowNext(ButtonWidth(label.c_str(), ButtonLook::Plain));
    first = false;
    // brighter than a filter that is off
    return Chip(label.c_str(), false, ThemeColor::text);
  };
  for (const MenuFunction *fn : changed) {
    const bool usual = OnByDefault(fn->id);
    ImGui::PushID(fn->id.c_str());
    if (chip(NewMenuText("Functions", fn->id) + (usual ? Own("home_off") : std::string()) + "  \xC3\x97"))
      fn->setBool(usual);
    ImGui::PopID();
  }
  if (changed.size() > 1 && chip(Own("home_revert")))
    for (const MenuFunction *fn : changed)
      fn->setBool(OnByDefault(fn->id));
}

void Pinned() {
  Heading(Own("home_pinned"));
  // a copy, a row can unpin itself
  const std::vector<std::string> pins = NewMenu::Pins();
  std::vector<const MenuFunction *> tiles, rows;
  for (const std::string &id : pins) {
    const MenuFunction *fn = FindFunction(id);
    if (fn && Listed(*fn))
      (fn->kind == FnKind::Toggle || fn->kind == FnKind::Button ? tiles : rows).push_back(fn);
  }
  // toggles and buttons as cards, two on a line
  const float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
  for (size_t i = 0; i < tiles.size(); i++) {
    if (i % 2)
      ImGui::SameLine();
    ImGui::SetNextItemWidth(width);
    DrawRow(*tiles[i], RowLook::Tile);
  }
  for (const MenuFunction *fn : rows)
    DrawRow(*fn);
  Note(Own(tiles.empty() && rows.empty() ? "no_pins" : "pins_note"));
}

// the last ones used, a chip opens the page of its function; the pinned ones are
// on this page already
void Recent() {
  std::vector<const MenuFunction *> used;
  for (const std::string &id : NewMenu::Recent()) {
    const MenuFunction *fn = FindFunction(id);
    if (fn && Listed(*fn) && !NewMenu::IsPinned(id) && used.size() < 6)
      used.push_back(fn);
  }
  if (used.empty())
    return;
  BlockEnd();
  Heading(Own("home_recent"));
  for (size_t i = 0; i < used.size(); i++) {
    const std::string &name = NewMenuText("Functions", used[i]->id);
    if (i)
      FlowNext(ButtonWidth(name.c_str(), ButtonLook::Plain));
    ImGui::PushID(used[i]->id.c_str());
    if (Chip(name.c_str(), false, ThemeColor::text))
      NewMenu::GoTo(used[i]->id);
    ImGui::PopID();
  }
}

struct Script {
  // the note is the comment of the first line
  std::string name, note;
};

// a button for each of the player's scripts, lit while it runs
void Scripts() {
  static std::vector<Script> scripts;
  static double scanned = -1;
  if (scanned < 0 || ImGui::GetTime() - scanned > 1.0) {
    scanned = ImGui::GetTime();
    scripts.clear();
    const std::string dir = LuaHost::ScriptsDir();
    for (const std::string &name : LuaScripts::List(dir)) {
      if (name == "autoexec")
        continue;
      std::string text;
      bool crlf = false;
      ScriptFiles::Read(dir, name, text, crlf);
      scripts.push_back({name, ScriptFiles::Title(text)});
    }
  }
  if (scripts.empty())
    return;
  BlockEnd();
  Heading(Own("home_scripts"));
  const std::vector<std::string> running = LuaHost::RunningLabels();
  for (size_t i = 0; i < scripts.size(); i++) {
    const Script &script = scripts[i];
    const bool active = std::find(running.begin(), running.end(), script.name) != running.end();
    const std::string name = script.name + (active ? "  \xC3\x97" : "");
    const ButtonLook look = active ? ButtonLook::Active : ButtonLook::Small;
    const float room = ImGui::GetContentRegionAvail().x;
    if (i)
      FlowNext(NamedButtonWidth(name, script.note, room));
    ImGui::PushID(script.name.c_str());
    if (NamedButton("script", name, script.note, look, room)) {
      if (active) {
        LuaHost::StopScript(script.name);
      } else {
        ConsoleWindow::SetOpen(true);
        LuaHost::RunScript(script.name);
      }
    }
    ImGui::PopID();
  }
}

std::vector<const MenuFunction *> Found(std::initializer_list<const char *> ids) {
  std::vector<const MenuFunction *> found;
  for (const char *id : ids) {
    const MenuFunction *fn = FindFunction(id);
    if (fn && Listed(*fn))
      found.push_back(fn);
  }
  return found;
}

void Quick() {
  Heading(Own("home_quick"));
  DrawButtons(Found({"save", "gather", "vcrimes", "tpcam"}), RowLook::Control);

  const std::vector<const MenuFunction *> hours = Found({"tmor", "tnoon", "teve", "tmid"});
  float width = 0.0f;
  for (const MenuFunction *fn : hours)
    width += ButtonWidth(NewMenuText("Functions", fn->id).c_str(), ButtonLook::Small) + ImGui::GetStyle().ItemSpacing.x;
  const float left = ImGui::GetCursorPosX(), room = ImGui::GetContentRegionAvail().x;
  const float line = ImGui::GetCursorPosY();
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(Own("home_time").c_str());
  ImGui::SameLine();
  ImGui::SetCursorPos({(std::max)(ImGui::GetCursorPosX(), left + room - width + ImGui::GetStyle().ItemSpacing.x),
                       line + (ImGui::GetFrameHeight() - ImGui::GetTextLineHeight() - 6.0f) / 2});
  DrawButtons(hours, RowLook::Small);
}

void Home(const std::string &) {
  Changed();
  BlockEnd();
  Pinned();
  Recent();
  if (DeveloperMode())
    Scripts();
  BlockEnd();
  Quick();
  ImGui::Spacing();
  if (MenuButton(Own("moved").c_str()))
    ToggleMovedWindow();
  ImGui::SameLine();
  if (MenuButton(Own("changes").c_str()))
    ToggleChangesWindow();
}

} // namespace

void RegisterHomeSection() { RegisterFunctions({FnBlock("~home", 0, Home)}); }
