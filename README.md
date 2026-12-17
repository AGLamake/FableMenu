<p align="center">
  <img src=".github/logo.svg" alt="FableMenu" width="260">
</p>

# FableMenu (FRC)

[Русский](README.ru.md)

FableMenu is a menu plugin for Fable: The Lost Chapters on PC. This version includes a Russian translation, support for additional languages, new features and fixes.

Tested with the Steam version.

## Installation

1. Download the latest archive from [Releases](https://github.com/AGLamake/FableMenu/releases).
2. Extract it into the game folder, next to `Fable.exe`.
3. Start the game and press `~` to open the menu.

The game folder contains `FableMenu.asi` and `dinput8.dll`; data, translations, settings and the log are in `FableMenu/`. The archive contains `FableMenu.example.ini` as a reference and does not overwrite your settings.

## Updating from 0.6

Configuration and data files have moved into the `FableMenu/` folder. On the first launch, existing `FableMenu.ini` and `fablemenu_user.ini` next to the game are copied into that folder if the destination files do not already exist. Your original files are kept. Check the settings after updating.

## Language and translations

Choose the language in Settings → Menu → Language. English is built in; other languages are read from `FableMenu/lang/<code>/`.

To add a language, copy `FableMenu/lang/ru/` to a new folder under `FableMenu/lang/`, edit `[Info] name` and translate `lang.ini` and the CSV names. Keep the keys and internal names unchanged. The first line of `lang.ini` should be a comment. Missing interface strings fall back to English.

## Lua scripts

With developer mode on, the Scripts section of the menu has an editor and runs scripts from `FableMenu/scripts`; examples are in `FableMenu/scripts/examples`. Everything a script can do is listed in the [Lua API reference](data/scripts/API.md).

## Troubleshooting

If the menu does not open, check that `FableMenu.asi` and `dinput8.dll` are next to `Fable.exe` and check the menu key in `FableMenu/FableMenu.ini`. Close the menu before loading a save. If the menu disappears while the HUD is hidden, close the menu and turn the HUD back on. The log is `FableMenu/FableMenu.log`.

With dgVoodoo2, put `D3D9.dll` from the `MS/x86` folder of the dgVoodoo2 archive next to `Fable.exe`; the mod files stay where they are. If the menu does not open, look for `No NULLREF device` and `Failed to create D3D9 device` in the log and attach the log to your report. If the menu cursor does not match the pointer, keep the DirectX resolution at `Unforced` in dgVoodooCpl.

## Credits

- [ermaccer](https://github.com/ermaccer) — original FableMenu author
- beqwit and unveler — contributors to the original project
- [FRC](https://fablegame.info/frc_en) — translation and this version

Thanks to Jacks (Egor Sychev), Ivan Vasiljevich, Stanislav Meshkov and OdarenkoAs (Andrey Odarenko) for translation and help with the lists.

## Testers

Faust Faust, Andrey Odarenko, Andrey Andreevich, Asenkor, Jacks (Egor Sychev)
