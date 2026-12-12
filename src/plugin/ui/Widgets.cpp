#include "Widgets.h"
#include "Theme.h"
#include <cstdio>
#include <string>

namespace {

// colours follow the alpha of a greyed row
ImU32 Color(const ImVec4 &color) { return ImGui::GetColorU32(color); }

// the ring of keyboard and gamepad focus, for items drawn by hand
void Focus(float rounding) {
  if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
    ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), Color(AccentColor()),
                                        rounding, 0, 2.0f);
}

} // namespace

float SwitchWidth() { return ImGui::GetFontSize() * 2.5f; }

bool Switch(const char *id, bool *on) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float width = SwitchWidth(), height = ImGui::GetFontSize() * 1.45f;
  const float frame = ImGui::GetFrameHeight();
  const bool clicked = ImGui::InvisibleButton(id, {width, frame});
  if (clicked)
    *on = !*on;

  ImDrawList *list = ImGui::GetWindowDrawList();
  const float top = at.y + (frame - height) / 2, radius = height / 2;
  list->AddRectFilled({at.x, top}, {at.x + width, top + height},
                      Color(*on ? AccentColor() : ThemeColor::track), radius);
  list->AddCircleFilled({*on ? at.x + width - radius : at.x + radius, top + radius}, radius - 3.0f,
                        Color(*on ? OnAccentColor() : ThemeColor::knob));
  Focus(radius);
  return clicked;
}

bool Chip(const char *label, bool active) {
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, ImGui::GetFrameHeight() / 2);
  ImGui::PushStyleColor(ImGuiCol_Button, active ? AccentColor() : ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? AccentColor() : ThemeColor::raised);
  ImGui::PushStyleColor(ImGuiCol_Text, active ? OnAccentColor() : ThemeColor::muted);
  const bool clicked = ImGui::Button(label);
  ImGui::PopStyleColor(3);
  ImGui::PopStyleVar();
  return clicked;
}

bool NumberStepper(const char *id, float *value, float step) {
  // the field being typed in keeps its text until the player is done with it
  static ImGuiID editing = 0;
  static float typed = 0.0f;

  ImGui::PushID(id);
  const float width = ImGui::CalcItemWidth(), side = ImGui::GetFrameHeight();
  const float field = (std::max)(width - 2 * side, side);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float rounding = ImGui::GetStyle().FrameRounding;
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddRectFilled(at, {at.x + field + 2 * side, at.y + side}, Color(ThemeColor::field), rounding);

  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0, 0, 0, 0));

  bool done = false;
  if (ImGui::Button("\xe2\x88\x92##less", {side, side})) {
    *value -= step;
    done = true;
  }
  ImGui::SameLine(0.0f, 0.0f);

  const char *format = step >= 1.0f ? "%.0f" : step >= 0.1f ? "%.1f" : "%.2f";
  const ImGuiID key = ImGui::GetID("##field");
  float shown = editing == key ? typed : *value;
  char text[64];
  snprintf(text, sizeof(text), format, shown);
  const float padding = (std::max)((field - ImGui::CalcTextSize(text).x) / 2, 2.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {padding, ImGui::GetStyle().FramePadding.y});
  ImGui::SetNextItemWidth(field);
  ImGui::InputFloat("##field", &shown, 0.0f, 0.0f, format);
  ImGui::PopStyleVar();
  if (ImGui::IsItemActive()) {
    editing = key;
    typed = shown;
  } else if (editing == key) {
    editing = 0;
  }
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    *value = shown;
    done = true;
  }

  ImGui::SameLine(0.0f, 0.0f);
  if (ImGui::Button("+", {side, side})) {
    *value += step;
    done = true;
  }

  ImGui::PopStyleColor(4);
  ImGui::PopStyleVar();
  list->AddRect(at, {at.x + field + 2 * side, at.y + side}, Color(ThemeColor::line), rounding);
  ImGui::PopID();
  return done;
}

bool FilledSlider(const char *id, float *value, float min, float max) {
  const float height = ImGui::GetFrameHeight(), knob = height * 0.65f;
  const ImVec4 none = {0, 0, 0, 0};
  ImGui::PushStyleColor(ImGuiCol_FrameBg, none);
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, none);
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, none);
  ImGui::PushStyleColor(ImGuiCol_SliderGrab, none);
  ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, none);
  ImGui::PushStyleColor(ImGuiCol_Border, none);
  ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, knob);
  // the value is written next to the slider, not over it
  const bool changed =
      ImGui::SliderFloat(id, value, min, max, "", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoInput);
  ImGui::PopStyleVar();
  ImGui::PopStyleColor(6);

  const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
  // where the hidden grab is
  const float left = from.x + 2.0f + knob / 2, right = to.x - 2.0f - knob / 2;
  float part = max > min ? (*value - min) / (max - min) : 0.0f;
  part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
  const float x = left + (right - left) * part, y = (from.y + to.y) / 2;
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddLine({left, y}, {right, y}, Color(ThemeColor::track), 5.0f);
  list->AddLine({left, y}, {x, y}, Color(AccentColor()), 5.0f);
  list->AddCircleFilled({x, y}, knob / 2, Color(ThemeColor::knob));
  return changed;
}

bool RailItem(const char *id, const char *icon, const char *label, bool current, bool narrow) {
  const float font = ImGui::GetFontSize();
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 size = {ImGui::GetContentRegionAvail().x, font * 2.0f};
  const bool clicked = ImGui::InvisibleButton(id, size);
  const bool hovered = ImGui::IsItemHovered();

  ImDrawList *list = ImGui::GetWindowDrawList();
  if (current || hovered)
    list->AddRectFilled(at, {at.x + size.x, at.y + size.y}, Color(current ? AccentColor() : ThemeColor::raised), 8.0f);
  const ImU32 color = Color(current ? OnAccentColor() : hovered ? ThemeColor::text : ThemeColor::muted);
  const float side = font * 1.2f;
  const float left = narrow ? at.x + (size.x - side) / 2 : at.x + font * 0.6f;
  DrawIcon(list, icon, {left, at.y + (size.y - side) / 2}, side, color);
  if (!narrow) {
    list->PushClipRect(at, {at.x + size.x, at.y + size.y}, true);
    list->AddText({left + side + font * 0.6f, at.y + (size.y - font) / 2}, color, label);
    list->PopClipRect();
  } else if (hovered) {
    ImGui::SetTooltip("%s", label);
  }
  Focus(8.0f);
  return clicked;
}

bool TabItem(const char *label, bool current) {
  const float font = ImGui::GetFontSize();
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 size = {ImGui::CalcTextSize(label).x + font * 0.7f, font * 1.9f};
  const bool clicked = ImGui::InvisibleButton(label, size);

  ImDrawList *list = ImGui::GetWindowDrawList();
  const ImU32 color = Color(current || ImGui::IsItemHovered() ? ThemeColor::text : ThemeColor::muted);
  list->AddText({at.x + font * 0.35f, at.y + font * 0.4f}, color, label);
  if (current)
    list->AddRectFilled({at.x, at.y + size.y - 2.0f}, {at.x + size.x, at.y + size.y}, Color(AccentColor()));
  Focus(4.0f);
  return clicked;
}

bool FoldHeader(const char *title, bool open) {
  ImFont *font = HeadingFont();
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 size = {ImGui::GetContentRegionAvail().x, font->FontSize * 1.4f};
  const bool clicked = ImGui::InvisibleButton(title, size);

  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddText(font, font->FontSize, {at.x, at.y + font->FontSize * 0.2f}, Color(ThemeColor::text), title);
  // a chevron, down when closed and up when open
  const float arm = ImGui::GetFontSize() * 0.3f, turn = open ? -arm / 2 : arm / 2;
  const ImVec2 mid = {at.x + size.x - arm * 2, at.y + size.y / 2};
  const ImU32 color = Color(ImGui::IsItemHovered() ? ThemeColor::text : ThemeColor::muted);
  list->AddLine({mid.x - arm, mid.y - turn}, {mid.x, mid.y + turn}, color, 2.0f);
  list->AddLine({mid.x, mid.y + turn}, {mid.x + arm, mid.y - turn}, color, 2.0f);
  Focus(4.0f);
  return clicked;
}

void ThinLine() {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float width = ImGui::GetContentRegionAvail().x;
  ImGui::GetWindowDrawList()->AddLine(at, {at.x + width, at.y}, Color(ThemeColor::line));
  ImGui::Dummy({width, 1.0f});
}
