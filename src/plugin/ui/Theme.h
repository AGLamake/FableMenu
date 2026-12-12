#pragma once
#include "../../gui/imgui/imgui.h"

// Colours, rounding and fonts of the menu mockup

// the accent the player chose in the settings
ImVec4 AccentColor();
// gold, blue, green, purple
ImVec4 PresetColor(int color);
// text and marks drawn on the accent
ImVec4 OnAccentColor();
void ApplyTheme(ImVec4 accent, float opacity);

// Golos Text for the menu and Alegreya for titles, from the resources of the plugin.
// Called with an empty atlas
void LoadFonts(float scale);
// the name of the open section, the title of a block
ImFont *TitleFont();
ImFont *HeadingFont();

namespace ThemeColor {
const ImVec4 text = {0.937f, 0.914f, 0.855f, 1.0f};
const ImVec4 muted = {0.639f, 0.682f, 0.655f, 1.0f};
const ImVec4 panel = {0.067f, 0.090f, 0.082f, 1.0f};
const ImVec4 field = {0.106f, 0.141f, 0.129f, 1.0f};
const ImVec4 raised = {0.149f, 0.192f, 0.176f, 1.0f};
const ImVec4 line = {0.200f, 0.251f, 0.231f, 1.0f};
// the track of a switch or a slider
const ImVec4 track = {0.239f, 0.290f, 0.271f, 1.0f};
const ImVec4 knob = {0.953f, 0.929f, 0.867f, 1.0f};
} // namespace ThemeColor
