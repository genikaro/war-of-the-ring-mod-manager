# Mod Manager changelog

Versions of the mod manager: `ModManager.exe` (`launcher/`) and `loader.exe` (`loader/`). The
version is set in `launcher/launcher.rc`. Each mod keeps its own changelog, like
[The One Patch's](../mods/the-one-patch/CHANGELOG.md).

## [Unreleased]

### Added

- The English `Rings.exe` 1.01.0011, without the widescreen fix, is a known build: the game page
  shows its version instead of calling it untested.

## [0.3.0] - 2026-11-29

### Added

- A mod's setting can be a list of choices, picked from a dropdown like the resolution. The One
  Patch uses it for its health bars: when they show, where, and their color.

### Changed

- The resolution on a mod's page and the key editor's preset are picked from a dropdown list,
  instead of being stepped through one at a time with arrows.
- Fewer labels: the On / Off words beside the switches, the GAME heading over the game in the
  sidebar, and the line under the game page's title and its tip about dropping `Rings.exe` are
  gone. The mod list starts higher, with room for one more mod.

## [0.2.0] - 2026-11-28

### Changed

- The window is larger (920 × 620) and split in two: a sidebar with the game, the mods with a
  tick box each and Play, and a page on the right.
- Each mod has its own page, opened by clicking its name: its version and the game build it was
  made for, a switch to use it, its description, its settings in panels by group, and what it
  does.
- Settings are saved as soon as they are changed; the Settings window with Save and Cancel is
  gone.
- The game has its own page: the game folder and the mods the game starts with.
- The key editor opens from the mod's page and goes back to it.

### Added

- `mod.json`: an option's `group`, the heading of its panel, and `features`, what the mod does,
  listed on its page.

## [0.1.0] - 2026-11-27

### Added

- `ModManager.exe`, drawn in the game's dark and gold, in English and Russian.
- Finds the game on the first start (the installer's registry entries, shortcuts, the usual
  install folders); asks which one when there are several copies; Find game… and dropping
  `Rings.exe` or the game's shortcut onto the window.
- Tells `Rings.exe` builds apart and warns when a mod was made for another build or its DLL is
  missing.
- Mods are ticked with a click and the choice is kept at once; a Settings window built from the
  `options` in `mod.json` (`toggle`, `resolution`).
- Play starts the game with the ticked mods and closes the window; a mod that fails to load is
  named, with a link to its log.
- A key editor for `hotkeys` options (with The One Patch 0.4.0): every key the game lets you
  change, with search, clash warnings, presets and a cheat sheet.
- `loader.exe` (2026-11-26): starts `Rings.exe` with mod DLLs loaded, from the command line.
