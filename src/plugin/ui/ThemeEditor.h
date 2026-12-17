#pragma once

// A window where a theme of the menu is put together, the menu shows it as it
// is changed. Drawn with the menu
namespace ThemeEditor {

// starts from the theme of the settings
void Open();
// drops what was not saved
void Close();
void Draw();

} // namespace ThemeEditor
