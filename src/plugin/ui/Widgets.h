#pragma once
#include <string>
#include <vector>
#include "../../gui/imgui/imgui.h"
#include "Theme.h"

// Controls of the new menu drawn like those of the mockup

// An icon of IconPath.h, size by size pixels
void DrawIcon(ImDrawList *list, const char *name, ImVec2 at, float size, ImU32 color);

float SwitchWidth();
// true when the player flipped it
bool Switch(const char *id, bool *on);
// a pill of a row of filters, true when clicked
bool Chip(const char *label, bool active, const ImVec4 &idle = ThemeColor::muted);
// A number with - and + at its sides, as wide as the next item. True once the
// player is done with a change, value then holds it
bool NumberStepper(const char *id, float *value, float step);
// a slider as wide as the next item, without its own text. Typed, Ctrl+click
// enters any number
bool FilledSlider(const char *id, float *value, float min, float max, bool typed = false);

// a colour of a slider track, at is from 0 to 1
struct GradientStop {
  float at;
  ImU32 color;
};
// a thick track of colours in place of the filled one, sizes are in font heights
bool GradientSlider(const char *id, float *value, float min, float max, const GradientStop *stops, int count,
                    float track, float knob);
// a thin bar of health and the like, part is from 0 to 1
void Bar(float part, const ImVec4 &color, ImVec2 size);

enum class ButtonLook { Plain, Primary, Danger, Small, Active };
bool StyledButton(const char *label, ButtonLook look, ImVec2 size = {0.0f, 0.0f});
float ButtonWidth(const char *label, ButtonLook look);
// a plain button with the letters of the mockup's buttons
bool MenuButton(const char *label, ImVec2 size = {0.0f, 0.0f});
// the next item stays on this line if it fits
void FlowNext(float width);
// the text cut with dots to fit the width, in the font now in use
std::string FitText(const std::string &text, float width);
// A button with a name and, after it, a note in grey. The note is cut so that
// the button is no wider than room; with room 0 it is shown whole
float NamedButtonWidth(const std::string &name, const std::string &note, float room);
bool NamedButton(const char *id, const std::string &name, const std::string &note, ButtonLook look, float room);

// a few choices side by side, the chosen one is raised
float SegmentedWidth(const std::vector<std::string> &options);
bool Segmented(const char *id, const std::vector<std::string> &options, int *current);
// a card of the home page, lit when on
bool Tile(const char *label, bool on, ImVec2 size);
// the star that pins a toggle to the home page. Not shown it only takes the room
float PinStarWidth();
bool PinStar(const char *id, bool on, bool shown);

// A framed panel behind everything drawn while it lives
class Panel {
public:
  Panel();
  ~Panel();
  Panel(const Panel &) = delete;
  Panel &operator=(const Panel &) = delete;

private:
  ImDrawListSplitter split;
  ImVec2 from;
  float width, workRight, contentRight;
};

// an entry of the section rail; narrow leaves only the icon and a tooltip
bool RailItem(const char *id, const char *icon, const char *label, bool current, bool narrow);
// title of a block that folds, true when clicked
bool FoldHeader(const char *title, bool open);
// a thin line across the window
void ThinLine();

// The height of a long list: it reaches the bottom of the page, and what comes
// after it stays in sight. Never taller than its rows, never shorter than a few
float ListHeight(int rows, float row, int least = 8);
// right after the list, and at the end of the page
void ListDone();
void PageDone();
// A row that opens another page
bool PageRow(const char *label);
// A step of the way to the page, plain text
bool CrumbLink(const char *label);
// The way back, beside the title of the page
bool BackButton();
// The mark of a favorite at the start of a row of a list, true if it was
// clicked. Without a name it only takes the room
bool FavoriteStar(const char *group, const std::string &name, float height);
