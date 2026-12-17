#pragma once
#include <string>

// The script editor of the menu: a window with the open files in tabs. Drawn
// with the menu, only in developer mode
namespace ScriptEditor {

void Open(const std::string &name);
// a new file in the scripts folder, opened
void New();
// Puts the text at the cursor of the file on screen, false if there is none
bool Insert(const std::string &text);
bool Unsaved(const std::string &name);
// stops the script, takes the file away and closes its tab
void Delete(const std::string &name);
void Draw();

} // namespace ScriptEditor
