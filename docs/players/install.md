# Installing FableMenu

[Русский](install.ru.md)

FableMenu works with Fable: The Lost Chapters for PC and is tested with the Steam version.

## Steps

1. Download the latest `FableMenu-<version>.zip` from [Releases](https://github.com/AGLamake/FableMenu/releases).
2. Open the game folder. In Steam: right-click the game → Manage → Browse local files.
3. Extract the whole archive there, next to `Fable.exe`, and agree to replace files if asked.

Start the game and press `~` to open or close the menu.

<!-- Screenshot: docs/images/install-folder.png -->

## What is in the archive

| File | What it is |
|---|---|
| `dinput8.dll` | [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/), loads the plugin |
| `FableMenu.asi` | the menu itself |
| `FableMenu.ini` | settings: menu key, free camera keys, windowed mode |
| `fablemenu_lang.ini` | interface translation |
| `*.csv` | translated lists: objects (`obj.csv`), creatures (`crt.csv`), buildings, factions and others |

All files must be in the game root, not in a subfolder.

## Settings

`FableMenu.ini` is a text file. The most useful options:

- `iMenuOpenKey` — key that opens the menu, as a [virtual key code](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes)
  (`0xC0` is `~`).
- `iFreeCameraKey*` — free camera keys (numpad by default).
- `bUseBuiltInWindowedMode`, `iDefaultXRes`, `iDefaultYRes` — windowed mode.

## Updating

Extract the new archive over the old files. If you edited `FableMenu.ini`, keep your copy and do not replace it.

## Removing

Delete `FableMenu.asi`, `FableMenu.ini`, `fablemenu_lang.ini` and the CSV files from the archive. Delete
`dinput8.dll` only if no other mods use it.

## Problems

- **The menu does not open.** Check that `dinput8.dll` and `FableMenu.asi` are next to `Fable.exe`, and that
  the menu key in `FableMenu.ini` is the one you press.
- **The menu is in English.** `fablemenu_lang.ini` is missing or not in the game root. Sometimes the translation
  stops loading — restart the game.
- **The game crashes when loading a save.** Close the menu before loading.
- **The menu disappears with the HUD hidden.** Close the menu and turn "Display HUD" back on.
