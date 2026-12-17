#include "ConsoleWindow.h"
#include "LuaHelp.h"
#include "LuaHost.h"
#include "LuaScripts.h"
#include "../menu/MenuCommon.h"
#include "../Settings.h"
#include "../../gui/imgui/imgui_internal.h"
#include <algorithm>
#include <atomic>
#include <cfloat>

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

// A place in the output: a line and a byte offset in its text, always on a character
struct Spot {
  int line = -1;
  int at = 0;
  bool operator==(const Spot &other) const { return line == other.line && at == other.at; }
  bool operator<(const Spot &other) const { return line < other.line || (line == other.line && at < other.at); }
};
// where the mouse went down and where it is now
Spot anchor, cursor;
bool selecting = false;

std::string FormatLine(const LuaHost::Line &line) {
  std::string text = "[" + line.time + "] ";
  if (!line.source.empty())
    text += "[" + line.source + "] ";
  return text + line.text;
}

bool HasSelection() { return anchor.line >= 0 && !(anchor == cursor); }

void ClearSelection() {
  anchor = cursor = Spot();
  selecting = false;
}

// the selection, or everything when there is none or all is set
std::string CopyText(const std::vector<LuaHost::Line> &lines, bool all) {
  Spot from{0, 0}, to{(int)lines.size() - 1, 0};
  if (to.line >= 0)
    to.at = (int)FormatLine(lines[to.line]).size();
  if (!all && HasSelection()) {
    from = (std::min)(anchor, cursor);
    to = (std::max)(anchor, cursor);
  }
  std::string text;
  for (int i = from.line; i <= to.line && i < (int)lines.size(); i++) {
    const std::string line = FormatLine(lines[i]);
    const size_t begin = i == from.line ? from.at : 0;
    const size_t end = i == to.line ? to.at : line.size();
    text += line.substr(begin, end - begin) + "\n";
  }
  return text;
}

// width of a part of a line
float WidthOf(const char *begin, const char *end) {
  return ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, 0.0f, begin, end).x;
}

// the byte offset in text[from, to) the x is nearest to
int NearestChar(const char *text, int from, int to, float x) {
  int at = from;
  float left = 0;
  while (at < to) {
    int length = 1;
    while (at + length < to && (text[at + length] & 0xC0) == 0x80)
      length++;
    const float right = WidthOf(text + from, text + at + length);
    if (x < (left + right) * 0.5f)
      break;
    left = right;
    at += length;
  }
  return at;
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

void Insert(const std::string &line) {
  strncpy_s(input, line.c_str(), _TRUNCATE);
  hints.clear();
  SetOpen(true);
}

void Toggle(bool menuOpen) { SetOpen(!(open && menuOpen)); }

void DrawScripts(float height) {
  if (ImGui::GetTime() - scanned > 1.0 || scanned < 0) {
    scripts = LuaScripts::List(LuaHost::ScriptsDir());
    scanned = ImGui::GetTime();
  }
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
  if (ImGui::GetCurrentContext()->MovingWindow == ImGui::GetCurrentWindow())
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);

  if (ImGui::Button(GetLang().ReadString("Console", "con_clear", "Clear").c_str())) {
    LuaHost::ClearLines();
    ClearSelection();
  }
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("Console", "con_copy", "Copy").c_str()))
    ImGui::SetClipboardText(CopyText(LuaHost::Lines(), false).c_str());
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("Console", "con_scripts", "Scripts").c_str())) {
    showScripts = !showScripts;
    scanned = -1;
  }
  ImGui::SameLine();
  ImGui::TextDisabled("%s", LuaHost::Running() ? LUA_RELEASE : "");
  if (showScripts)
    DrawScripts(ImGui::GetFrameHeightWithSpacing() * 6);
  ImGui::Separator();

  const bool hinted = !hints.empty() && hintsFor == input;
  const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y +
                       (hinted ? ImGui::GetTextLineHeightWithSpacing() : 0.0f);
  ImGui::BeginChild("##output", {0, -footer}, false, ImGuiWindowFlags_HorizontalScrollbar);
  const std::vector<LuaHost::Line> lines = LuaHost::Lines();
  // stay at the bottom unless the reader scrolled up
  const bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;
  if (anchor.line >= (int)lines.size() || cursor.line >= (int)lines.size())
    ClearSelection();
  const bool windowHovered = ImGui::IsWindowHovered();
  const bool clicked = windowHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
    selecting = false;
  const ImVec2 mouse = ImGui::GetMousePos();
  const Spot from = (std::min)(anchor, cursor), to = (std::max)(anchor, cursor);
  const bool shown = HasSelection();
  // the text is wrapped here, not by the widget: the mouse has to find characters
  const float wrapWidth = (std::max)(ImGui::GetContentRegionAvail().x, 50.0f);
  const float step = ImGui::GetTextLineHeight();
  const float size = ImGui::GetFontSize();
  ImFont *font = ImGui::GetFont();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  Spot hit;
  // a gap between the lines would let a drag move the window
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {ImGui::GetStyle().ItemSpacing.x, 0.0f});
  for (int i = 0; i < (int)lines.size(); i++) {
    const std::string text = FormatLine(lines[i]);
    const char *begin = text.c_str(), *end = begin + text.size();
    std::vector<std::pair<int, int>> parts;
    for (const char *at = begin; at < end || at == begin;) {
      const char *stop = font->CalcWordWrapPositionA(1.0f, at, end, wrapWidth);
      if (stop <= at && at < end)
        stop = at + 1;
      parts.push_back({(int)(at - begin), (int)(stop - begin)});
      if (stop >= end)
        break;
      // the space at the wrap is left on the line it ended
      at = stop;
    }
    // a button, so that a drag over the text does not move the window
    ImGui::PushID(i);
    ImGui::InvisibleButton("##line", {wrapWidth, step * parts.size()});
    ImGui::PopID();
    const ImVec2 top = ImGui::GetItemRectMin();
    const ImU32 color = ImGui::GetColorU32(Color(lines[i].kind));
    for (size_t row = 0; row < parts.size(); row++) {
      const float y = top.y + step * row;
      const int first = parts[row].first, last = parts[row].second;
      if (shown && i >= from.line && i <= to.line) {
        const int low = i == from.line ? (std::max)(from.at, first) : first;
        const int high = i == to.line ? (std::min)(to.at, last) : last;
        if (low < high) {
          const float x0 = WidthOf(begin + first, begin + low), x1 = WidthOf(begin + first, begin + high);
          draw->AddRectFilled({top.x + x0, y}, {top.x + x1, y + step}, ImGui::GetColorU32(ImGuiCol_TextSelectedBg));
        }
      }
      draw->AddText(font, size, {top.x, y}, color, begin + first, begin + last);
      if (mouse.y >= y && mouse.y < y + step)
        hit = {i, NearestChar(begin, first, last, mouse.x - top.x)};
    }
  }
  // the empty place under the lines takes the mouse too
  if (ImGui::GetContentRegionAvail().y > 1.0f)
    ImGui::InvisibleButton("##rest", {wrapWidth, ImGui::GetContentRegionAvail().y});
  ImGui::PopStyleVar();
  // the text cursor over the output, except on its scrollbar
  if (windowHovered || selecting) {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    const bool onBar = g.HoveredWindow && (g.HoveredId == ImGui::GetWindowScrollbarID(g.HoveredWindow, ImGuiAxis_Y) ||
                                           g.HoveredId == ImGui::GetWindowScrollbarID(g.HoveredWindow, ImGuiAxis_X));
    if (!onBar)
      ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
  }
  // outside of the lines: the start or the end of the output
  if (!lines.empty() && hit.line < 0 && (clicked || selecting)) {
    const ImVec2 first = ImGui::GetCursorStartPos();
    const float limit = ImGui::GetWindowPos().y + first.y - ImGui::GetScrollY();
    hit = mouse.y < limit ? Spot{0, 0}
                          : Spot{(int)lines.size() - 1, (int)FormatLine(lines.back()).size()};
  }
  if (clicked && hit.line >= 0) {
    if (!ImGui::GetIO().KeyShift || anchor.line < 0)
      anchor = hit;
    cursor = hit;
    selecting = true;
  } else if (selecting && hit.line >= 0) {
    cursor = hit;
  }
  // a click on nothing drops the selection
  if (clicked && hit.line < 0)
    ClearSelection();
  // dragging past the edge scrolls
  if (selecting) {
    const float edge = ImGui::GetWindowPos().y;
    const float height = ImGui::GetWindowHeight();
    if (mouse.y < edge)
      ImGui::SetScrollY(ImGui::GetScrollY() - 8.0f);
    else if (mouse.y > edge + height)
      ImGui::SetScrollY(ImGui::GetScrollY() + 8.0f);
  }
  if (ImGui::IsWindowFocused() && ImGui::GetIO().KeyCtrl) {
    if (ImGui::IsKeyPressed(ImGuiKey_A, false) && !lines.empty()) {
      anchor = {0, 0};
      cursor = {(int)lines.size() - 1, (int)FormatLine(lines.back()).size()};
    }
    if (ImGui::IsKeyPressed(ImGuiKey_C, false) && HasSelection())
      ImGui::SetClipboardText(CopyText(lines, false).c_str());
  }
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
