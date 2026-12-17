#pragma once
#include "MenuFunction.h"
#include <string>

// Keys for the functions of the menu: any toggle or button. A function that has
// a hotkey of its own in the Hotkeys section of FableMenu.ini keeps it there;
// the others are kept as sFunctionKeys of that section.
namespace FunctionKeys {

// a toggle or a button
bool Bindable(const MenuFunction &fn);
// 0 for none
int KeyOf(const std::string &id);
// Gives the key to the function, 0 takes it away. Says why if the key is taken
bool Assign(const std::string &id, int key);
// Waits for the next key and gives it to the function; Esc gives up
void Listen(const std::string &id);
void Cancel();
bool Capturing();
// takes every key given to the functions away
void ClearAll();

// Whether a function (but one of the old hotkeys) has this key; any thread
bool Uses(int key);
// A key was pressed; any thread. The function runs later, from Update
void OnKey(int key);

// Every frame: runs the functions of the keys pressed, waits for a key,
// asks the question of a dangerous one
void Update(bool menuOpen);
// The functions that were given a key, with their keys, for the settings page
void DrawList();

} // namespace FunctionKeys
