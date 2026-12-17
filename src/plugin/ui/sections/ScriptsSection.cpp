#include "Sections.h"
#include "../Widgets.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Theme.h"
#include "../../script/ConsoleWindow.h"
#include "../../script/LuaHelp.h"
#include "../../script/LuaHost.h"
#include "../../script/LuaScripts.h"
#include "../../script/ScriptEditor.h"
#include "../../script/ScriptFiles.h"
#include <algorithm>
#include <shellapi.h>

// The scripts of the console: the player's files, keys, events and the reference

namespace {

const unsigned flags = FnDev | FnPinnable;

const std::string &Own(const char *key) { return NewMenuText("NewMenu", key); }

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

float ButtonWidth(const std::string &label) {
  return ButtonWidth(label.c_str(), ButtonLook::Plain);
}

// on the same line, the next buttons of this width end at the right edge
void Right(float width) {
  ImGui::SameLine();
  const float at = ImGui::GetCursorPosX();
  ImGui::SetCursorPosX((std::max)(at, at + ImGui::GetContentRegionAvail().x - width));
}

// a line for the script: into the file being edited, or else into the console
void Put(const std::string &code) {
  if (!ScriptEditor::Insert(code))
    ConsoleWindow::Insert(code);
}

std::string folderNote;

void OpenFolder() {
  const std::string dir = LuaHost::ScriptsDir();
  const int length = MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, nullptr, 0);
  if (length <= 1)
    return;
  std::wstring wide(length - 1, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, &wide[0], length);
  CreateDirectoryW(wide.c_str(), nullptr);
  // a full screen game is minimized by the window; the menu survives the device reset it brings
  if ((INT_PTR)ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32) {
    folderNote.clear();
    return;
  }
  ImGui::SetClipboardText(dir.c_str());
  folderNote = Own("scripts_copied") + " " + dir;
}

void FolderNote(const std::string &) {
  if (!folderNote.empty())
    Note(folderNote);
}

struct Script {
  // the note is the comment of the first line
  std::string name, note;
};

void Mine(const std::string &) {
  static std::vector<Script> scripts;
  static double scanned = -1;
  const std::string dir = LuaHost::ScriptsDir();
  if (scanned < 0 || ImGui::GetTime() - scanned > 1.0) {
    scanned = ImGui::GetTime();
    scripts.clear();
    for (const std::string &name : LuaScripts::List(dir)) {
      std::string text;
      bool crlf = false;
      ScriptFiles::Read(dir, name, text, crlf);
      scripts.push_back({name, ScriptFiles::Title(text)});
    }
  }
  if (scripts.empty()) {
    Note(GetLang().ReadString("Console", "con_no_scripts", "No scripts in FableMenu\\scripts"));
    return;
  }

  const std::vector<std::string> running = LuaHost::RunningLabels();
  const std::string &edit = Own("script_edit");
  const std::string &remove = Own("script_delete");
  const float spacing = ImGui::GetStyle().ItemSpacing.x;
  for (const Script &script : scripts) {
    ImGui::PushID(script.name.c_str());
    const bool active = std::find(running.begin(), running.end(), script.name) != running.end();
    const std::string &run = Own(active ? "script_stop" : "script_run");
    const float buttons = ButtonWidth(remove) + ButtonWidth(edit) + ButtonWidth(run) + spacing * 2;

    const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(left + width - buttons - spacing);
    ImGui::TextUnformatted(script.name.c_str());
    // the first line of the file, as much as the row has room for
    const float room = width - buttons - spacing * 2 - ImGui::GetItemRectSize().x;
    if (!script.note.empty() && room > ImGui::GetFontSize() * 2) {
      ImGui::SameLine();
      ImGui::TextDisabled("%s", FitText(script.note, room).c_str());
    }
    std::string below;
    if (ScriptEditor::Unsaved(script.name))
      below = Own("script_unsaved");
    if (active)
      below += (below.empty() ? "" : ", ") + GetLang().ReadString("Console", "con_running", "running");
    if (!below.empty())
      ImGui::TextDisabled("%s", below.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();

    Right(buttons);
    const std::string id = "del_" + script.name;
    if (MenuButton(remove.c_str()))
      AskConfirm(id);
    ImGui::SameLine();
    if (MenuButton(edit.c_str()))
      ScriptEditor::Open(script.name);
    ImGui::SameLine();
    if (MenuButton(run.c_str())) {
      if (active) {
        LuaHost::StopScript(script.name);
      } else {
        ConsoleWindow::SetOpen(true);
        LuaHost::RunScript(script.name);
      }
    }
    DrawConfirm(id.c_str(), Own("script_delete_warning").c_str(), [name = script.name] {
      ScriptEditor::Delete(name);
      scanned = -1;
    });
    ImGui::PopID();
  }
  Note(Own("scripts_help"));
}

void EditAutoexec() {
  const std::string dir = LuaHost::ScriptsDir();
  if (!LuaScripts::Exists(dir, "autoexec"))
    ScriptFiles::Write(dir, "autoexec", "-- " + Own("scripts_autoexec") + "\n", true);
  ScriptEditor::Open("autoexec");
}

void Keys(const std::string &) {
  Note(Own("keys_scripts_help"));
  const auto binds = LuaHost::BoundKeys();
  if (binds.empty())
    Note(GetLang().ReadString("Console", "con_no_binds", "no binds"));
  const std::string &remove = Own("script_unbind");
  for (const auto &bound : binds) {
    ImGui::PushID(bound.first.c_str());
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(AccentColor(), "%s", bound.first.c_str());
    ImGui::SameLine(ImGui::GetFontSize() * 7.0f);
    ImGui::TextUnformatted(bound.second.c_str());
    Right(ButtonWidth(remove));
    if (MenuButton(remove.c_str()))
      LuaHost::Submit("unbind([==[" + bound.first + "]==])", "menu");
    ImGui::PopID();
  }
  ImGui::Spacing();
  if (MenuButton(Own("script_bind").c_str()))
    Put("bind(\"F9\", \"print('F9')\")");
  ImGui::SameLine();
  if (MenuButton(Own("script_autoexec").c_str()))
    EditAutoexec();
}

void Events(const std::string &) {
  static const char *const events[] = {"load", "region", "hour", "hero_death", "quest", "combat",
                                       "hit",  "use",    "death", "pickup",    "xp"};
  Note(Own("events_help"));
  const std::string &listen = Own("script_listen");
  for (const char *event : events) {
    ImGui::PushID(event);
    const std::string &text = Own((std::string("event_") + event).c_str());
    const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(left + width - ButtonWidth(listen) - ImGui::GetStyle().ItemSpacing.x);
    ImGui::TextUnformatted(text.c_str());
    const int count = LuaHost::Listeners(event);
    if (count)
      ImGui::TextColored(AccentColor(), "%s, %s: %d", event, Own("script_listeners").c_str(), count);
    else
      ImGui::TextDisabled("%s", event);
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();
    Right(ButtonWidth(listen));
    if (MenuButton(listen.c_str()))
      Put(std::string("on(\"") + event + "\", function(e) notify(\"" + event + "\") end)");
    ImGui::PopID();
  }
}

void Reference(const std::string &) {
  static SearchFilter filter;
  static const std::vector<LuaHelp::Info> entries = LuaHelp::Entries();
  ImGui::SetNextItemWidth(-FLT_MIN);
  filter.DrawHint("##find", Own("script_find").c_str());
  bool any = false;
  for (const LuaHelp::Info &entry : entries) {
    const std::string name = entry.name + entry.args;
    const std::string text = LuaHost::HelpText(entry);
    if (!filter.Pass(ToLowerUTF8((name + " " + text).c_str())))
      continue;
    any = true;
    ImGui::PushID(entry.name.c_str());
    if (ImGui::Selectable(name.c_str()))
      Put(entry.name);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopID();
  }
  if (!any)
    Note(Own("nothing_found"));
}

} // namespace

void RegisterScriptsSection() {
  RegisterFunctions({
      FnButton("console", flags, [] { ConsoleWindow::Toggle(true); }),
      FnButton("scriptnew", flags, [] { ScriptEditor::New(); }),
      When([] { return !LuaHost::RunningLabels().empty(); },
           FnButton("scriptstop", flags,
                    [] {
                      for (const std::string &name : LuaHost::RunningLabels())
                        LuaHost::StopScript(name);
                    })),
      FnButton("scriptfolder", flags, OpenFolder),
      FnBlock("~foldernote", FnDev, FolderNote),
      FnBlock("~scripts", FnDev, Mine),
      FnBlock("~luakeys", FnDev, Keys),
      FnBlock("~luaevents", FnDev, Events),
      FnBlock("~luahelp", FnDev, Reference),
  });
}
