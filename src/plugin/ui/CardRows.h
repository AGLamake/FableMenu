#pragma once
#include "Widgets.h"
#include <functional>
#include <string>

class CThing;

// Rows, buttons and the hint line of a card of the new menu
namespace CardRows {

// before the tab of a card is drawn
void Begin(CThing *thing);
// what the line at the bottom of the card shows
const std::string &HintName();
const std::string &HintText();
// takes the hint when the last item is under the mouse
void Hint(const std::string &name, const std::string &hint);

// the name on the left and the cursor at a control of this width on the right
void Row(const std::string &name, float control);
void EndRow(const std::string &name, const std::string &hint);
bool SwitchLine(const std::string &name, const std::string &hint, bool *on);
// a name and what it is now
void Value(const std::string &name, const std::string &value, const std::string &hint);
// the value at the right of the slider as it is shown there
bool Slider(const std::string &name, const std::string &hint, float *value, float min, float max,
            const char *format, bool typed = false);

// one after another, on a new line when the next does not fit
bool Button(const std::string &label, ButtonLook look, const std::string &hint);
// a button with a chevron for what unfolds below it
bool MoreButton(const std::string &label, bool open, ButtonLook look, const std::string &hint);
void NewLine();
// a titled block in a frame of its own, up to the next heading or EndBlocks
void Heading(const std::string &title);
void EndBlocks();
void Note(const std::string &text);

// the question of a button, kept apart for every thing
std::string Question(const char *what);
void Confirm(const char *what, const std::string &text, const std::string &yes,
             const std::function<void()> &action);
void Ask(const char *what);

} // namespace CardRows
