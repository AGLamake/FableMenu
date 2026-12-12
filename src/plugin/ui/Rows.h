#pragma once
#include "MenuFunction.h"
#include <functional>

// One function of the new menu as a row: name on the left, its control on the right
void DrawRow(const MenuFunction &fn);

// For a row that draws its control itself: the name, then the cursor where a
// control of this width goes
void RowLabel(const MenuFunction &fn, float control);

// The question of a dangerous action, in the menu under its row. Nothing is drawn
// unless AskConfirm was called with this id
void DrawConfirm(const char *id, const char *text, const std::function<void()> &yes);
void AskConfirm(const std::string &id);
void CancelConfirm();
