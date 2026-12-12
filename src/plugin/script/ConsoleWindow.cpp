#include "ConsoleWindow.h"
#include "LuaHost.h"
#include "../menu/MenuCommon.h"
#include "../Settings.h"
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

int OnInput(ImGuiInputTextCallbackData *data) {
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
  ImGui::TextDisabled("%s", LuaHost::Running() ? LUA_RELEASE : "");
  ImGui::Separator();

  const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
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
                               ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory,
                               OnInput)) {
    const std::string line = input;
    if (line.find_first_not_of(" \t") != std::string::npos) {
      Remember(line);
      LuaHost::Submit(line, "console");
    }
    input[0] = '\0';
    // Enter takes the focus away from the field
    focusInput = true;
  }
  ImGui::End();
}

} // namespace ConsoleWindow
