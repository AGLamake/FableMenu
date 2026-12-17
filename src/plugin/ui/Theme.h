#pragma once
#include "../../gui/imgui/imgui.h"

// Colours, rounding and fonts of the menu mockup

// the accent the player chose in the settings, or the one the theme insists on
ImVec4 AccentColor();
// gold, blue, green, purple
ImVec4 PresetColor(int color);
// text and marks drawn on the accent
ImVec4 OnAccentColor();
void ApplyTheme(ImVec4 accent, float opacity);

// Golos Text for the menu and Alegreya for titles, from the resources of the plugin,
// unless the theme brings its own. Called with an empty atlas
void LoadFonts(float scale);
// the plain one of the theme editor, null while no theme is being edited
ImFont *EditorFont();
// the name of the open section, the title of a block
ImFont *TitleFont();
ImFont *HeadingFont();
// the letters of buttons and cards
ImFont *ButtonFont();
// the time on the World page, digits only
ImFont *ClockFont();

// those of the standard theme until ApplyTheme takes them from the chosen one
namespace ThemeColor {
extern ImVec4 text, muted, panel, field, raised, line;
// the track of a switch or a slider
extern ImVec4 track, knob;
// the chosen part of a segmented control
extern ImVec4 chosen;
// buttons and questions of what can't be undone
extern ImVec4 dangerText, dangerLine, dangerHover, dangerFill;
} // namespace ThemeColor
