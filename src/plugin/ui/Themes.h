#pragma once
#include "ThemeDraft.h"
#include "../../gui/imgui/imgui.h"
#include <d3d9.h>
#include <string>
#include <vector>

// Looks of the menu: folders of FableMenu\themes with a theme.ini, pictures and
// fonts. The standard one is built into the plugin and has no folder.
namespace Themes {

struct Entry {
  // the folder, what the settings keep
  std::string folder;
  std::string name;
};

// the folders that have a theme.ini, read again every few seconds
const std::vector<Entry> &List();

// Reads the theme of the settings. Between two frames: the pictures and fonts of
// the old one are dropped. The fonts are to be loaded again after it
void Load(IDirect3DDevice9 *device);
// the standard one if there is no other or it can't be read
const ThemeSpec::Theme &Current();

// the bytes of a font of the theme, null for the built in one
const std::vector<unsigned char> *Font(const std::string &file);
// for a font the builder refused
void DropFonts();

struct Picture {
  IDirect3DTexture9 *texture = nullptr;
  float width = 0, height = 0;
  explicit operator bool() const { return texture != nullptr; }
};
// of the theme, or themes\logo.png
Picture Logo();
Picture Header();
// icons\<name>.png, in place of the built in drawing of that name
Picture Icon(const char *name);


// What the editor tries on the menu in place of the theme of the settings, the
// files are full paths. Null ends it. Colors and sizes are there at once, the
// files after a reload
void Preview(const ThemeDraft::Draft *draft);
bool Previewing();

// a theme to edit, empty for the standard one
ThemeDraft::Draft Open(const std::string &folder);
bool Exists(const std::string &folder);
// Copies what the draft takes from elsewhere into themes\<folder>. The key of
// [NewMenu] that tells what went wrong, or null
const char *Save(const ThemeDraft::Draft &draft, const std::string &folder);

enum class Asset { Font, Picture, Icon };
// a font the menu can be built with, or a picture it can show
bool Usable(const std::string &path, Asset asset);
// files to choose from: those of the themes and the fonts of Windows. Icons only
// of that name
std::vector<std::string> Files(Asset asset, const std::string &icon = std::string());
// what Files leaves out of the path to make it short
std::string ShortName(const std::string &path);

} // namespace Themes
