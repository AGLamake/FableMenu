#include "ScriptEditor.h"
#include "ConsoleWindow.h"
#include "LuaErrorText.h"
#include "LuaHelp.h"
#include "LuaHighlight.h"
#include "LuaHost.h"
#include "ScriptFiles.h"
#include "../menu/MenuCommon.h"
#include "../menu/SearchList.h"
#include "../../utils/ModPaths.h"
#include "../Settings.h"
#include "../ui/NewMenu.h"
#include "../ui/Strings.h"
#include "../../gui/imgui/imgui_internal.h"
#include <algorithm>
#include <vector>

namespace ScriptEditor {

namespace {

struct Doc {
  // stays when the file is renamed
  int id = 0;
  // a file read anew gets a new field, the old one would write its text back
  int revision = 0;
  std::string name, text, saved;
  bool crlf = false;
  char rename[128] = {};
  // of the syntax or of the last run
  int errorLine = 0;
  std::string error;
  bool runError = false;
  double editedAt = -1;
  int cursor = 0;
  // the cursor moved, scroll to it
  bool follow = false;
  // the line to select, 0 for none
  int jump = 0;
  // when the cursor last moved, for the blinking
  double cursorAt = 0;
  // the colors of the text as it was when they were found
  std::string colored;
  std::vector<LuaHighlight::Span> spans;
  std::vector<size_t> lineStarts;
  // an example of the menu, and one that differs from the one that came with it
  bool example = false;
  bool changed = false;
};

std::vector<Doc> docs;
int current = 0;
int lastId = 0;
bool open = false;
// the tab of the current file is to be picked
bool pick = false;
bool focusText = false;
// the reference at the side of the code
bool reference = false;
std::string pending;
// the question on screen: closing or deleting the current file
enum class Ask { None, Close, Delete, Restore };
Ask ask = Ask::None;
std::string status;
// lines of the console before the last run
unsigned runFrom = 0;
double scanned = -1;

const std::string &Text(const char *key) { return NewMenuText("NewMenu", key); }

Doc *Current() {
  for (Doc &doc : docs)
    if (doc.id == current)
      return &doc;
  return nullptr;
}

Doc *Find(const std::string &name) {
  for (Doc &doc : docs)
    if (doc.name == name)
      return &doc;
  return nullptr;
}

bool Dirty(const Doc &doc) { return doc.text != doc.saved; }

bool Running(const std::string &name) {
  const std::vector<std::string> labels = LuaHost::RunningLabels();
  return std::find(labels.begin(), labels.end(), name) != labels.end();
}

void Close(int id) {
  for (size_t i = 0; i < docs.size(); i++) {
    if (docs[i].id != id)
      continue;
    docs.erase(docs.begin() + i);
    if (current == id) {
      current = docs.empty() ? 0 : docs[i ? i - 1 : 0].id;
      pick = true;
    }
    break;
  }
  ask = Ask::None;
  if (docs.empty())
    open = false;
  pending.clear();
}

LuaErrorText::Texts ErrorTexts() {
  LuaErrorText::Texts texts;
  texts.close = Text("script_err_close");
  texts.unfinished = Text("script_err_unfinished");
  texts.unexpected = Text("script_err_unexpected");
  texts.noName = Text("script_err_no_name");
  texts.openString = Text("script_err_string");
  texts.syntax = Text("script_err_syntax");
  texts.expected = Text("script_err_expected");
  texts.callNil = Text("script_err_call");
  texts.arithmeticNil = Text("script_err_arithmetic");
  texts.indexNil = Text("script_err_index");
  texts.concatNil = Text("script_err_concat");
  texts.endOfFile = Text("script_err_eof");
  return texts;
}

// the original of an example that came with the menu, empty if there is none
bool Original(const std::string &name, std::string &text, bool &crlf) {
  return name.compare(0, 9, "examples/") == 0 &&
         ScriptFiles::Read(GetModDirUTF8() + "data\\scripts\\", name, text, crlf);
}

// whether the file is an example and whether it was changed, from the disk
void LookAtOriginal(Doc &doc) {
  std::string original;
  bool crlf = false;
  doc.example = Original(doc.name, original, crlf);
  doc.changed = doc.example && original != doc.saved;
}

void Check(Doc &doc) {
  lua_State *L = luaL_newstate();
  if (!L)
    return;
  std::string what;
  int line = 0;
  if (luaL_loadbufferx(L, doc.text.c_str(), doc.text.size(), ("@" + doc.name + ".lua").c_str(), "t") != LUA_OK)
    line = ScriptFiles::ErrorLine(lua_tostring(L, -1), doc.name, what);
  lua_close(L);
  if (line) {
    doc.errorLine = line;
    doc.error = LuaErrorText::Explain(what, ErrorTexts());
    doc.runError = false;
  } else if (!doc.runError) {
    doc.errorLine = 0;
  }
}

bool Save(Doc &doc) {
  if (!ScriptFiles::Write(LuaHost::ScriptsDir(), doc.name, doc.text, doc.crlf)) {
    status = Text("script_no_save");
    return false;
  }
  doc.saved = doc.text;
  status.clear();
  // the examples are compared again
  scanned = -1;
  return true;
}

void Run(Doc &doc) {
  if (Running(doc.name)) {
    LuaHost::StopScript(doc.name);
    return;
  }
  if (Dirty(doc) && !Save(doc))
    return;
  if (doc.runError)
    doc.errorLine = 0;
  doc.runError = false;
  runFrom = LuaHost::LineCount();
  ConsoleWindow::SetOpen(true);
  LuaHost::RunScript(doc.name);
}

// once in a while: files changed outside and errors of the running script
void Scan() {
  if (scanned >= 0 && ImGui::GetTime() - scanned < 0.5)
    return;
  scanned = ImGui::GetTime();
  const std::string dir = LuaHost::ScriptsDir();
  for (Doc &doc : docs) {
    std::string text;
    bool crlf = false;
    if (!Dirty(doc) && ScriptFiles::Read(dir, doc.name, text, crlf) && text != doc.saved) {
      doc.text = doc.saved = text;
      doc.crlf = crlf;
      doc.revision++;
      doc.editedAt = ImGui::GetTime();
    }
    LookAtOriginal(doc);
  }

  const unsigned count = LuaHost::LineCount();
  if (count == runFrom)
    return;
  const std::vector<LuaHost::Line> lines = LuaHost::Lines();
  const size_t fresh = (std::min)((size_t)(count - runFrom), lines.size());
  for (size_t i = lines.size() - fresh; i < lines.size(); i++) {
    if (lines[i].kind != LuaHost::LineKind::Error)
      continue;
    for (Doc &doc : docs) {
      const size_t at = lines[i].text.find(doc.name + ".lua:");
      std::string what;
      const int line = at == std::string::npos ? 0 : ScriptFiles::ErrorLine(lines[i].text.substr(at), doc.name, what);
      if (line) {
        doc.errorLine = line;
        doc.error = LuaErrorText::Explain(what, ErrorTexts());
        doc.runError = true;
      }
    }
  }
  runFrom = count;
}

// Tab finishes a name, or else indents
void Complete(ImGuiInputTextCallbackData *data) {
  const size_t start = LuaHelp::WordStart(data->Buf, data->CursorPos);
  const std::string word(data->Buf + start, data->CursorPos - start);
  if (!word.empty()) {
    const LuaHelp::Completion completion = LuaHelp::Complete(LuaHost::Names(), word);
    if (completion.word != word) {
      data->DeleteChars((int)start, (int)word.size());
      data->InsertChars((int)start, completion.word.c_str());
      return;
    }
  }
  data->InsertChars(data->CursorPos, "  ");
}

int LineStart(const char *text, int at) {
  while (at > 0 && text[at - 1] != '\n')
    at--;
  return at;
}

void Unindent(ImGuiInputTextCallbackData *data) {
  const int start = LineStart(data->Buf, data->CursorPos);
  if (data->Buf[start] != ' ' || data->Buf[start + 1] != ' ')
    return;
  const int cursor = (std::max)(start, data->CursorPos - 2);
  data->DeleteChars(start, 2);
  data->CursorPos = data->SelectionStart = data->SelectionEnd = cursor;
}

void Jump(ImGuiInputTextCallbackData *data, int line) {
  int start = 0;
  for (int i = 1; i < line && start < data->BufTextLen; start++)
    if (data->Buf[start] == '\n')
      i++;
  int end = start;
  while (end < data->BufTextLen && data->Buf[end] != '\n')
    end++;
  data->CursorPos = data->SelectionEnd = end;
  data->SelectionStart = start;
}

int OnText(ImGuiInputTextCallbackData *data) {
  Doc &doc = *static_cast<Doc *>(data->UserData);
  switch (data->EventFlag) {
  case ImGuiInputTextFlags_CallbackResize:
    doc.text.resize(data->BufTextLen);
    data->Buf = &doc.text[0];
    break;
  case ImGuiInputTextFlags_CallbackCompletion:
    Complete(data);
    break;
  case ImGuiInputTextFlags_CallbackEdit: {
    doc.editedAt = ImGui::GetTime();
    doc.cursorAt = ImGui::GetTime();
    if (doc.runError) {
      doc.runError = false;
      doc.errorLine = 0;
    }
    // a new line starts where the one above did
    const int at = data->CursorPos;
    if (ImGui::IsKeyPressed(ImGuiKey_Enter) && at > 0 && data->Buf[at - 1] == '\n') {
      const int start = LineStart(data->Buf, at - 1);
      const std::string indent = ScriptFiles::Indent(std::string(data->Buf + start, at - 1 - start));
      if (!indent.empty())
        data->InsertChars(at, indent.c_str());
    }
    break;
  }
  case ImGuiInputTextFlags_CallbackAlways:
    // Shift+Tab is for the text, not for going back to the widget before
    ImGui::SetKeyOwner(ImGuiKey_Tab, ImGui::GetActiveID());
    if (ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_Tab))
      Unindent(data);
    if (doc.jump) {
      Jump(data, doc.jump);
      doc.jump = 0;
    }
    if (!pending.empty()) {
      // another field may have taken the state, the cursor goes where it was
      data->CursorPos = data->SelectionStart = data->SelectionEnd = (std::min)(doc.cursor, data->BufTextLen);
      data->InsertChars(data->CursorPos, pending.c_str());
      pending.clear();
      doc.editedAt = ImGui::GetTime();
    }
    if (data->CursorPos != doc.cursor) {
      doc.cursor = data->CursorPos;
      doc.cursorAt = ImGui::GetTime();
      doc.follow = true;
    }
    break;
  }
  return 0;
}

void Position(const Doc &doc, int &line, int &column) {
  line = column = 1;
  for (int i = 0; i < doc.cursor && i < (int)doc.text.size(); i++) {
    if (doc.text[i] == '\n') {
      line++;
      column = 1;
    } else if ((doc.text[i] & 0xC0) != 0x80) {
      column++;
    }
  }
}

// scrolls the code to where the cursor went
void Follow(const Doc &doc, float numbers) {
  const float line = ImGui::GetTextLineHeight();
  const ImVec2 padding = ImGui::GetStyle().FramePadding;
  int row = 0, column = 0;
  Position(doc, row, column);
  const float y = padding.y + (row - 1) * line, view = ImGui::GetWindowHeight();
  if (y < ImGui::GetScrollY())
    ImGui::SetScrollY(y);
  else if (y + line * 3 > ImGui::GetScrollY() + view)
    ImGui::SetScrollY(y + line * 3 - view);

  const int cursor = (std::min)(doc.cursor, (int)doc.text.size());
  int start = cursor;
  while (start > 0 && doc.text[start - 1] != '\n')
    start--;
  const float x = padding.x + ImGui::CalcTextSize(doc.text.c_str() + start, doc.text.c_str() + cursor).x;
  if (x < ImGui::GetScrollX())
    ImGui::SetScrollX((std::max)(0.0f, x - line));
  else if (numbers + x + line * 2 > ImGui::GetScrollX() + ImGui::GetWindowWidth())
    ImGui::SetScrollX(numbers + x + line * 2 - ImGui::GetWindowWidth());
}

ImU32 KindColor(LuaHighlight::Kind kind) {
  switch (kind) {
  case LuaHighlight::Kind::Comment:
    return IM_COL32(0x84, 0x94, 0x8C, 255);
  case LuaHighlight::Kind::String:
    return IM_COL32(0xA8, 0xD0, 0x8D, 255);
  }
  return IM_COL32(0xE0, 0xA9, 0x6A, 255);
}

// the places of the colors are found again only when the text changes
void Colorize(Doc &doc) {
  if (doc.colored == doc.text && !doc.lineStarts.empty())
    return;
  doc.colored = doc.text;
  doc.spans = LuaHighlight::Find(doc.text);
  doc.lineStarts.assign(1, 0);
  for (size_t i = 0; i < doc.text.size(); i++)
    if (doc.text[i] == '\n')
      doc.lineStarts.push_back(i + 1);
}

// one line of the text in its colors, at x and y
void ColoredLine(const Doc &doc, size_t row, float x, float y, ImU32 plain) {
  ImDrawList *list = ImGui::GetWindowDrawList();
  const char *text = doc.text.c_str();
  const size_t start = doc.lineStarts[row];
  size_t end = row + 1 < doc.lineStarts.size() ? doc.lineStarts[row + 1] - 1 : doc.text.size();
  size_t at = start;
  const auto put = [&](size_t from, size_t to, ImU32 color) {
    if (to <= from)
      return;
    list->AddText({x, y}, color, text + from, text + to);
    x += ImGui::CalcTextSize(text + from, text + to).x;
  };
  // the first span that ends after the line starts
  size_t low = 0, high = doc.spans.size();
  while (low < high) {
    const size_t middle = (low + high) / 2;
    if (doc.spans[middle].end <= start)
      low = middle + 1;
    else
      high = middle;
  }
  for (size_t i = low; i < doc.spans.size() && doc.spans[i].start < end; i++) {
    const size_t from = (std::max)(doc.spans[i].start, start), to = (std::min)(doc.spans[i].end, end);
    put(at, from, plain);
    put(from, to, KindColor(doc.spans[i].kind));
    at = (std::max)(at, to);
  }
  put(at, end, plain);
}

// the text with line numbers: the field is as tall as the text, the child scrolls
void Code(Doc &doc, float height) {
  ImGui::PushID(doc.id);
  ImGui::PushID(doc.revision);
  ImGui::BeginChild("##code", {0, height}, true, ImGuiWindowFlags_HorizontalScrollbar);
  const float line = ImGui::GetTextLineHeight();
  const ImVec2 padding = ImGui::GetStyle().FramePadding;

  int lines = 1;
  float widest = 0;
  for (size_t start = 0, i = 0; i <= doc.text.size(); i++) {
    if (i < doc.text.size() && doc.text[i] != '\n')
      continue;
    widest = (std::max)(widest, ImGui::CalcTextSize(doc.text.c_str() + start, doc.text.c_str() + i).x);
    start = i + 1;
    if (i < doc.text.size())
      lines++;
  }

  const float numbers = ImGui::CalcTextSize(std::to_string(lines).c_str()).x + padding.x * 2;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *list = ImGui::GetWindowDrawList();
  for (int i = 0; i < lines; i++) {
    const float y = at.y + padding.y + i * line;
    if (!ImGui::IsRectVisible({at.x, y}, {at.x + numbers, y + line}))
      continue;
    const std::string number = std::to_string(i + 1);
    list->AddText({at.x + numbers - padding.x - ImGui::CalcTextSize(number.c_str()).x, y},
                  i + 1 == doc.errorLine ? IM_COL32(255, 107, 107, 255) : ImGui::GetColorU32(ImGuiCol_TextDisabled),
                  number.c_str());
  }

  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + numbers);
  const ImVec2 size = {(std::max)(ImGui::GetContentRegionAvail().x, widest + padding.x * 2 + line * 4),
                       (std::max)(ImGui::GetContentRegionAvail().y, (lines + 2) * line + padding.y * 2)};
  if (focusText) {
    ImGui::SetKeyboardFocusHere();
    focusText = false;
  }
  // Esc leaves the field, but must not take back what was typed
  const std::string before = doc.text;
  ImGui::PushStyleColor(ImGuiCol_Text, 0);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, 0);
  ImGui::InputTextMultiline("##text", &doc.text[0], doc.text.capacity() + 1, size,
                            ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackCompletion |
                                ImGuiInputTextFlags_CallbackEdit | ImGuiInputTextFlags_CallbackAlways,
                            OnText, &doc);
  ImGui::PopStyleColor(2);
  // The field draws the cursor and the selection only. The text under it is
  // drawn here in colors, so the field has no color of its own for it
  Colorize(doc);
  const ImU32 plain = ImGui::GetColorU32(ImGuiCol_Text);
  const float left = at.x + numbers + padding.x;
  for (size_t row = 0; row < doc.lineStarts.size(); row++) {
    const float y = at.y + padding.y + row * line;
    if (ImGui::IsRectVisible({at.x, y}, {at.x + size.x + numbers, y + line}))
      ColoredLine(doc, row, left, y, plain);
  }
  if (ImGui::IsItemActive() && fmodf((float)(ImGui::GetTime() - doc.cursorAt), 1.1f) < 0.6f) {
    int row = 0, column = 0;
    Position(doc, row, column);
    const size_t start = doc.lineStarts[(std::min)((size_t)row - 1, doc.lineStarts.size() - 1)];
    const float x = left + ImGui::CalcTextSize(doc.text.c_str() + start, doc.text.c_str() + (std::min)((size_t)doc.cursor, doc.text.size())).x;
    const float y = at.y + padding.y + (row - 1) * line;
    list->AddLine({x, y}, {x, y + line}, plain, 1.0f);
  }
  if (ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Escape))
    doc.text = before;
  if (doc.errorLine > 0 && doc.errorLine <= lines) {
    const float y = at.y + padding.y + (doc.errorLine - 1) * line;
    list->AddRectFilled({at.x + numbers, y}, {at.x + numbers + size.x, y + line}, IM_COL32(255, 80, 80, 45));
  }
  if (doc.follow) {
    doc.follow = false;
    Follow(doc, numbers);
  }
  ImGui::EndChild();
  ImGui::PopID();
  ImGui::PopID();
}

// names the word before the cursor may become, a click finishes it
void Suggestions(const Doc &doc) {
  const size_t cursor = (std::min)((size_t)doc.cursor, doc.text.size());
  const size_t start = LuaHelp::WordStart(doc.text.c_str(), cursor);
  const std::string word = doc.text.substr(start, cursor - start);
  int shown = 0;
  if (word.size() > 1) {
    for (const std::string &name : LuaHost::Names()) {
      if (name.size() <= word.size() || name.compare(0, word.size(), word) != 0)
        continue;
      if (shown++)
        ImGui::SameLine();
      if (ImGui::SmallButton(name.c_str())) {
        pending = name.substr(word.size());
        focusText = true;
      }
      if (shown == 5)
        break;
    }
  }
  // the line keeps its place without them
  if (!shown)
    ImGui::Dummy({0, ImGui::GetTextLineHeight()});
}

void Rename(Doc &doc) {
  const std::string typed = doc.rename;
  // a script in a folder stays in it
  const size_t slash = doc.name.find_last_of('/');
  const std::string folder = slash == std::string::npos ? "" : doc.name.substr(0, slash + 1);
  const std::string name = folder + typed;
  if (name == doc.name)
    return;
  if (!ScriptFiles::ValidName(typed)) {
    status = Text("script_bad_name");
  } else if (!ScriptFiles::Rename(LuaHost::ScriptsDir(), doc.name, name)) {
    status = Text("script_taken");
  } else {
    LuaHost::StopScript(doc.name);
    doc.name = name;
    status.clear();
    return;
  }
  strncpy_s(doc.rename, doc.name.substr(folder.size()).c_str(), _TRUNCATE);
}

// the example as it came with the menu
void Restore(Doc &doc) {
  std::string original;
  bool crlf = false;
  if (!Original(doc.name, original, crlf))
    return;
  if (!ScriptFiles::Write(LuaHost::ScriptsDir(), doc.name, original, crlf)) {
    status = Text("script_no_save");
    return;
  }
  doc.text = doc.saved = original;
  doc.crlf = crlf;
  doc.revision++;
  doc.errorLine = 0;
  doc.runError = false;
  doc.editedAt = ImGui::GetTime();
  doc.cursor = 0;
  doc.changed = false;
  status.clear();
}

// the functions of the console, the name goes into the code when it is clicked
void ReferencePanel() {
  static SearchFilter filter;
  static const std::vector<LuaHelp::Info> entries = LuaHelp::Entries();
  ImGui::SetNextItemWidth(-FLT_MIN);
  filter.DrawHint("##findref", Text("script_find").c_str());
  std::string group = "\n";
  bool any = false;
  for (const LuaHelp::Info &entry : entries) {
    const std::string name = entry.name + entry.args;
    const std::string text = LuaHost::HelpText(entry);
    if (!filter.Pass(ToLowerUTF8((name + " " + text).c_str())))
      continue;
    any = true;
    // the object before the first dot, the rest are the commands that need none
    const size_t dot = entry.name.find_first_of(".:");
    const std::string module = dot == std::string::npos ? "" : entry.name.substr(0, dot);
    if (module != group) {
      group = module;
      ImGui::Spacing();
      ImGui::TextDisabled("%s", module.empty() ? Text("script_ref_general").c_str() : module.c_str());
    }
    ImGui::PushID(entry.name.c_str());
    if (ImGui::Selectable(name.c_str())) {
      pending = entry.name;
      focusText = true;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopID();
  }
  if (!any)
    ImGui::TextDisabled("%s", Text("nothing_found").c_str());
}

void Question(Doc &doc) {
  if (ask == Ask::None)
    return;
  const bool closing = ask == Ask::Close;
  ImGui::PushTextWrapPos(0.0f);
  if (ask == Ask::Restore)
    ImGui::TextUnformatted(Text("script_ask_restore").c_str());
  else
    ImGui::Text(Text(closing ? "script_ask_save" : "script_ask_delete").c_str(), (doc.name + ".lua").c_str());
  ImGui::PopTextWrapPos();
  if (closing) {
    if (ImGui::Button(Text("script_save").c_str())) {
      if (Save(doc))
        Close(doc.id);
      return;
    }
    ImGui::SameLine();
    if (ImGui::Button(Text("script_drop").c_str())) {
      Close(doc.id);
      return;
    }
  } else if (ask == Ask::Restore) {
    if (ImGui::Button(Text("script_restore_do").c_str())) {
      Restore(doc);
      ask = Ask::None;
      return;
    }
  } else if (ImGui::Button(Text("script_delete").c_str())) {
    Delete(doc.name);
    return;
  }
  ImGui::SameLine();
  if (ImGui::Button(Text("script_cancel").c_str()))
    ask = Ask::None;
}

void Tabs() {
  if (!ImGui::BeginTabBar("##files", ImGuiTabBarFlags_FittingPolicyScroll))
    return;
  int closed = 0;
  bool added = false;
  const bool picking = pick;
  pick = false;
  for (Doc &doc : docs) {
    ImGuiTabItemFlags flags = Dirty(doc) ? ImGuiTabItemFlags_UnsavedDocument : 0;
    if (picking && doc.id == current)
      flags |= ImGuiTabItemFlags_SetSelected;
    bool keep = true;
    const std::string label = doc.name + ".lua###" + std::to_string(doc.id);
    if (ImGui::BeginTabItem(label.c_str(), &keep, flags)) {
      // the tab picked by code shows only next frame
      if (!picking && current != doc.id) {
        current = doc.id;
        ask = Ask::None;
        status.clear();
      }
      ImGui::EndTabItem();
    }
    if (!keep)
      closed = doc.id;
  }
  if (ImGui::TabItemButton("+", ImGuiTabItemFlags_Trailing))
    added = true;
  ImGui::EndTabBar();

  // the list of files changes only after it is drawn
  if (added)
    New();
  for (Doc &doc : docs) {
    if (doc.id != closed)
      continue;
    if (!Dirty(doc)) {
      Close(closed);
    } else {
      current = closed;
      pick = true;
      ask = Ask::Close;
    }
    break;
  }
}

void Toolbar(Doc &doc) {
  const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
  const bool ctrl = ImGui::GetIO().KeyCtrl;
  if (ImGui::Button(Text(Running(doc.name) ? "script_stop" : "script_run").c_str()) ||
      (focused && ctrl && ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
    Run(doc);
  ImGui::SameLine();
  ImGui::BeginDisabled(!Dirty(doc));
  const bool save = ImGui::Button(Text("script_save").c_str());
  ImGui::EndDisabled();
  if (save || (focused && ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false)))
    Save(doc);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
  ImGui::InputText("##name", doc.rename, IM_ARRAYSIZE(doc.rename));
  if (ImGui::IsItemDeactivatedAfterEdit())
    Rename(doc);
  ImGui::SameLine(0.0f, 2.0f);
  ImGui::TextDisabled(".lua");
  ImGui::SameLine();
  // the button is lit while the reference is at the side
  if (reference)
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
  if (ImGui::Button(Text("lua_help").c_str()))
    reference = !reference;
  if (reference)
    ImGui::PopStyleColor();
  // an example that came with the menu is not deleted, only taken back to what it was
  if (doc.example) {
    if (doc.changed) {
      ImGui::SameLine();
      if (ImGui::Button(Text("script_restore").c_str()))
        ask = Ask::Restore;
    }
  } else {
    ImGui::SameLine();
    if (ImGui::Button(Text("script_delete").c_str()))
      ask = Ask::Delete;
  }
}

void StatusLine(Doc &doc) {
  const ImVec4 red = {1.0f, 0.42f, 0.42f, 1.0f};
  if (!status.empty()) {
    ImGui::TextColored(red, "%s", status.c_str());
  } else if (doc.errorLine) {
    char text[512];
    snprintf(text, sizeof(text), Text("script_error_line").c_str(), doc.errorLine, doc.error.c_str());
    ImGui::PushStyleColor(ImGuiCol_Text, red);
    if (ImGui::Selectable(text)) {
      doc.jump = doc.errorLine;
      focusText = true;
    }
    ImGui::PopStyleColor();
  } else {
    int line = 0, column = 0;
    Position(doc, line, column);
    ImGui::TextDisabled(Text("script_position").c_str(), Text(Dirty(doc) ? "script_unsaved" : "script_saved").c_str(),
                        line, column);
  }
}

} // namespace

void Open(const std::string &name) {
  Doc *doc = Find(name);
  if (!doc) {
    Doc fresh;
    if (!ScriptFiles::Read(LuaHost::ScriptsDir(), name, fresh.saved, fresh.crlf)) {
      LuaHost::Print(LuaHost::LineKind::Error, "%s: %s", (name + ".lua").c_str(), Text("script_no_open").c_str());
      ConsoleWindow::SetOpen(true);
      return;
    }
    fresh.id = ++lastId;
    fresh.name = name;
    fresh.text = fresh.saved;
    fresh.editedAt = ImGui::GetTime();
    strncpy_s(fresh.rename, name.substr(name.find_last_of('/') + 1).c_str(), _TRUNCATE);
    LookAtOriginal(fresh);
    docs.push_back(fresh);
    doc = &docs.back();
  }
  current = doc->id;
  open = pick = focusText = true;
  ask = Ask::None;
  status.clear();
}

void New() {
  const std::string dir = LuaHost::ScriptsDir(), name = ScriptFiles::FreeName(dir);
  const std::string text = "-- " + Text("script_new_title") + "\nnotify(\"" + Text("script_new_line") + "\")\n";
  if (!ScriptFiles::Write(dir, name, text, true))
    LuaHost::Print(LuaHost::LineKind::Error, "%s", Text("script_no_save").c_str());
  Open(name);
}

bool Insert(const std::string &text) {
  if (!open || !Current())
    return false;
  pending = text;
  focusText = true;
  return true;
}

bool Unsaved(const std::string &name) {
  const Doc *doc = Find(name);
  return doc && Dirty(*doc);
}

void Delete(const std::string &name) {
  LuaHost::StopScript(name);
  if (!ScriptFiles::Delete(LuaHost::ScriptsDir(), name)) {
    status = Text("script_no_delete");
    ask = Ask::None;
    return;
  }
  if (const Doc *doc = Find(name))
    Close(doc->id);
}

void Draw() {
  if (!open || !SettingsMgr->bDeveloperMode || docs.empty())
    return;
  ImGui::SetNextWindowSize({760, 520}, ImGuiCond_FirstUseEver);
  bool visible = true;
  const std::string title = Text("script_editor") + "###ScriptEditor";
  if (!ImGui::Begin(title.c_str(), &visible, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
    ImGui::End();
    open = visible;
    return;
  }
  // unsaved text stays for the next opening
  open = visible;
  Scan();
  Tabs();

  // a button may close the file, so it is looked up again after them
  if (Doc *doc = Current()) {
    Toolbar(*doc);
    Question(*doc);
  }
  if (Doc *doc = Current()) {
    if (doc->editedAt >= 0 && ImGui::GetTime() - doc->editedAt > 0.5) {
      doc->editedAt = -1;
      Check(*doc);
    }
    // the code with its lines under it, and the reference beside it
    const float whole = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
    const float side = reference ? (std::max)(whole * 0.36f, 220.0f) : 0.0f;
    ImGui::BeginChild("##left", {reference ? whole - side - gap : 0.0f, 0.0f}, false,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    Code(*doc, -ImGui::GetFrameHeightWithSpacing() - ImGui::GetTextLineHeightWithSpacing());
    Suggestions(*doc);
    StatusLine(*doc);
    ImGui::EndChild();
    if (reference) {
      ImGui::SameLine();
      ImGui::BeginChild("##reference", {0.0f, 0.0f}, true);
      ReferencePanel();
      ImGui::EndChild();
    }
  }
  ImGui::End();
}

} // namespace ScriptEditor
