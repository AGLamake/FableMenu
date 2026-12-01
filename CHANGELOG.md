# Changelog

## Unreleased

- Repository restructured: sources in `src/`, lists in `data/`, interface strings in `lang/`, docs in `docs/`.
- Builds with Visual Studio 2026 (toolset v145).
- Build script `tools/build.ps1`, release packaging `tools/package.py`.
- Checks for CSV lists and interface strings (`tools/check_data.py`, `tools/check_lang.py`) with tests.
- GitHub Actions: build and checks on push and pull requests, draft release with an archive on a `v*` tag.
- README in English and Russian, contributing guide, installation guide.
- Region object search and fixes in `Thing`, `World` and `IniReader`.
- Only `dinput8.dll` and `FableMenu.asi` stay in the game folder; settings, log, lists and translations moved to
  `FableMenu\`. Settings of an older version are copied there on first start.
- Translations are folders `FableMenu\lang\<code>\` (`lang.ini` + translated lists); the menu offers every
  folder it finds next to the built-in English. Lists are split into shared data (`FableMenu\data\`, ids and
  crash flags) and per-language names.
- Log levels; `bDetailedLog` in `FableMenu.ini` turns on debug messages.
- Objects marked as crashing the game can't be spawned; case-insensitive search in lists for Cyrillic.
- Free camera keys default to the numpad when `FableMenu.ini` is missing.

## 0.6.1 (FRC)

Based on ermaccer/FableMenu with the upstream changes by beqwit and unveler (up to November 2025).

- Russian translation of the interface (`fablemenu_lang.ini`).
- Translated lists of objects and creatures (`obj.csv`, `crt.csv`) and of buildings, brains, attack types,
  holy sites, factions, creature animations and modes, player modes and expressions.
- Custom translations for the interface and lists can be loaded from files in the game folder.
- Object and creature spawning tabs merged into one view that changes with the selected list.
- Several objects or creatures can be spawned at once.
- Entries known to crash the game are marked and cannot be spawned.
