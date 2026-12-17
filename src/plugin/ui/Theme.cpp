#include "Theme.h"
#include "Themes.h"
#include "../Settings.h"
#include "../../gui/log.h"
#include "../../resource.h"
#include <Windows.h>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace ThemeColor {
ImVec4 text, muted, panel, field, raised, line, track, knob, chosen, dangerText, dangerLine, dangerHover, dangerFill;
} // namespace ThemeColor

namespace {

ImFont *titleFont = nullptr;
ImFont *headingFont = nullptr;
ImFont *clockFont = nullptr;
ImFont *editorFont = nullptr;
ImFont *buttonFont = nullptr;

ImVec4 Faded(ImVec4 color, float alpha) {
  color.w = alpha;
  return color;
}

ImVec4 Mixed(const ImVec4 &from, const ImVec4 &to, float part) {
  return {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part, from.z + (to.z - from.z) * part, 1.0f};
}

const ImWchar latinRanges[] = {0x20,   0xFF,   0x131,  0x131,  0x152,  0x153,  0x2000, 0x206F,
                               0x20AC, 0x20AC, 0x2122, 0x2122, 0x2191, 0x2193, 0x2212, 0x2215, 0};
const ImWchar cyrillicRanges[] = {0x400, 0x45F, 0x490, 0x491, 0x4B0, 0x4B1, 0x2116, 0x2116, 0};

// The bytes stay mapped as long as the plugin, the atlas does not own them
bool AddFile(int resource, float size, ImFontConfig &config, const ImWchar *ranges, ImFont **font) {
  const HMODULE module = reinterpret_cast<HMODULE>(&__ImageBase);
  const HRSRC found = FindResourceA(module, MAKEINTRESOURCEA(resource), MAKEINTRESOURCEA(10) /* RT_RCDATA */);
  const HGLOBAL loaded = found ? LoadResource(module, found) : nullptr;
  void *data = loaded ? LockResource(loaded) : nullptr;
  if (!data) {
    LogError("Font resource %d is missing", resource);
    return false;
  }
  ImFont *added = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data, (int)SizeofResource(module, found), size,
                                                             &config, ranges);
  if (font && !config.MergeMode)
    *font = added;
  return added != nullptr;
}

// Latin letters first, the Cyrillic ones are merged into the same font
ImFont *AddFont(int latin, int cyrillic, float size) {
  ImFontConfig config;
  config.FontDataOwnedByAtlas = false;
  config.PixelSnapH = true;
  // large letters are sharp enough, oversampling them only grows the atlas
  config.OversampleH = size > 32.0f ? 1 : 2;
  config.OversampleV = 1;
  ImFont *font = nullptr;
  if (!AddFile(latin, size, config, latinRanges, &font))
    return ImGui::GetIO().Fonts->AddFontDefault();
  config.MergeMode = true;
  AddFile(cyrillic, size, config, cyrillicRanges, nullptr);
  return font;
}

// The font of the theme with the built in one merged behind it, which gives the
// letters it lacks
ImFont *AddThemed(const std::string &file, int latin, int cyrillic, float size) {
  const std::vector<unsigned char> *data = file.empty() ? nullptr : Themes::Font(file);
  if (!data)
    return AddFont(latin, cyrillic, size);
  static ImVector<ImWchar> ranges;
  ranges.clear();
  for (const ImWchar *range : {latinRanges, cyrillicRanges})
    for (; *range; ++range)
      ranges.push_back(*range);
  ranges.push_back(0);
  ImFontConfig config;
  config.FontDataOwnedByAtlas = false;
  config.PixelSnapH = true;
  config.OversampleH = size > 32.0f ? 1 : 2;
  config.OversampleV = 1;
  ImFont *font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
      const_cast<unsigned char *>(data->data()), static_cast<int>(data->size()), size, &config, ranges.Data);
  if (!font)
    return AddFont(latin, cyrillic, size);
  config.MergeMode = true;
  AddFile(latin, size, config, latinRanges, nullptr);
  AddFile(cyrillic, size, config, cyrillicRanges, nullptr);
  return font;
}

struct Standard {
  ImVec4 *to;
  ImU32 color;
};

void TakeColors() {
  using namespace ThemeColor;
  // in the order of ThemeSpec::Color
  const Standard colors[] = {
      {&text, IM_COL32(239, 233, 218, 255)},     {&muted, IM_COL32(163, 174, 167, 255)},
      {&panel, IM_COL32(17, 23, 21, 255)},       {&field, IM_COL32(27, 36, 33, 255)},
      {&raised, IM_COL32(38, 49, 45, 255)},      {&line, IM_COL32(51, 64, 59, 255)},
      {&track, IM_COL32(61, 74, 69, 255)},       {&knob, IM_COL32(243, 237, 221, 255)},
      {&chosen, IM_COL32(70, 85, 79, 255)},      {&dangerText, IM_COL32(240, 165, 151, 255)},
      {&dangerLine, IM_COL32(122, 66, 56, 255)}, {&dangerHover, IM_COL32(74, 39, 33, 255)},
      {&dangerFill, IM_COL32(58, 33, 28, 255)}};
  const ThemeSpec::Theme &theme = Themes::Current();
  for (int i = 0; i < ThemeSpec::accent; i++) {
    const float *own = theme.color[i];
    *colors[i].to = theme.hasColor[i] ? ImVec4(own[0], own[1], own[2], own[3])
                                      : ImGui::ColorConvertU32ToFloat4(colors[i].color);
  }
}

} // namespace

ImVec4 PresetColor(int color) {
  static const ImU32 colors[] = {IM_COL32(220, 174, 102, 255), IM_COL32(98, 174, 232, 255),
                                 IM_COL32(121, 198, 124, 255), IM_COL32(185, 138, 230, 255)};
  return ImGui::ColorConvertU32ToFloat4(colors[color >= 0 && color < 4 ? color : 0]);
}

ImVec4 AccentColor() {
  const ThemeSpec::Theme &theme = Themes::Current();
  if (theme.hasColor[ThemeSpec::accent]) {
    const float *own = theme.color[ThemeSpec::accent];
    return {own[0], own[1], own[2], 1.0f};
  }
  if (SettingsMgr->iMenuColor == 4)
    return {SettingsMgr->customMenuColor[0], SettingsMgr->customMenuColor[1], SettingsMgr->customMenuColor[2], 1.0f};
  return PresetColor(SettingsMgr->iMenuColor);
}

ImVec4 OnAccentColor() {
  const ImVec4 accent = AccentColor();
  const float light = 0.299f * accent.x + 0.587f * accent.y + 0.114f * accent.z;
  return light > 0.45f ? ImVec4(0.090f, 0.075f, 0.043f, 1.0f) : ThemeColor::text;
}

void ApplyTheme(ImVec4 accent, float opacity) {
  TakeColors();
  using namespace ThemeColor;
  const float *size = Themes::Current().size;
  ImGuiStyle &style = ImGui::GetStyle();
  style.WindowRounding = size[ThemeSpec::windowRounding];
  style.ChildRounding = size[ThemeSpec::windowRounding];
  style.PopupRounding = size[ThemeSpec::windowRounding];
  style.FrameRounding = size[ThemeSpec::frameRounding];
  style.GrabRounding = size[ThemeSpec::frameRounding];
  style.TabRounding = size[ThemeSpec::tabRounding];
  style.ScrollbarRounding = size[ThemeSpec::tabRounding];
  style.ScrollbarSize = size[ThemeSpec::scrollbarSize];
  style.FrameBorderSize = size[ThemeSpec::border];
  style.PopupBorderSize = size[ThemeSpec::border];
  style.ItemSpacing = ImVec2(size[ThemeSpec::spacingX], size[ThemeSpec::spacingY]);
  style.FramePadding = ImVec2(size[ThemeSpec::paddingX], size[ThemeSpec::paddingY]);
  style.WindowPadding = ImVec2(size[ThemeSpec::windowPaddingX], size[ThemeSpec::windowPaddingY]);

  ImVec4 *colors = style.Colors;
  colors[ImGuiCol_Text] = text;
  colors[ImGuiCol_TextDisabled] = muted;
  colors[ImGuiCol_WindowBg] = Faded(panel, opacity);
  colors[ImGuiCol_PopupBg] = Faded(field, 0.98f);
  colors[ImGuiCol_Border] = line;
  colors[ImGuiCol_FrameBg] = field;
  colors[ImGuiCol_FrameBgHovered] = raised;
  colors[ImGuiCol_FrameBgActive] = raised;
  colors[ImGuiCol_TitleBg] = field;
  colors[ImGuiCol_TitleBgActive] = raised;
  colors[ImGuiCol_TitleBgCollapsed] = Faded(field, 0.8f);
  colors[ImGuiCol_MenuBarBg] = field;
  colors[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
  colors[ImGuiCol_ScrollbarGrab] = track;
  colors[ImGuiCol_ScrollbarGrabHovered] = Mixed(track, text, 0.15f);
  colors[ImGuiCol_ScrollbarGrabActive] = Mixed(track, text, 0.25f);
  colors[ImGuiCol_CheckMark] = accent;
  colors[ImGuiCol_SliderGrab] = accent;
  colors[ImGuiCol_SliderGrabActive] = Mixed(accent, text, 0.3f);
  colors[ImGuiCol_Button] = raised;
  colors[ImGuiCol_ButtonHovered] = Mixed(raised, accent, 0.30f);
  colors[ImGuiCol_ButtonActive] = Mixed(raised, accent, 0.50f);
  colors[ImGuiCol_Header] = Faded(accent, 0.22f);
  colors[ImGuiCol_HeaderHovered] = Faded(accent, 0.32f);
  colors[ImGuiCol_HeaderActive] = Faded(accent, 0.45f);
  colors[ImGuiCol_Separator] = line;
  colors[ImGuiCol_SeparatorHovered] = Faded(accent, 0.6f);
  colors[ImGuiCol_SeparatorActive] = accent;
  colors[ImGuiCol_ResizeGrip] = Faded(accent, 0.25f);
  colors[ImGuiCol_ResizeGripHovered] = Faded(accent, 0.6f);
  colors[ImGuiCol_ResizeGripActive] = accent;
  colors[ImGuiCol_Tab] = field;
  colors[ImGuiCol_TabHovered] = Mixed(raised, accent, 0.45f);
  colors[ImGuiCol_TabActive] = Mixed(raised, accent, 0.35f);
  colors[ImGuiCol_TabUnfocused] = field;
  colors[ImGuiCol_TabUnfocusedActive] = raised;
  colors[ImGuiCol_TextSelectedBg] = Faded(accent, 0.35f);
  colors[ImGuiCol_NavHighlight] = accent;
}

void LoadFonts(float scale) {
  editorFont = nullptr;
  const ThemeSpec::Theme &theme = Themes::Current();
  const auto pixels = [&theme, scale](int size) { return (float)(int)(theme.size[size] * scale); };
  AddThemed(theme.textFont, IDR_FONT_TEXT_LATIN, IDR_FONT_TEXT_CYRILLIC, pixels(ThemeSpec::fontText));
  buttonFont = AddThemed(theme.buttonFont, IDR_FONT_MEDIUM_LATIN, IDR_FONT_MEDIUM_CYRILLIC, pixels(ThemeSpec::fontText));
  headingFont = AddThemed(theme.titleFont, IDR_FONT_TITLE_LATIN, IDR_FONT_TITLE_CYRILLIC, pixels(ThemeSpec::fontHeading));
  titleFont = AddThemed(theme.titleFont, IDR_FONT_TITLE_LATIN, IDR_FONT_TITLE_CYRILLIC, pixels(ThemeSpec::fontTitle));
  static const ImWchar digits[] = {'0', ':', 0};
  ImFontConfig config;
  config.FontDataOwnedByAtlas = false;
  config.PixelSnapH = true;
  config.OversampleH = 1;
  AddFile(IDR_FONT_TITLE_LATIN, pixels(ThemeSpec::fontClock), config, digits, &clockFont);
  // the editor stays readable whatever the theme brings
  if (Themes::Previewing())
    editorFont = AddFont(IDR_FONT_TEXT_LATIN, IDR_FONT_TEXT_CYRILLIC,
                         (float)(int)(ThemeSpec::Info(ThemeSpec::fontText).standard * scale));
}

ImFont *EditorFont() { return editorFont; }

ImFont *TitleFont() { return titleFont ? titleFont : ImGui::GetFont(); }

ImFont *HeadingFont() { return headingFont ? headingFont : ImGui::GetFont(); }

ImFont *ButtonFont() { return buttonFont ? buttonFont : ImGui::GetFont(); }

ImFont *ClockFont() { return clockFont ? clockFont : ImGui::GetFont(); }
