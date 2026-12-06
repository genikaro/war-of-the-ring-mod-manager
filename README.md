# War of the Ring Mod Manager

A mod manager and launcher for the original **The Lord of the Rings: War of the Ring**
(Liquid Entertainment, 2003). Instead of remaking the game (see the paused
[War of the Ring Reforged](https://github.com/genikaro/war-of-the-ring-reforged)), it starts
your own installed copy with mods loaded into it: modern resolutions, controls, fixes and
features. Nothing in the game's folder is changed; every patch is applied in memory while the
game runs.

Unofficial, non-commercial fan project. It contains no game content and needs a legally
obtained copy of the original game.

## Before and after

The first mod, **[The One Patch](mods/the-one-patch/README.md)**, in the same saved game on a
1920 × 1080 screen: the original game on the left, with the patch on the right. The game is the
Russian edition, `Rings.exe` 1.01.0011.

| Original game | With The One Patch |
| --- | --- |
| ![The base in the original game](docs/screenshots/battle-before.jpg) | ![The same base with The One Patch](docs/screenshots/battle-after.jpg) |

**The battlefield.** Without the patch this copy runs at 1360 × 768 even with 1920 × 1080 set,
stretched to the screen, and its fixed horizontal view cuts the top and bottom off a wide
screen. With the patch the game renders at the screen's own resolution, and a wide screen shows
more of the battlefield to the sides (Hor+). The console keeps its 4:3 shape in the middle of
the bottom edge, and the hero portrait stays at the right edge.

| Original game | With The One Patch |
| --- | --- |
| ![The fortress's panel in the original game](docs/screenshots/keys-before.jpg) | ![The fortress's panel with The One Patch](docs/screenshots/keys-after.jpg) |

**Keys on the buttons and in the tooltips.** Each button shows its key over its icon, and a
tooltip's title ends with it, here «Работник-человек (F1)», a worker. The keys follow any change
made in the key editor. The panel and the tooltip keep their proportions instead of being
stretched a third wider.

| Original game | With The One Patch |
| --- | --- |
| ![Health bars in the original game](docs/screenshots/health-bars-before.jpg) | ![Health bars with The One Patch](docs/screenshots/health-bars-after.jpg) |

**Health bars.** The health bars key (`\`) shows every bar. In the original game that is the
units' only, under their feet; with the patch the buildings' too. The mod's page sets when bars
show, where and in which color: here above, in the player's color, and as wide as each building.

| Original game | With The One Patch |
| --- | --- |
| ![The main menu in the original game](docs/screenshots/menu-before.jpg) | ![The main menu with The One Patch](docs/screenshots/menu-after.jpg) |

**Menus** keep their 4:3 shape in the middle of a wide screen instead of being stretched.

More pairs, with campaign and skirmish scenes, the heroes' frame and glow, the HUD at 75 % and
the mod manager, are in the [gallery](docs/GALLERY.md).

## What The One Patch does

- **Any resolution**, the desktop's by default, without stretching units and buildings.
- **A wider view on wide screens** (Hor+), instead of the 4:3 width with less above and below.
- **Menus and the HUD in their true shape**, centered, with hero portraits and messages at the
  screen's edges and long labels fitting their buttons.
- **A smaller HUD** if you like: the console at 90, 80 or 75 % of its size, to see more of the
  battlefield.
- **Responsive orders:** in single player, units act on an order within 0.2 s instead of
  0.4-0.6 s later, as if over a slow connection.
- **Every key changeable:** all 204 keys the game lets you change, grouped, with search, clash
  warnings, the **Original** and **Grid** presets in one click, import and export to a file, and
  a cheat sheet to print.
- **Keys on buttons and in tooltips**, so the keys are easy to learn.
- **Health bars your way:** when they show, under or above, by health or in the player's
  color, fitted to each building.
- **Faster loading:** a skirmish is ready in about 3 s instead of 5.
- **Fixes** for bugs of the original game: two crashes (in missions and on quitting), ground
  missing at the start of a game until the camera moved, and the loading screen's flames
  burning a row too high.

Most of these can be turned off one by one on the mod's page.
[Its README](mods/the-one-patch/README.md) explains each change and how it works, and its
[changelog](mods/the-one-patch/CHANGELOG.md) lists what changed in each version.

## The mod manager

| A mod's page | The key editor |
| --- | --- |
| ![The One Patch's page in the mod manager](docs/screenshots/mod-manager.png) | ![The key editor](docs/screenshots/key-editor.png) |

Start `ModManager.exe`. On the first start it looks for the game by itself: the folder the
game's installer recorded, its shortcuts on the desktop and in the Start menu, and the usual
install places. If it finds several copies it asks which one; if it finds none, press
**Find game…** or drop `Rings.exe` or the game's shortcut onto the window. Picking the folder
above or below the game folder works too.

Tick the mods you want in the list on the left (the choice is kept at once) and press **Play**.
Click a mod's name for its page: what it does, and its settings, which are saved as you change
them. The launcher closes when the game has started. It keeps its choices in `ModManager.ini`
next to it; nothing in the game folder is changed. The window is in English and Russian.

**Needs** Windows and the original game, `Rings.exe` 1.01.0011. The mods are tested against the
Russian edition of that build, whose `Rings.exe` has the community widescreen fix; The One
Patch also applies in full to the English `Rings.exe` 1.01.0011 without it. Each patch checks
the code it changes first and skips itself, with a line in the mod's log, when the executable is
different.

**Getting it.** Download the zip from the
[Releases](https://github.com/genikaro/war-of-the-ring-mod-manager/releases) page, unzip it
anywhere and start `ModManager.exe`; the folder holds the mod manager and its mods, and keeps
their settings. The files are not signed, so Windows may say the publisher is unknown:
**More info**, then **Run anyway**. To build it yourself, see [Building](#building).

## Status

Early, and in active development. The mod manager's versions are in
[docs/CHANGELOG.md](docs/CHANGELOG.md), and the plans for coming features in
[docs/FEATURES.md](docs/FEATURES.md).

| Part | Where it stands |
| --- | --- |
| Mod manager window (`launcher/`) | `ModManager.exe`: finds the game folder, tick mods, change their settings, play. English and Russian. |
| Loader (`loader/`) | Starts `Rings.exe` and loads mod DLLs into it before the game's code runs; also as `loader.exe` on the command line. |
| [The One Patch](mods/the-one-patch/README.md) | Resolution, view, interface, keys, health bars, responsive orders, faster loading and crash fixes, as above. Its known issues are listed in its README. |

## For modmakers

Anyone can make a mod for the mod manager, and mods that want to ship with it are welcome.

**What a mod is.** A 32-bit Windows DLL that the mod manager loads into `Rings.exe` before any
of the game's own code runs (`loader/launch.c`). From its `DllMain` it changes the game in
memory: it patches code, hooks calls, and reads its settings from its `.ini`. A mod never
writes into the game's folder. Before changing a site, it should check that the bytes there can
be read and are the ones `Rings.exe` 1.01.0011 has, and leave the site alone, with a line in its
log, when they are not: on another build an address may hold nothing at all. Sites that only
work together should be checked first and changed together, or not at all. The One Patch does
this with `op_code_is` and `op_patch_bytes` in [`src/main.c`](mods/the-one-patch/src/main.c).
`DllMain` has 30 seconds: a mod still loading after that stops the start, and the game is
closed. Its [README](mods/the-one-patch/README.md) also lists the game addresses it uses, which
can save some reverse engineering.

**What the mod manager reads.** A folder under `mods\` next to `ModManager.exe` with a
`mod.json`, the DLL and its settings `.ini`. The mod manager lists the mod with a tick box,
builds its page and settings from `mod.json`, and loads the DLL when the mod is ticked. It
handles up to 16 mods. `mod.json` must be valid JSON (numbers are read as whole numbers): a
folder whose `mod.json` cannot be read, has an error (the list gives its line) or names no `dll`
is listed with the reason, and cannot be ticked.

### mod.json

| Key | Meaning |
| --- | --- |
| `id`, `name`, `description` | `name` and `description` are shown in the list and on the mod's page. A string, or `{"en": "…", "ru": "…"}`, as every text here. |
| `version` | Shown next to the name. |
| `game.version` | The `Rings.exe` build the mod was made for; the list warns when the game is a different known build. |
| `dll`, `settings` | The mod's DLL and its `.ini`, both in the mod's folder. The DLL's log is its name with `.log`. |
| `options` | The settings on the mod's page, written to the `.ini` as they are changed. Each one is a `toggle` (`section`, `key`, `default`), a `choice` (`section`, `key`, `default` and `choices`, each a `value` and a `label`: a dropdown that writes the value picked), a `resolution` (`section`, `width`, `height`; 0 × 0 means the desktop's) or `hotkeys` (`keys`: the mod's `hotkeys.json`, which opens the key editor; see `launcher/hotkeys.c`), with a `label`, an optional `hint` and an optional `group`: the heading of the panel it is in, shared by the options after it with the same `group`. |
| `features` | What the mod does, listed on its page: each a `title` and a `text`. |

A small one:

```json
{
  "id": "my-mod",
  "name": "My Mod",
  "version": "0.1.0",
  "description": { "en": "What the mod does.", "ru": "Что делает мод." },
  "game": { "executable": "Rings.exe", "version": "1.01.0011" },
  "dll": "MyMod.dll",
  "settings": "MyMod.ini",
  "options": [
    {
      "type": "toggle", "group": "Gameplay", "section": "Gameplay", "key": "Enabled",
      "default": 1, "label": "Turn it on", "hint": "What changes when it is on."
    }
  ],
  "features": [
    { "title": "What it does", "text": "One or two sentences for the player." }
  ]
}
```

### Shipping your mod with the mod manager

To have your mod included in the mod manager's build, open a pull request that adds it as
`mods/<your-mod>/`:

- `mod.json` and the settings `.ini` with its defaults;
- the source in `src/`. `build.ps1` builds every `mods/<mod>/src/*.c` into
  `build/mods/<mod>/` with the same freestanding 32-bit gcc as everything else, with no C
  runtime (`tools/crt.c` and the import libraries made from `tools/imports/*.def` cover the
  rest), and copies the mod's `.json` files beside the DLL. The `.ini` is copied only the
  first time: after that it holds the player's settings, and a build only adds the settings it
  lacks, with their defaults. Check that `./build.ps1` builds it;
- a `README.md` (what it does, its settings, how it works) and a `CHANGELOG.md`;
- no files or content from the game.

It should work alongside The One Patch: say in its README if it changes the same parts of the
game. Not ready for a pull request yet, have a question, or need something from the mod manager
(a new kind of setting, say)? [Open an issue](https://github.com/genikaro/war-of-the-ring-mod-manager/issues)
or reach out to [genikaro](https://github.com/genikaro) on GitHub.

## Building

Needs Windows and [MSYS2](https://www.msys2.org/) with the UCRT64 gcc
(`pacman -S mingw-w64-ucrt-x86_64-gcc`). The game is 32-bit; this 64-bit gcc builds 32-bit
code with `-m32` because the binaries use no C runtime and their import libraries come from
`tools/imports`.

```powershell
./build.ps1
```

A build keeps the settings in `build\mods\<mod>\<mod>.ini`, so what you set in the mod manager
survives rebuilding and `run.ps1`; delete that file to get the defaults back.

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

The game folder is the one with `Rings.exe`.

## Layout

| Path | Contents |
| --- | --- |
| `launcher/` | `ModManager.exe`: the window players use. |
| `loader/` | `launch.c`, which starts the game with mods, and `loader.exe`, the same from the command line. |
| `mods/<mod>/` | One folder per mod: `mod.json`, its settings `.ini`, `src/`, `README.md`, `CHANGELOG.md`. |
| `docs/` | The mod manager's [changelog](docs/CHANGELOG.md), the [plans](docs/FEATURES.md) of features before they are built, and the `screenshots/` in this README. |
| `tools/` | Import definitions for the Windows DLLs the binaries call, a tiny C runtime, DirectInput key names (`dik.h`), `hotkey-names.ps1`, and `draw-icon.ps1`, which draws the mod manager's icon (`launcher/ModManager.ico`). |
| `build.ps1`, `run.ps1` | Build everything into `build/`; build and start the game with The One Patch. |

## License

[GNU General Public License v3.0](LICENSE). Contributions are accepted under the same license.

Not affiliated with or endorsed by the game's developer, publisher or rights holders. The Lord
of the Rings and War of the Ring are trademarks of their respective owners; the screenshots show
the original game for comparison.
