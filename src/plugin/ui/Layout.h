#pragma once
#include "LayoutSpec.h"

// Sections, tabs and blocks of the new menu, read once
const std::vector<LayoutSpec::Section> &MenuLayout();
// The table itself, for the checks
extern const char *const menuLayoutText;
