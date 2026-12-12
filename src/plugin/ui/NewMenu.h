#pragma once
#include <string>
#include <vector>

// The panel of the new menu: sections on the side, tabs, blocks and a hint line.
// Where things stand is the table in Layout.cpp; functions nobody registered yet
// are not drawn.
namespace NewMenu {

void Draw();
// Shows a tab of a section
void Open(const std::string &section, int tab = 0);
// Scrolls to a function of the open section and lights it up for a moment
void Flash(const std::string &id);
// the function being shown to the player, a block may have to unfold it
bool Flashing(const std::string &id);
// What the line at the bottom says now
const char *HoveredHint();

// The functions shown on Home
const std::vector<std::string> &Pins();
bool IsPinned(const std::string &id);
void PinOrUnpin(const std::string &id);

// for the rows
void SetHint(const std::string &name, const std::string &hint);
// call right after the row of a function
void MarkRow(const std::string &id);

} // namespace NewMenu
