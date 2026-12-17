#pragma once
#include "MenuFunction.h"
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

// How a function is shown. Row: name on the left, its control on the right.
// Control: only the control, as wide as the next item. Small: a small button.
// Tile: a card of the home page as wide as the next item. Day, Moral: the slider
// of the time of day and of morality, over the whole width
enum class RowLook { Row, Control, Small, Tile, Day, Moral };

void DrawRow(const MenuFunction &fn, RowLook look = RowLook::Row);

// Buttons one after another on the same lines, with their questions under them
void DrawButtons(const std::vector<const MenuFunction *> &buttons, RowLook look = RowLook::Row);
void DrawButtons(std::initializer_list<const char *> ids);

// A switch row of something that has no function of its own, such as a villager.
// True when the player flipped it
bool SwitchRow(const std::string &name, const std::string &note, bool *on);

// For a row that draws its control itself: the name, then the cursor where a
// control of this width goes
void RowLabel(const MenuFunction &fn, float control);

// What to ask before the function now, empty if nothing, and what the answer
// "do not ask again" is kept under
std::string QuestionOf(const MenuFunction &fn);
std::string QuestionKind(const MenuFunction &fn);

// The question of a dangerous action, in the menu under its row. Nothing is drawn
// unless AskConfirm was called with this id
void DrawConfirm(const char *id, const char *text, const std::function<void()> &yes,
                 const char *yesLabel = nullptr, const char *kind = nullptr);
void AskConfirm(const std::string &id);
void CancelConfirm();
