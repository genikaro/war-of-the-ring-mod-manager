# Mod Manager changelog

Versions of the mod manager: `ModManager.exe` (`launcher/`) and `loader.exe` (`loader/`). The
version is set in `launcher/version.h`. Each mod keeps its own changelog, like
[The One Patch's](../mods/the-one-patch/CHANGELOG.md).

## [Unreleased]

## [0.5.2] - 2026-12-06

### Changed

- Antivirus programs should take the mod manager for malware less often (Windows Defender
  blocked the 0.5.1 zip as a virus, a false alarm). The release zip leaves out `loader.exe`, the
  command-line way to start the game with mods, which players do not need: `ModManager.exe`
  starts the game the same way. `loader.exe` now has its name and version in its file
  properties, like `ModManager.exe`.

## [0.5.1] - 2026-12-06

### Changed

- A mod whose `mod.json` cannot be read, is not valid JSON or names no DLL is now listed, with
  the reason (for an error, its line), instead of missing from the list without a word. It
  cannot be ticked. `mod.json` is read strictly as JSON.

### Fixed

- Closing the mod manager while the game was starting left `Rings.exe` stuck in the background,
  and **Play** then said that the game was already running. The window now closes at once and
  the manager quits when the start is over.
- A mod that took more than 30 seconds to load counted as loaded, and the game was started
  while it was still loading. The start now stops with a message naming the mod, and the game
  is closed. `loader.exe` says the same.
- A start that failed in its last steps could be reported as a success while the game never
  got going; each step is now checked, and a failed start always closes the game it began.
- A setting that could not be saved (a mod's option, a ticked mod, the language or the game
  folder), as in a read-only folder, looked saved. The manager now says so, and the option shows
  what the file still holds.
- Saving the keys emptied `Hotkeys.ini` first, so a save that failed half-way lost every key.
  The old file now stays as it was until the new one is complete.

## [0.5.0] - 2026-12-04

### Added

- `ModManager.exe` has an icon of its own, a gold ring on a dark tile, in Explorer, on the
  taskbar and in Alt+Tab, instead of the plain program icon.

## [0.4.0] - 2026-12-02

### Added

- The English `Rings.exe` 1.01.0011, without the widescreen fix, is a known build: the game page
  shows its version instead of calling it untested.
- The key editor's **Import…** and **Export…**, beside **Cheat sheet**: export writes the keys
  to a file in the format of `Hotkeys.ini`, to share or keep; import reads such a file over the
  game's keys, and the keys reach the game when saved.
- A key preset can carry a note, shown under the list when it is picked.
- **Custom** in the key editor's preset list: it shows when the keys match no preset (a key
  changed by hand, an import, a profile's own keys), and picking it brings back the player's own
  keys after a preset replaced them.

### Changed

- A preset in the key editor takes effect as soon as it is picked, and the list shows its keys
  at once; the **Use** button is gone.

### Fixed

- The check mark in the mod's tick box sat low and to the left; it is now in the middle of the
  box.
- The sidebar's title, **War of the Ring**, sat about 15 pixels right of the line under it and
  touched the divider; its letter spacing was left out when it was centered.
- Settings changed on a mod's page went back to the defaults whenever the mod manager was built
  from source, which `run.ps1` does before starting the game: `build.ps1` copied each mod's
  default `.ini` over the one in `build/`. It now keeps that file and only adds the settings it
  lacks. (The mod manager itself always wrote each change at once.)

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
