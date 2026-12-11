#pragma once
#include "MenuFunction.h"
#include <initializer_list>
#include <string>
#include <vector>

// All functions of the new menu. Sections register theirs once, before the
// menu is drawn; the returned pointers stay valid for the whole game.

// An id that is already taken keeps its first entry
void RegisterFunctions(std::initializer_list<MenuFunction> list);
// nullptr for an id nobody registered
const MenuFunction *FindFunction(const std::string &id);
// in the order of registration
std::vector<const MenuFunction *> AllFunctions();
