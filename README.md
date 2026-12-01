# FableMenu (FRC)

[Русский](README.ru.md)

FableMenu is a plugin for the PC version of Fable: The Lost Chapters that adds an ImGui menu with a free
camera, object and creature spawning, player data editing and more. This is the FRC fork of
[ermaccer/FableMenu](https://github.com/ermaccer/FableMenu): it translates the menu and the object and creature
lists into Russian.

**Tested only with the Steam version.**

<!-- Screenshot: docs/images/menu.png -->

## Installation

1. Download the latest archive from [Releases](https://github.com/AGLamake/FableMenu/releases).
2. Extract everything into the Fable TLC folder (next to `Fable.exe`). Only `dinput8.dll` and `FableMenu.asi`
   go to the game folder, the rest is in the `FableMenu` folder.
3. Start the game and press `~` to open the menu.

More details and troubleshooting: [docs/players/install.md](docs/players/install.md).

## Features

- Free camera
- Player morph editor
- Player data editor (gold, health, will, experience, position)
- World time control
- Object and creature spawning, including several at once; some creatures can follow and defend the player
- HUD toggle
- Simple slow motion toggle
- Russian interface and translated object, creature and other lists; any language can be added as a folder in
  `FableMenu\lang` and chosen in the settings

## Known issues

- Hiding the HUD may make the menu disappear while an object is targeted. Close the menu and turn
  "Display HUD" back on.
- The interface translation sometimes stops loading. Restarting the game helps.
- Loading a save with the menu open can crash the game, close the menu first.

## Making your own translation

See [CONTRIBUTING.md](CONTRIBUTING.md#translations).

## Credits

- [ermaccer](https://github.com/ermaccer) — author of FableMenu
- beqwit, unveler — contributors to the original project
- [FRC](https://fablegame.info/frc_en) (Russian Fable Community) — translation and this version

Thanks to the FRC members who translated the lists and helped with objects and creatures: Jacks (Egor Sychev),
Ivan Vasiljevich, Stanislav Meshkov, OdarenkoAs (Andrey Odarenko).

Original project: <https://github.com/ermaccer/FableMenu>
