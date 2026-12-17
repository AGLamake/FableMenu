#include "Widgets.h"
#include "Theme.h"
#include "../../gui/imgui/imgui_internal.h"
#include "../Favorites.h"
#include <cmath>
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

void Star(ImDrawList *list, ImVec2 middle, float outer, bool filled, ImU32 color) {
  const float inner = outer * 0.45f;
  ImVec2 points[10];
  for (int i = 0; i < 10; i++) {
    const float angle = -1.5708f + i * 0.62832f, radius = i % 2 ? inner : outer;
    points[i] = {middle.x + cosf(angle) * radius, middle.y + sinf(angle) * radius};
  }
  if (!filled) {
    list->AddPolyline(points, 10, color, ImDrawFlags_Closed, 1.0f);
    return;
  }
  // the star is not convex: the inner pentagon and the five points
  for (int i = 0; i < 10; i += 2)
    list->AddTriangleFilled(points[(i + 9) % 10], points[i], points[i + 1], color);
  const ImVec2 core[5] = {points[1], points[3], points[5], points[7], points[9]};
  list->AddConvexPolyFilled(core, 5, color);
}

// ImGui's slider with nothing drawn, its grab as wide as the knob that is drawn over it
bool HiddenSlider(const char *id, float *value, float min, float max, float knob, bool typed = false) {
  const ImVec4 none = {0, 0, 0, 0};
  ImGui::PushStyleColor(ImGuiCol_FrameBg, none);
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, none);
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, none);
  ImGui::PushStyleColor(ImGuiCol_SliderGrab, none);
  ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, none);
  ImGui::PushStyleColor(ImGuiCol_Border, none);
  ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, knob);
  // the value is written next to the slider, not over it
  const ImGuiSliderFlags flags = typed ? 0 : ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoInput;
  const bool changed = ImGui::SliderFloat(id, value, min, max, "", flags);
  ImGui::PopStyleVar();
  ImGui::PopStyleColor(6);
  return changed;
}

// where the knob of the last slider stands
ImVec2 KnobAt(float value, float min, float max, float knob, float &left, float &right) {
  const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
  // where the hidden grab is
  left = from.x + 2.0f + knob / 2;
  right = to.x - 2.0f - knob / 2;
  float part = max > min ? (value - min) / (max - min) : 0.0f;
  part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
  return {left + (right - left) * part, (from.y + to.y) / 2};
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

bool Chip(const char *label, bool active, const ImVec4 &idle) {
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, ImGui::GetFrameHeight() / 2);
  ImGui::PushStyleColor(ImGuiCol_Button, active ? AccentColor() : ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? AccentColor() : ThemeColor::raised);
  ImGui::PushStyleColor(ImGuiCol_Text, active ? OnAccentColor() : idle);
  if (active)
    ImGui::PushFont(ButtonFont());
  const bool clicked = ImGui::Button(label);
  if (active)
    ImGui::PopFont();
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

bool FilledSlider(const char *id, float *value, float min, float max, bool typed) {
  const float knob = ImGui::GetFrameHeight() * 0.65f;
  const bool changed = HiddenSlider(id, value, min, max, knob, typed);
  // the number being typed is in the place of the slider
  if (ImGui::TempInputIsActive(ImGui::GetID(id)))
    return changed;
  float left, right;
  const ImVec2 at = KnobAt(*value, min, max, knob, left, right);
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddLine({left, at.y}, {right, at.y}, Color(ThemeColor::track), 5.0f);
  list->AddLine({left, at.y}, at, Color(AccentColor()), 5.0f);
  list->AddCircleFilled(at, knob / 2, Color(ThemeColor::knob));
  return changed;
}

bool GradientSlider(const char *id, float *value, float min, float max, const GradientStop *stops, int count,
                    float track, float knob) {
  const float font = ImGui::GetFontSize();
  track *= font;
  knob *= font;
  const bool changed = HiddenSlider(id, value, min, max, knob);
  const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
  float left, right;
  const ImVec2 at = KnobAt(*value, min, max, knob, left, right);

  ImDrawList *list = ImGui::GetWindowDrawList();
  const float start = from.x, width = to.x - from.x, top = at.y - track / 2, bottom = at.y + track / 2;
  const float round = track / 2;
  const ImU32 first = ImGui::GetColorU32(stops[0].color), last = ImGui::GetColorU32(stops[count - 1].color);
  list->AddRectFilled({start, top}, {start + round, bottom}, first, round, ImDrawFlags_RoundCornersLeft);
  list->AddRectFilled({start + width - round, top}, {start + width, bottom}, last, round,
                      ImDrawFlags_RoundCornersRight);
  for (int i = 0; i + 1 < count; i++) {
    const float x = (std::max)(start + width * stops[i].at, start + round);
    const float end = (std::min)(start + width * stops[i + 1].at, start + width - round);
    if (end <= x)
      continue;
    const ImU32 a = ImGui::GetColorU32(stops[i].color), b = ImGui::GetColorU32(stops[i + 1].color);
    list->AddRectFilledMultiColor({x, top}, {end, bottom}, a, b, b, a);
  }
  list->AddCircleFilled({at.x, at.y + 1.0f}, knob / 2 + 1.0f, ImGui::GetColorU32(IM_COL32(0, 0, 0, 90)));
  list->AddCircleFilled(at, knob / 2, Color(ThemeColor::knob));
  Focus(round);
  return changed;
}

void Bar(float part, const ImVec4 &color, ImVec2 size) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::Dummy(size);
  ImDrawList *list = ImGui::GetWindowDrawList();
  const float round = size.y / 2;
  list->AddRectFilled(at, {at.x + size.x, at.y + size.y}, Color(ThemeColor::track), round);
  // a sliver is still seen, nothing is not
  if (part > 0.0f) {
    const float filled = (std::max)(size.x * (part < 1.0f ? part : 1.0f), size.y);
    list->AddRectFilled(at, {at.x + filled, at.y + size.y}, Color(color), round);
  }
}

bool StyledButton(const char *label, ButtonLook look, ImVec2 size) {
  const ImVec4 accent = AccentColor();
  int colors = 0;
  if (look == ButtonLook::Primary || look == ButtonLook::Active) {
    const ImVec4 light = {accent.x * 0.9f + 0.1f, accent.y * 0.9f + 0.1f, accent.z * 0.9f + 0.1f, 1.0f};
    ImGui::PushStyleColor(ImGuiCol_Button, accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, light);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, accent);
    ImGui::PushStyleColor(ImGuiCol_Text, OnAccentColor());
    ImGui::PushStyleColor(ImGuiCol_Border, accent);
    colors = 5;
  } else if (look == ButtonLook::Danger) {
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ThemeColor::dangerHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ThemeColor::dangerHover);
    ImGui::PushStyleColor(ImGuiCol_Text, ThemeColor::dangerText);
    ImGui::PushStyleColor(ImGuiCol_Border, ThemeColor::dangerLine);
    colors = 4;
  }
  const bool small = look == ButtonLook::Small || look == ButtonLook::Active;
  if (small)
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {ImGui::GetStyle().FramePadding.x, 3.0f});
  ImGui::PushFont(ButtonFont());
  const bool clicked = ImGui::Button(label, size);
  ImGui::PopFont();
  if (small)
    ImGui::PopStyleVar();
  ImGui::PopStyleColor(colors);
  return clicked;
}

float ButtonWidth(const char *label, ButtonLook) {
  ImGui::PushFont(ButtonFont());
  const float text = ImGui::CalcTextSize(label, nullptr, true).x;
  ImGui::PopFont();
  return text + 2 * ImGui::GetStyle().FramePadding.x;
}

bool MenuButton(const char *label, ImVec2 size) { return StyledButton(label, ButtonLook::Plain, size); }

void FlowNext(float width) {
  const float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
  if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width <= right)
    ImGui::SameLine();
}

std::string FitText(const std::string &text, float width) {
  if (ImGui::CalcTextSize(text.c_str()).x <= width)
    return text;
  const char *dots = "...";
  const float room = width - ImGui::CalcTextSize(dots).x;
  size_t end = 0;
  while (end < text.size()) {
    size_t next = end + 1;
    // a letter may take several bytes
    while (next < text.size() && (text[next] & 0xC0) == 0x80)
      next++;
    if (ImGui::CalcTextSize(text.c_str(), text.c_str() + next).x > room)
      break;
    end = next;
  }
  return end ? text.substr(0, end) + dots : std::string();
}

namespace {

// what a named button shows of its note, at the button font
std::string ShownNote(const std::string &name, const std::string &note, float room) {
  if (note.empty())
    return std::string();
  const float gap = ImGui::CalcTextSize("  ").x;
  const float pad = ImGui::GetStyle().FramePadding.x * 2;
  if (room <= 0.0f)
    return note;
  const float left = room - pad - ImGui::CalcTextSize(name.c_str()).x - gap;
  return left > ImGui::GetFontSize() * 2 ? FitText(note, left) : std::string();
}

} // namespace

float NamedButtonWidth(const std::string &name, const std::string &note, float room) {
  ImGui::PushFont(ButtonFont());
  const std::string shown = ShownNote(name, note, room);
  float width = ImGui::CalcTextSize(name.c_str()).x + 2 * ImGui::GetStyle().FramePadding.x;
  if (!shown.empty())
    width += ImGui::CalcTextSize("  ").x + ImGui::CalcTextSize(shown.c_str()).x;
  ImGui::PopFont();
  return width;
}

bool NamedButton(const char *id, const std::string &name, const std::string &note, ButtonLook look, float room) {
  ImFont *font = ButtonFont();
  ImGui::PushFont(font);
  const std::string shown = ShownNote(name, note, room);
  const float gap = ImGui::CalcTextSize("  ").x;
  const float nameWidth = ImGui::CalcTextSize(name.c_str()).x;
  const float noteWidth = shown.empty() ? 0.0f : ImGui::CalcTextSize(shown.c_str()).x;
  ImGui::PopFont();
  const float pad = ImGui::GetStyle().FramePadding.x;
  const float width = nameWidth + (shown.empty() ? 0.0f : gap + noteWidth) + 2 * pad;

  const bool clicked = StyledButton((std::string("##") + id).c_str(), look, {width, 0.0f});
  const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
  const bool lit = look == ButtonLook::Primary || look == ButtonLook::Active;
  ImVec4 ink = lit ? OnAccentColor() : ImGui::GetStyleColorVec4(ImGuiCol_Text);
  ImVec4 grey = lit ? ink : ThemeColor::muted;
  if (lit)
    grey.w = 0.7f;
  const float top = from.y + (to.y - from.y - font->FontSize) / 2;
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddText(font, font->FontSize, {from.x + pad, top}, ImGui::GetColorU32(ink), name.c_str());
  if (!shown.empty())
    list->AddText(font, font->FontSize, {from.x + pad + nameWidth + gap, top}, ImGui::GetColorU32(grey),
                  shown.c_str());
  return clicked;
}

float SegmentedWidth(const std::vector<std::string> &options) {
  float width = 6.0f;
  for (const std::string &option : options)
    width += ImGui::CalcTextSize(option.c_str()).x + ImGui::GetFontSize() * 1.3f;
  return width;
}

bool Segmented(const char *id, const std::vector<std::string> &options, int *current) {
  ImGui::PushID(id);
  const float height = ImGui::GetFrameHeight();
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 end = {at.x + SegmentedWidth(options), at.y + height};
  const float rounding = ImGui::GetStyle().FrameRounding;
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddRectFilled(at, end, Color(ThemeColor::field), rounding);
  list->AddRect(at, end, Color(ThemeColor::line), rounding);

  bool changed = false;
  float x = at.x + 3.0f;
  for (int i = 0; i < (int)options.size(); i++) {
    const ImVec2 text = ImGui::CalcTextSize(options[i].c_str());
    const float width = text.x + ImGui::GetFontSize() * 1.3f;
    ImGui::SetCursorScreenPos({x, at.y});
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##option", {width, height}) && i != *current) {
      *current = i;
      changed = true;
    }
    ImGui::PopID();
    const bool hovered = ImGui::IsItemHovered();
    if (i == *current)
      list->AddRectFilled({x, at.y + 3.0f}, {x + width, end.y - 3.0f}, Color(ThemeColor::chosen), rounding - 2.0f);
    list->AddText({x + (width - text.x) / 2, at.y + (height - text.y) / 2},
                  Color(i == *current || hovered ? ThemeColor::text : ThemeColor::muted), options[i].c_str());
    Focus(rounding - 2.0f);
    x += width;
  }
  ImGui::PopID();
  // one item for the row around it
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy({end.x - at.x, height});
  return changed;
}

bool Tile(const char *label, bool on, ImVec2 size) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float pad = ImGui::GetFontSize() * 0.75f, wrap = size.x - 2 * pad;
  ImFont *font = ButtonFont();
  ImGui::PushFont(font);
  const ImVec2 text = ImGui::CalcTextSize(label, nullptr, true, wrap);
  ImGui::PopFont();
  size.y = (std::max)(size.y, text.y + 2 * pad);
  const bool clicked = ImGui::InvisibleButton(label, size);
  const bool hovered = ImGui::IsItemHovered();

  const ImVec2 end = {at.x + size.x, at.y + size.y};
  const ImVec4 accent = AccentColor();
  ImVec4 fill = ThemeColor::field;
  if (on)
    fill = {fill.x + (accent.x - fill.x) * 0.24f, fill.y + (accent.y - fill.y) * 0.24f,
            fill.z + (accent.z - fill.z) * 0.24f, 1.0f};
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddRectFilled(at, end, Color(fill), 9.0f);
  list->AddRect(at, end, Color(on || hovered ? accent : ThemeColor::line), 9.0f);
  list->AddText(font, font->FontSize, {at.x + pad, at.y + (size.y - text.y) / 2},
                Color(ThemeColor::text), label, nullptr, wrap);
  Focus(9.0f);
  return clicked;
}

float PinStarWidth() { return ImGui::GetFontSize() * 1.3f; }

bool PinStar(const char *id, bool on, bool shown) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 size = {PinStarWidth(), ImGui::GetFrameHeight()};
  const bool clicked = ImGui::InvisibleButton(id, size);
  const bool hovered = ImGui::IsItemHovered();
  if (shown || on || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible))
    Star(ImGui::GetWindowDrawList(), {at.x + size.x / 2, at.y + size.y / 2}, ImGui::GetFontSize() * 0.45f, on,
         Color(on ? AccentColor() : hovered ? ThemeColor::text : ThemeColor::muted));
  Focus(3.0f);
  return clicked;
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
    list->AddText(ButtonFont(), font, {left + side + font * 0.6f, at.y + (size.y - font) / 2}, color, label);
    list->PopClipRect();
  } else if (hovered) {
    ImGui::SetTooltip("%s", label);
  }
  Focus(8.0f);
  return clicked;
}

bool CrumbLink(const char *label) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 size = ImGui::CalcTextSize(label, nullptr, true);
  const bool clicked = ImGui::InvisibleButton(label, size);
  const bool hovered = ImGui::IsItemHovered();
  ImGui::GetWindowDrawList()->AddText(at, Color(hovered ? ThemeColor::text : ThemeColor::muted), label);
  Focus(2.0f);
  return clicked;
}

bool BackButton() {
  const char *const chevron = "\xE2\x80\xB9";
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 glyph = ImGui::CalcTextSize(chevron);
  const float line = ImGui::GetTextLineHeight();
  const ImVec2 size = {glyph.x + line, line};
  const bool clicked = ImGui::InvisibleButton("##back", size);
  const float rounding = line * 0.3f;
  ImDrawList *list = ImGui::GetWindowDrawList();
  list->AddRectFilled(at, {at.x + size.x, at.y + size.y},
                      Color(ImGui::IsItemHovered() ? ThemeColor::field : ThemeColor::raised), rounding);
  list->AddText({at.x + (size.x - glyph.x) / 2, at.y - 1.0f}, Color(ThemeColor::text), chevron);
  Focus(rounding);
  return clicked;
}

bool FavoriteStar(const char *group, const std::string &name, float height) {
  const ImVec2 size = {ImGui::GetFontSize() * 1.2f, height};
  if (name.empty()) {
    ImGui::Dummy(size);
    return false;
  }
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::PushID(name.c_str());
  const bool clicked = ImGui::InvisibleButton("##favorite", size);
  ImGui::PopID();
  const bool hovered = ImGui::IsItemHovered();
  const bool on = Favorites::Has(group, name);

  Star(ImGui::GetWindowDrawList(), {at.x + size.x / 2, at.y + size.y / 2}, ImGui::GetFontSize() * 0.48f, on,
       Color(on ? AccentColor() : hovered ? ThemeColor::text : ThemeColor::muted));
  Focus(3.0f);
  if (clicked)
    Favorites::Toggle(group, name);
  return clicked;
}

bool PageRow(const char *label) {
  const float font = ImGui::GetFontSize();
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const ImVec2 size = {ImGui::GetContentRegionAvail().x, font * 2.2f};
  const bool clicked = ImGui::InvisibleButton(label, size);
  const bool hovered = ImGui::IsItemHovered();

  ImDrawList *list = ImGui::GetWindowDrawList();
  const ImVec2 end = {at.x + size.x, at.y + size.y};
  list->AddRectFilled(at, end, Color(ThemeColor::raised), size.y / 2);
  if (hovered)
    list->AddRect(at, end, Color(AccentColor()), size.y / 2);
  list->AddText(ButtonFont(), font, {at.x + font, at.y + (size.y - font) / 2}, Color(ThemeColor::text), label);
  list->AddText({end.x - font * 1.4f, at.y + (size.y - font) / 2}, Color(ThemeColor::muted), "\xE2\x80\xBA");
  Focus(size.y / 2);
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

Panel::Panel() {
  ImGuiWindow *window = ImGui::GetCurrentWindow();
  const float pad = ImGui::GetStyle().ItemSpacing.x;
  from = ImGui::GetCursorScreenPos();
  width = ImGui::GetContentRegionAvail().x;
  split.Split(window->DrawList, 2);
  split.SetCurrentChannel(window->DrawList, 1);
  // what stands at the right edge stays inside the frame
  workRight = window->WorkRect.Max.x;
  contentRight = window->ContentRegionRect.Max.x;
  window->WorkRect.Max.x -= pad;
  window->ContentRegionRect.Max.x -= pad;
  ImGui::Indent(pad);
  ImGui::Spacing();
}

Panel::~Panel() {
  ImGuiWindow *window = ImGui::GetCurrentWindow();
  const float pad = ImGui::GetStyle().ItemSpacing.x;
  ImGui::Unindent(pad);
  window->WorkRect.Max.x = workRight;
  window->ContentRegionRect.Max.x = contentRight;
  const ImVec2 to = {from.x + width, ImGui::GetCursorScreenPos().y};
  const float rounding = ImGui::GetStyle().FrameRounding;
  split.SetCurrentChannel(window->DrawList, 0);
  ImVec4 fill = ThemeColor::text;
  fill.w = 0.035f;
  window->DrawList->AddRectFilled(from, to, ImGui::GetColorU32(fill), rounding);
  window->DrawList->AddRect(from, to, Color(ThemeColor::line), rounding);
  split.Merge(window->DrawList);
  ImGui::Spacing();
}

namespace {

// where the list of the page ends, and what stands under it
float listEnd = -1.0f, underList = 0.0f;

} // namespace

float ListHeight(int rows, float row, int least) {
  const float pad = ImGui::GetStyle().WindowPadding.y * 2;
  const float content = rows * row + pad;
  const float room = ImGui::GetWindowHeight() - ImGui::GetCursorPosY() - underList;
  return (std::min)(content, (std::max)((std::min)(rows, least) * row + pad, room));
}

void ListDone() { listEnd = ImGui::GetCursorPosY(); }

void PageDone() {
  underList = listEnd < 0.0f ? 0.0f : ImGui::GetCursorPosY() - listEnd;
  listEnd = -1.0f;
}

void ThinLine() {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float width = ImGui::GetContentRegionAvail().x;
  ImGui::GetWindowDrawList()->AddLine(at, {at.x + width, at.y}, Color(ThemeColor::line));
  ImGui::Dummy({width, 1.0f});
}
