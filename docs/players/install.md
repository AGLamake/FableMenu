# Installing FableMenu

[Русский](install.ru.md)

FableMenu works with Fable: The Lost Chapters for PC and is tested with the Steam version.

## Steps

1. Download the latest `FableMenu-<version>.zip` from [Releases](https://github.com/AGLamake/FableMenu/releases).
2. Open the game folder. In Steam: right-click the game → Manage → Browse local files.
3. Extract the whole archive there, next to `Fable.exe`, and agree to replace files if asked.

Start the game and press `~` to open or close the menu.

<!-- Screenshot: docs/images/install-folder.png -->

## What goes where

Only two files go to the game folder, the rest is in the `FableMenu` folder:

```
Fable The Lost Chapters\
  dinput8.dll                  Ultimate ASI Loader, loads the plugin
  FableMenu.asi                the menu itself
  FableMenu\
    FableMenu.example.ini      all settings with comments (not read by the menu)
    FableMenu.ini              your settings, made by the menu or by you
    user.ini                   settings changed in the menu, chosen language
    FableMenu.log              log
    data\                      lists of objects, creatures etc.
    lang\ru\                   Russian translation (interface and lists)
```

[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/) only loads plugins from the game folder
(or `scripts\` / `plugins\`), so `FableMenu.asi` has to stay next to `Fable.exe`.

## Language

Settings → Menu → Language. English is built in; every folder in `FableMenu\lang\` with a `lang.ini` is a
language. The choice is saved in `user.ini` and applied at once.

To make your own translation, copy `FableMenu\lang\ru` to a new folder (for example `FableMenu\lang\de`), set the
language name in `lang.ini` → `[Info] name=` and translate the texts. Lists you don't translate show the game's
internal names. Details: [CONTRIBUTING.md](../../CONTRIBUTING.md#translations).

## Settings

Copy `FableMenu\FableMenu.example.ini` to `FableMenu\FableMenu.ini` and edit it, or let the menu create it when
you save settings. The most useful options:

- `iMenuOpenKey` — key that opens the menu, as a [virtual key code](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes)
  (`0xC0` is `~`).
- `iFreeCameraKey*` — free camera keys (numpad by default).
- `bUseBuiltInWindowedMode`, `iDefaultXRes`, `iDefaultYRes` — windowed mode.
- `bDetailedLog` — `true` also writes debug messages to `FableMenu.log`. Turn it on when reporting a problem.

## Updating

Extract the new archive over the old files. Your `FableMenu\FableMenu.ini` and `FableMenu\user.ini` are not in the
archive, so your settings stay.

**From a version that kept its files in the game folder** (before 2026-12): extract the archive, start the game
once — the menu copies your old `FableMenu.ini` and `fablemenu_user.ini` into `FableMenu\`. Then delete the old
files from the game folder: `FableMenu.ini`, `fablemenu_user.ini`, `fablemenu_lang.ini`, `fablemenu_log.txt` and
the lists `attack.csv`, `brain.csv`, `building.csv`, `creature_animations.csv`, `creature_modes.csv`, `crt.csv`,
`expressions.csv`, `factions.csv`, `holysites.csv`, `obj.csv`, `player_modes.csv`, `quests.csv`, `weapons.csv`.
The menu no longer reads them.

## Removing

Delete `FableMenu.asi` and the `FableMenu` folder. Delete `dinput8.dll` only if no other mods use it.

## Problems

- **The menu does not open.** Check that `dinput8.dll` and `FableMenu.asi` are next to `Fable.exe`, and that
  the menu key in `FableMenu\FableMenu.ini` is the one you press.
- **The menu is in English.** Choose the language in Settings → Menu → Language. If it is not in the list, the
  `FableMenu\lang\<code>\lang.ini` file is missing.
- **Lists show internal names (`OBJECT_…`).** The language has no list files in `FableMenu\lang\<code>\`, or
  `FableMenu\data\` is missing.
- **The game crashes when loading a save.** Close the menu before loading.
- **The menu disappears with the HUD hidden.** Close the menu and turn "Display HUD" back on.
- **Something else.** Turn on `bDetailedLog`, repeat the problem and attach `FableMenu\FableMenu.log`.
