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

Early. There is no mod manager window yet: a command-line loader starts the game with mods,
and the first mod, **The One Patch**, gives the game any resolution without stretching and a wider view on wide screens.

| Part | Where it stands |
| --- | --- |
| Loader (`loader/`) | Starts `Rings.exe` and loads mod DLLs into it before the game's code runs. |
| Mod manager window | Not started: pick the game folder, tick mods, launch. |
| [The One Patch](mods/the-one-patch/README.md) | Native resolution, a wider view on wide screens (Hor+), menus and HUD in their 4:3 shape with hero portraits and messages at the screen edges. |

## Layout

| Path | Contents |
| --- | --- |
| `loader/` | `loader.exe`: starts the game with mods. |
| `mods/<mod>/` | One folder per mod: `mod.json` (name, version, DLL, settings file), its settings `.ini`, `src/`, `README.md`. |
| `tools/` | Import definitions for the Windows DLLs the binaries call, and a tiny C runtime. |
| `build.ps1`, `run.ps1` | Build everything into `build/`; build and start the game with The One Patch. |

## Building

Needs Windows and [MSYS2](https://www.msys2.org/) with the UCRT64 gcc
(`pacman -S mingw-w64-ucrt-x86_64-gcc`). The game is 32-bit; this 64-bit gcc builds 32-bit
code with `-m32` because the binaries use no C runtime and their import libraries come from
`tools/imports`.

```powershell
./build.ps1
```

## Running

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
