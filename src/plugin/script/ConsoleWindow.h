#pragma once
#include <string>

// The Lua console: output, an input line with history. Drawn with the menu,
// only in developer mode; it never touches the game, it only queues commands.
namespace ConsoleWindow {

bool IsOpen();
// Opens it with the menu, or closes it when it is already on screen
void Toggle(bool menuOpen);
void SetOpen(bool open);
// Opens it with the line ready in the input
void Insert(const std::string &line);
void Draw();
// the files of the scripts folder with Run and Stop
void DrawScripts(float height);

} // namespace ConsoleWindow
