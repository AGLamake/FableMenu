#include <memory>
#include "CardRows.h"
#include "Rows.h"
#include "../menu/MenuCommon.h"
#include <cstring>

namespace {

std::string hintName, hintText;
unsigned long long uid = 0;
// the next button may stay on the line of the last one
bool flowing = false;
// where the row began, inside a block that is not the edge of the window
float rowTop = 0, rowLeft = 0, rowRight = 0;

float RowHeight() { return ImGui::GetFontSize() * 2.4f; }

} // namespace

void CardRows::Begin(CThing *thing) {
  memcpy(&uid, reinterpret_cast<const char *>(thing) + 0x18, sizeof(uid));
  hintName.clear();
  hintText.clear();
  flowing = false;
}

const std::string &CardRows::HintName() { return hintName; }
const std::string &CardRows::HintText() { return hintText; }

void CardRows::Hint(const std::string &name, const std::string &hint) {
  if (!hint.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
    hintName = name;
    hintText = hint;
  }
}

void CardRows::Row(const std::string &name, float control) {
  flowing = false;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const float side = ImGui::GetStyle().WindowPadding.x / 2, height = RowHeight();
  if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
      ImGui::IsMouseHoveringRect({at.x - side, at.y}, {at.x + width + side, at.y + height}))
    ImGui::GetWindowDrawList()->AddRectFilled({at.x - side, at.y}, {at.x + width + side, at.y + height},
                                              IM_COL32(255, 255, 255, 11), 7.0f);
  rowTop = at.y;
  rowLeft = at.x;
  rowRight = at.x + width;
  // a row without a name is filled from its left side
  if (name.empty()) {
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (height - ImGui::GetFrameHeight()) / 2);
    ImGui::SetNextItemWidth(width);
    return;
  }
  control = (std::min)(control, width * 0.62f);
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (height - ImGui::GetFrameHeight()) / 2);
  const float top = ImGui::GetCursorPosY();
  ImGui::BeginGroup();
  ImGui::PushTextWrapPos(left + width - control - ImGui::GetStyle().ItemSpacing.x);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(name.c_str());
  ImGui::PopTextWrapPos();
  ImGui::EndGroup();
  ImGui::SameLine();
  ImGui::SetCursorPos({left + width - control, top});
  ImGui::SetNextItemWidth(control);
}

void CardRows::EndRow(const std::string &name, const std::string &hint) {
  const float bottom = (std::max)(ImGui::GetItemRectMax().y + (RowHeight() - ImGui::GetFrameHeight()) / 2,
                                  rowTop + RowHeight());
  const float left = rowLeft, right = rowRight;
  if (!hint.empty() && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
      ImGui::IsMouseHoveringRect({left, rowTop}, {right, bottom})) {
    hintName = name;
    hintText = hint;
  }
  ImGui::SetCursorScreenPos({left, bottom});
  ImGui::Dummy({0.0f, 0.0f});
  ImGui::SetCursorScreenPos({left, bottom});
}

bool CardRows::SwitchLine(const std::string &name, const std::string &hint, bool *on) {
  Row(name, SwitchWidth());
  ImGui::PushID(name.c_str());
  const bool changed = Switch("##on", on);
  ImGui::PopID();
  EndRow(name, hint);
  return changed;
}

void CardRows::Value(const std::string &name, const std::string &value, const std::string &hint) {
  Row(name, ImGui::CalcTextSize(value.c_str()).x);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(value.c_str());
  EndRow(name, hint);
}

bool CardRows::Slider(const std::string &name, const std::string &hint, float *value, float min, float max,
                      const char *format, bool typed) {
  const float font = ImGui::GetFontSize();
  const float shown = font * 2.8f, track = font * 7.5f;
  Row(name, track + shown);
  const float width = ImGui::CalcItemWidth();
  ImGui::PushID(name.c_str());
  ImGui::SetNextItemWidth(width - shown);
  const bool changed = FilledSlider("##v", value, min, max, typed);
  ImGui::SameLine(0.0f, 0.0f);
  char text[32];
  snprintf(text, sizeof(text), format, *value);
  const float right = ImGui::GetCursorPosX() + shown;
  ImGui::SetCursorPosX(right - ImGui::CalcTextSize(text).x);
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("%s", text);
  ImGui::PopID();
  EndRow(name, hint);
  return changed;
}

bool CardRows::Button(const std::string &label, ButtonLook look, const std::string &hint) {
  if (flowing)
    FlowNext(ButtonWidth(label.c_str(), look));
  flowing = true;
  const bool clicked = StyledButton(label.c_str(), look);
  Hint(label, hint);
  return clicked;
}

bool CardRows::MoreButton(const std::string &label, bool open, ButtonLook look, const std::string &hint) {
  const bool clicked = Button(label + "      ", look, hint);
  const float arm = ImGui::GetFontSize() * 0.25f, turn = open ? -arm / 2 : arm / 2;
  const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
  const ImVec2 mid = {max.x - arm * 3, (min.y + max.y) / 2};
  const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddLine({mid.x - arm, mid.y - turn}, {mid.x, mid.y + turn}, color, 1.5f);
  list->AddLine({mid.x, mid.y + turn}, {mid.x + arm, mid.y - turn}, color, 1.5f);
  return clicked;
}

void CardRows::NewLine() { flowing = false; }

static std::unique_ptr<Panel> block;

void CardRows::EndBlocks() {
  flowing = false;
  block.reset();
}

void CardRows::Heading(const std::string &title) {
  EndBlocks();
  block = std::make_unique<Panel>();
  ImGui::PushFont(HeadingFont());
  ImGui::TextUnformatted(title.c_str());
  ImGui::PopFont();
}

void CardRows::Note(const std::string &text) {
  flowing = false;
  ImGui::PushTextWrapPos(0.0f);
  ImGui::PushStyleColor(ImGuiCol_Text, ThemeColor::muted);
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopStyleColor();
  ImGui::PopTextWrapPos();
}

std::string CardRows::Question(const char *what) { return "card:" + std::to_string(uid) + ":" + what; }

void CardRows::Confirm(const char *what, const std::string &text, const std::string &yes,
                       const std::function<void()> &action) {
  flowing = false;
  DrawConfirm(Question(what).c_str(), text.c_str(), action, yes.c_str());
}

void CardRows::Ask(const char *what) { AskConfirm(Question(what)); }
