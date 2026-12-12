#include "ConsoleWindow.h"
#include "LuaHelp.h"
#include "LuaHost.h"
#include "LuaScripts.h"
#include "../menu/MenuCommon.h"
#include "../Settings.h"
#include <algorithm>
#include <atomic>

namespace ConsoleWindow {

namespace {

std::atomic<bool> open(false);
char input[1024] = {};
std::vector<std::string> history;
// -1 while typing a new line
int historyAt = -1;
bool focusInput = false;
size_t shownLines = 0;
bool showScripts = false;
std::vector<std::string> scripts;
// when the folder was read last
double scanned = -1;
// variants of the last Tab, shown while the line stays as it was left
std::string hints;
std::string hintsFor;

ImVec4 Color(LuaHost::LineKind kind) {
  switch (kind) {
  case LuaHost::LineKind::Error:
    return {1.0f, 0.42f, 0.42f, 1.0f};
  case LuaHost::LineKind::Input:
    return {0.62f, 0.62f, 0.62f, 1.0f};
  case LuaHost::LineKind::Info:
    return {0.95f, 0.82f, 0.45f, 1.0f};
  default:
    return ImGui::GetStyleColorVec4(ImGuiCol_Text);
  }
}

void DrawScripts() {
  if (ImGui::GetTime() - scanned > 1.0 || scanned < 0) {
    scripts = LuaScripts::List(LuaHost::ScriptsDir());
    scanned = ImGui::GetTime();
  }
  const float height = ImGui::GetFrameHeightWithSpacing() * 6;
  ImGui::BeginChild("##scripts", {0, height}, true);
  if (scripts.empty())
    ImGui::TextDisabled("%s", GetLang()
                                  .ReadString("Console", "con_no_scripts", "No scripts in FableMenu\\scripts")
                                  .c_str());
  const std::vector<std::string> running = LuaHost::RunningLabels();
  const std::string &run = GetLang().ReadString("Console", "con_run", "Run");
  const std::string &stop = GetLang().ReadString("Console", "con_stop", "Stop");
  for (const std::string &name : scripts) {
    ImGui::PushID(name.c_str());
    const bool active = std::find(running.begin(), running.end(), name) != running.end();
    if (ImGui::SmallButton(run.c_str()))
      LuaHost::RunScript(name);
    ImGui::SameLine();
    ImGui::BeginDisabled(!active);
    if (ImGui::SmallButton(stop.c_str()))
      LuaHost::StopScript(name);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (active)
      ImGui::TextColored(Color(LuaHost::LineKind::Info), "%s  %s", name.c_str(),
                         GetLang().ReadString("Console", "con_running", "running").c_str());
    else
      ImGui::TextUnformatted(name.c_str());
    ImGui::PopID();
  }
  ImGui::EndChild();
}

// variants that fit on the hint line
const size_t maxHints = 16;

void CompleteWord(ImGuiInputTextCallbackData *data) {
  const size_t start = LuaHelp::WordStart(data->Buf, data->CursorPos);
  const std::string word(data->Buf + start, data->CursorPos - start);
  const LuaHelp::Completion completion = LuaHelp::Complete(LuaHost::Names(), word);
  if (completion.word != word) {
    data->DeleteChars((int)start, (int)word.size());
    data->InsertChars((int)start, completion.word.c_str());
  }
  hints.clear();
  for (size_t i = 0; i < completion.options.size() && i < maxHints; i++)
    hints += (i ? "  " : "Tab: ") + completion.options[i];
  if (completion.options.size() > maxHints)
    hints += "  ...";
  hintsFor = data->Buf;
}

int OnInput(ImGuiInputTextCallbackData *data) {
  if (data->EventFlag == ImGuiInputTextFlags_CallbackCompletion) {
    CompleteWord(data);
    return 0;
  }
  if (data->EventFlag != ImGuiInputTextFlags_CallbackHistory || history.empty())
    return 0;
  const int last = (int)history.size() - 1;
  if (data->EventKey == ImGuiKey_UpArrow)
    historyAt = historyAt < 0 ? last : (historyAt > 0 ? historyAt - 1 : 0);
  else if (data->EventKey == ImGuiKey_DownArrow)
    historyAt = historyAt < 0 || historyAt >= last ? -1 : historyAt + 1;
  data->DeleteChars(0, data->BufTextLen);
  if (historyAt >= 0)
    data->InsertChars(0, history[historyAt].c_str());
  return 0;
}

void Remember(const std::string &line) {
  if (history.empty() || history.back() != line)
    history.push_back(line);
  const size_t limit = (size_t)SettingsMgr->iConsoleHistory;
  if (history.size() > limit)
    history.erase(history.begin(), history.end() - limit);
  historyAt = -1;
}

} // namespace

bool IsOpen() { return open; }

void SetOpen(bool value) {
  open = value;
  if (value)
    focusInput = true;
}

void Toggle(bool menuOpen) { SetOpen(!(open && menuOpen)); }

void Draw() {
  if (!open || !SettingsMgr->bDeveloperMode)
    return;
  ImGui::SetNextWindowSize({620, 360}, ImGuiCond_FirstUseEver);
  bool visible = true;
  const std::string title = GetLang().ReadString("Console", "con_title", "Lua console") + "###LuaConsole";
  if (!ImGui::Begin(title.c_str(), &visible)) {
    ImGui::End();
    open = visible;
    return;
  }
  open = visible;

  if (ImGui::Button(GetLang().ReadString("Console", "con_clear", "Clear").c_str()))
    LuaHost::ClearLines();
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("Console", "con_scripts", "Scripts").c_str())) {
    showScripts = !showScripts;
    scanned = -1;
  }
  ImGui::SameLine();
  ImGui::TextDisabled("%s", LuaHost::Running() ? LUA_RELEASE : "");
  if (showScripts)
    DrawScripts();
  ImGui::Separator();

  const bool hinted = !hints.empty() && hintsFor == input;
  const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y +
                       (hinted ? ImGui::GetTextLineHeightWithSpacing() : 0.0f);
  ImGui::BeginChild("##output", {0, -footer}, false, ImGuiWindowFlags_HorizontalScrollbar);
  const std::vector<LuaHost::Line> lines = LuaHost::Lines();
  // stay at the bottom unless the reader scrolled up
  const bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;
  ImGui::PushTextWrapPos(0.0f);
  for (const LuaHost::Line &line : lines) {
    ImGui::PushStyleColor(ImGuiCol_Text, Color(line.kind));
    ImGui::TextUnformatted(line.text.c_str());
    ImGui::PopStyleColor();
  }
  ImGui::PopTextWrapPos();
  if (lines.size() != shownLines && atBottom)
    ImGui::SetScrollHereY(1.0f);
  shownLines = lines.size();
  ImGui::EndChild();
  ImGui::Separator();

  if (focusInput) {
    ImGui::SetKeyboardFocusHere();
    focusInput = false;
  }
  ImGui::SetNextItemWidth(-1.0f);
  if (ImGui::InputTextWithHint("##input", GetLang().ReadString("Console", "con_input", "Lua code, Enter runs it").c_str(),
                               input, IM_ARRAYSIZE(input),
                               ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory |
                                   ImGuiInputTextFlags_CallbackCompletion,
                               OnInput)) {
    const std::string line = input;
    if (line.find_first_not_of(" \t") != std::string::npos) {
      Remember(line);
      LuaHost::Submit(line, "console");
    }
    input[0] = '\0';
    // Enter takes the focus away from the field
    focusInput = true;
    hints.clear();
  }
  if (hinted)
    ImGui::TextDisabled("%s", hints.c_str());
  ImGui::End();
}

} // namespace ConsoleWindow
