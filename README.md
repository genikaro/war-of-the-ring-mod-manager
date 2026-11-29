# War of the Ring Mod Manager

A mod manager and launcher for the original **The Lord of the Rings: War of the Ring**
(Liquid Entertainment, 2003). Instead of remaking the game (see the paused
[War of the Ring Reforged](https://github.com/genikaro/war-of-the-ring-reforged)), it starts
your own installed copy with mods loaded into it: modern resolutions, controls, fixes and
features. Nothing in the game's folder is changed; every patch is applied in memory while the
game runs.

Unofficial, non-commercial fan project. It contains no game content and needs a legally
obtained copy of the original game.

## Status

Early. The mod manager window finds the game, lists the mods with a tick box each and starts
the game with the ticked ones. The first mod, **The One Patch**, gives the game any resolution
without stretching and a wider view on wide screens.

| Part | Where it stands |
| --- | --- |
| Mod manager window (`launcher/`) | `ModManager.exe`: finds the game folder, tick mods, change their settings, play. English and Russian. |
| Loader (`loader/`) | Starts `Rings.exe` and loads mod DLLs into it before the game's code runs; also as `loader.exe` on the command line. |
| [The One Patch](mods/the-one-patch/README.md) | Native resolution, a wider view on wide screens (Hor+), menus and HUD in their 4:3 shape with hero portraits and messages at the screen edges; every key changeable in the mod manager, for every profile; single player orders carried out within 0.2 s instead of 0.4-0.6 s; faster loading (a skirmish in about 3 s instead of 5); two crashes of the original game fixed. |

## Playing

Start `ModManager.exe`. On the first start it looks for the game by itself: the folder the
game's installer recorded, its shortcuts on the desktop and in the Start menu, and the usual
install places. If it finds several copies it asks which one; if it finds none, press
**Find game…** or drop `Rings.exe` or the game's shortcut onto the window. Picking the folder
above or below the game folder works too.

Tick the mods you want in the list on the left (the choice is kept at once) and press **Play**.
Click a mod's name for its page: what it does, and its settings, which are saved as you change
them. The launcher closes when the game has started. It keeps its choices in `ModManager.ini`
next to it; nothing in the game folder is changed.

## Layout

| Path | Contents |
| --- | --- |
| `launcher/` | `ModManager.exe`: the window players use. |
| `loader/` | `launch.c`, which starts the game with mods, and `loader.exe`, the same from the command line. |
| `mods/<mod>/` | One folder per mod: `mod.json`, its settings `.ini`, `src/`, `README.md`, `CHANGELOG.md`. |
| `docs/` | The mod manager's [changelog](docs/CHANGELOG.md) and the [plans](docs/FEATURES.md) of features before they are built. |
| `tools/` | Import definitions for the Windows DLLs the binaries call, a tiny C runtime, DirectInput key names (`dik.h`) and `hotkey-names.ps1`. |
| `build.ps1`, `run.ps1` | Build everything into `build/`; build and start the game with The One Patch. |

## mod.json

What the mod manager reads from each mod folder:

| Key | Meaning |
| --- | --- |
| `name`, `description` | Shown in the list and on the mod's page. A string, or `{"en": "…", "ru": "…"}`, as every text here. |
| `version` | Shown next to the name. |
| `game.version` | The `Rings.exe` build the mod was made for; the list warns when the game is a different known build. |
| `dll`, `settings` | The mod's DLL and its `.ini`, both in the mod's folder. The DLL's log is its name with `.log`. |
| `options` | The settings on the mod's page, written to the `.ini` as they are changed. Each one is a `toggle` (`section`, `key`, `default`), a `choice` (`section`, `key`, `default` and `choices`, each a `value` and a `label`: a dropdown that writes the value picked), a `resolution` (`section`, `width`, `height`; 0 × 0 means the desktop's) or `hotkeys` (`keys`: the mod's `hotkeys.json`, which opens the key editor; see `launcher/hotkeys.c`), with a `label`, an optional `hint` and an optional `group`: the heading of the panel it is in, shared by the options after it with the same `group`. |
| `features` | What the mod does, listed on its page: each a `title` and a `text`. |

## Building

Needs Windows and [MSYS2](https://www.msys2.org/) with the UCRT64 gcc
(`pacman -S mingw-w64-ucrt-x86_64-gcc`). The game is 32-bit; this 64-bit gcc builds 32-bit
code with `-m32` because the binaries use no C runtime and their import libraries come from
`tools/imports`.

```powershell
./build.ps1
```

## Running

`build\ModManager.exe` is the window. For development, to build and start the game with The
One Patch from the command line:

```powershell
./run.ps1 -Game "D:\Games\War of the Ring"
```

or, without building:

```powershell
build\loader.exe "D:\Games\War of the Ring" build\mods\the-one-patch\TheOnePatch.dll
```

The game folder is the one with `Rings.exe`. Mods are tested against `Rings.exe` 1.01.0011.
Each patch checks the code it changes and skips itself, with a line in the mod's log, when the
executable is different.
