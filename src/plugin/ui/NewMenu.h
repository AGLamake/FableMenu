#pragma once
#include "LayoutSpec.h"
#include <string>
#include <vector>

// The panel of the new menu: sections on the side, their pages, blocks and a hint line.
// Where things stand is the table in Layout.cpp; functions nobody registered yet
// are not drawn.
namespace NewMenu {

void Draw();
// Registers the functions of all sections, once; the drawing does it too
void Register();
// Shows a page of a section
void Open(const std::string &section, int tab = 0);
// the same by the title of the page
void OpenPage(const std::string &section, const std::string &page);
// "Section > page > page"
std::string PathOf(const LayoutSpec::Section &section, int tab);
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

// The functions last used from the menu, the newest first
const std::vector<std::string> &Recent();
void Used(const std::string &id);
// Opens the page of a function and lights it up
void GoTo(const std::string &id);

// for the rows
void SetHint(const std::string &name, const std::string &hint);
// the same when the last item is under the mouse or focused
void SetHintOnHover(const std::string &name, const std::string &hint);
// call right after the row of a function
void MarkRow(const std::string &id);

} // namespace NewMenu
