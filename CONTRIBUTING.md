# Contributing

## Branches

- `dev` — work in progress, all changes go here.
- `master` — releases only.

## Building

Requirements: Visual Studio 2026 or Build Tools with the "Desktop development with C++" workload, Python 3.10+.

```powershell
powershell -ExecutionPolicy Bypass -File tools/build.ps1
```

The script finds MSBuild through `vswhere` and builds `FableMenu.sln` (Release, x86) into
`build/Release/FableMenu.asi`. The project uses toolset `v145`; if it is not installed, the newest available
toolset is used instead. Options: `-Configuration Debug`, `-Toolset v143`.

To test, copy `FableMenu.asi` into the game folder (back up the installed one first).

Release archives are built by CI on a `v*` tag (`tools/package.py`).

## Checks

```powershell
python -m pip install -r tools/requirements-dev.txt
python -m pytest tools/tests -q
python tools/check_data.py data --lang lang --src src
python tools/check_lang.py lang --src src
```

- `check_data.py` — CSV lists: UTF-8, the same number of columns in every row, unique integer ids,
  non-empty internal names, flags 0/1. With `--lang` the translated lists are checked against the data (unknown or
  repeated names, empty translations); with `--src` lists that index arrays in the code are checked against them.
- `check_lang.py` — interface strings: no duplicate keys; with several languages, missing or extra keys and
  mismatched `%d`/`%s` placeholders. With `--src src` every file is also checked against the code: each key
  read by `GetLang().ReadString` must be in the file, keys the code never reads are reported, and placeholders
  must match the English default.

The same checks run in GitHub Actions on every push and pull request to `dev` and `master`.

## Code style

- Follow the style of the surrounding code. `.clang-format` (LLVM, 2 spaces) is for the lines you change —
  do not reformat whole files.
- `src/minhook/` and `src/gui/imgui/` are third-party code, leave them as is.
- Keep comments short and in English.
- Game files (exe, PDB, `text.big`, etc.) must not be committed.

## Commits

Conventional style, short subject:

```
feat(area): what was added
fix(area): what was fixed
docs: what was documented
```

`area` is the part of the project: `lang`, `data`, `tools`, `build`, `core`, `docs`…

## Translations

English is built into the code. Every other language is a folder `lang/<code>/` (in the game:
`FableMenu\lang\<code>\`), and the menu offers every folder it finds:

- `lang/<code>/lang.ini` — interface strings. `[Info] name=` is the language name shown in the menu. Sections in
  `[brackets]`, `key=value`, lines starting with `;` are comments (the English original is kept there). Keep a
  comment as the first line: with a UTF-8 BOM Windows does not see a section on line 1. A missing key falls back
  to the built-in English text.
- `lang/<code>/<list>.csv` — translated names of objects, creatures, buildings, factions etc.:

  ```
  InternalName,TranslatedName[,Note]
  ```

  A name missing from the file is shown as its internal name.

The data shared by all languages is in `data/<list>.csv` (UTF-8, no header):

```
ID,InternalName[,Crash[,Limited]]
```

- `ID` — game identifier (for `quests.csv` and `weapons.csv` — index of the array in `Database.cpp`)
- `InternalName` — the game's internal name, do not change it
- `Crash` — `1` if spawning crashes the game (objects can't be spawned, creatures get a warning)
- `Limited` — `1` if the creature can only be spawned with limited settings (no faction support)

Use the names from the Russian version of the game for items, abilities, weapons and quests; characters with a
personal name are written as `Name (role, place)`. Put a field in double quotes if it contains a comma:
`"Покупатель (тестовый, Боурстоун)"`.

To fix a translation, edit the files, run `check_data.py` / `check_lang.py` and check the result in the game.
For a new language, copy `lang/ru/` to `lang/<code>/`, change `[Info] name` and translate the texts.
