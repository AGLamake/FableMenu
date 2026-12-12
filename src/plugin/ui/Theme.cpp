#include "Theme.h"
#include "../Settings.h"
#include "../../gui/log.h"
#include "../../resource.h"
#include <Windows.h>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace {

ImFont *titleFont = nullptr;
ImFont *headingFont = nullptr;

ImVec4 Faded(ImVec4 color, float alpha) {
  color.w = alpha;
  return color;
}

ImVec4 Mixed(const ImVec4 &from, const ImVec4 &to, float part) {
  return {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part, from.z + (to.z - from.z) * part, 1.0f};
}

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
  static const ImWchar latinRanges[] = {0x20,   0xFF,   0x131,  0x131,  0x152,  0x153,  0x2000, 0x206F,
                                        0x20AC, 0x20AC, 0x2122, 0x2122, 0x2191, 0x2193, 0x2212, 0x2215, 0};
  static const ImWchar cyrillicRanges[] = {0x400, 0x45F, 0x490, 0x491, 0x4B0, 0x4B1, 0x2116, 0x2116, 0};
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

} // namespace

ImVec4 PresetColor(int color) {
  static const ImU32 colors[] = {IM_COL32(220, 174, 102, 255), IM_COL32(98, 174, 232, 255),
                                 IM_COL32(121, 198, 124, 255), IM_COL32(185, 138, 230, 255)};
  return ImGui::ColorConvertU32ToFloat4(colors[color >= 0 && color < 4 ? color : 0]);
}

ImVec4 AccentColor() {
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
  using namespace ThemeColor;
  ImGuiStyle &style = ImGui::GetStyle();
  style.WindowRounding = 8.0f;
  style.ChildRounding = 8.0f;
  style.PopupRounding = 8.0f;
  style.FrameRounding = 7.0f;
  style.GrabRounding = 7.0f;
  style.TabRounding = 6.0f;
  style.ScrollbarRounding = 6.0f;
  style.ScrollbarSize = 11.0f;
  style.FrameBorderSize = 1.0f;
  style.PopupBorderSize = 1.0f;
  style.ItemSpacing = ImVec2(8, 7);
  style.FramePadding = ImVec2(9, 5);
  style.WindowPadding = ImVec2(12, 10);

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
  AddFont(IDR_FONT_TEXT_LATIN, IDR_FONT_TEXT_CYRILLIC, (float)(int)(16.0f * scale));
  headingFont = AddFont(IDR_FONT_TITLE_LATIN, IDR_FONT_TITLE_CYRILLIC, (float)(int)(20.0f * scale));
  titleFont = AddFont(IDR_FONT_TITLE_LATIN, IDR_FONT_TITLE_CYRILLIC, (float)(int)(24.0f * scale));
}

ImFont *TitleFont() { return titleFont ? titleFont : ImGui::GetFont(); }

ImFont *HeadingFont() { return headingFont ? headingFont : ImGui::GetFont(); }
