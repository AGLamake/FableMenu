#pragma once

// The Lua console: output, an input line with history. Drawn with the menu,
// only in developer mode; it never touches the game, it only queues commands.
namespace ConsoleWindow {

bool IsOpen();
// Opens it with the menu, or closes it when it is already on screen
void Toggle(bool menuOpen);
void SetOpen(bool open);
void Draw();

} // namespace ConsoleWindow
