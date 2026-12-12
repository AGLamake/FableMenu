#pragma once
#include <string>

// The window that says where each function of the tabbed menu went
void ToggleMovedWindow();
// True when a new place was clicked, id is the function to go to
bool DrawMovedWindow(bool developer, std::string &id);
