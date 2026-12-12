#pragma once
#include "../../gui/imgui/imgui.h"

// Controls of the new menu drawn like those of the mockup

// An icon of IconPath.h, size by size pixels
void DrawIcon(ImDrawList *list, const char *name, ImVec2 at, float size, ImU32 color);

float SwitchWidth();
// true when the player flipped it
bool Switch(const char *id, bool *on);
// a pill of a row of filters, true when clicked
bool Chip(const char *label, bool active);
// A number with - and + at its sides, as wide as the next item. True once the
// player is done with a change, value then holds it
bool NumberStepper(const char *id, float *value, float step);
// a slider as wide as the next item, without its own text
bool FilledSlider(const char *id, float *value, float min, float max);

// an entry of the section rail; narrow leaves only the icon and a tooltip
bool RailItem(const char *id, const char *icon, const char *label, bool current, bool narrow);
bool TabItem(const char *label, bool current);
// title of a block that folds, true when clicked
bool FoldHeader(const char *title, bool open);
// a thin line across the window
void ThinLine();
