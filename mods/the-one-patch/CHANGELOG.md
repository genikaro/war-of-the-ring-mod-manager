# The One Patch changelog

Versions match `version` in [mod.json](mod.json). Made for `Rings.exe` 1.01.0011.

## [Unreleased]

## [0.11.3] - 2026-12-06

### Changed

- `TheOnePatch.dll` now has its name and version in its file properties, so that antivirus
  programs are less likely to take it for malware.

## [0.11.2] - 2026-12-06

### Fixed

- In a folder whose name has letters outside the system's code page (Cyrillic on an English
  Windows, for instance), the patch found neither `TheOnePatch.ini` nor `Hotkeys.ini` and wrote
  no log: the game ran on the default settings and keys while the mod manager showed the
  player's own. Any folder works now.
- Saving the keys in the game's key screen emptied `Hotkeys.ini` first, and a failed save was
  logged as a success. The old file now stays as it was until the new one is complete, and a
  failure is logged.
- On a `Rings.exe` the patch does not know, it could crash the game at start by reading where
  that build has nothing. It now checks each place before reading it and skips what is not there.
- **Keys on buttons** no longer runs when only half of what it needs could be hooked (for
  instance with another mod changing the same code), which could crash the game as 0.11.0 did.

## [0.11.1] - 2026-12-05

### Fixed

- Loading a saved game during a game could crash the game, most often after a few loads in a row.
  The game froze on the loading screen, with its crash message hidden behind it.
- **Wider view on wide screens** did nothing while the menus and HUD were stretched
  (`Keep4x3=0`) and **Keys on buttons** was off.

## [0.11.0] - 2026-12-04

### Added

- **HUD size** on the mod's page: the console at the bottom of the screen, and the tooltips
  over it, at 90, 80 or 75 % of their size, so more of the battlefield shows
  (`[Interface] HudScale`).

### Fixed

- After about eight games without restarting, the hero portraits could stop keeping to the right
  edge of a wide screen, the messages to the left, and the cutscenes' bars could stop spanning it.

## [0.10.0] - 2026-12-04

### Added

- A Heroes panel on the mod's page with two switches, both off by default:
  - **Glow under heroes**: a soft glow in its owner's color lights the ground under every hero
    you see, yours or the enemy's, as in Warcraft III (`[Heroes] Glow`).
  - **Gold frame on hero health bars**: a hero's health bar has a gold frame around it; it shows
    when any unit's would (`[Heroes] Bar`).

### Changed

- The key editor's **Grid** preset also puts quick save on `F5` and quick load on `F8`, and
  selects the first three heroes with `F1`-`F3`; the 4th and 5th heroes have no key. Keys saved
  with the earlier Grid now show as **Custom** until Grid is picked again (`hotkeys.json`).

### Fixed

- Quick save and quick load work in the Russian game on a Windows that is not set to a Cyrillic
  code page. A bug of the original game: the quick save's Russian name could not be a file name
  there, so both keys always did nothing, with no message. On such a Windows the quick save is now
  `Quick_Save`; on a Russian Windows it keeps its Russian name. The log says what each press of
  either key did.
- On a wide screen the main menu's scene fills the screen, as without the patch. Its 3D world
  was drawn smaller (the view set up for the interface's sprite effects stayed in place for it,
  and the wider battlefield view was used in the menu too), and its band of mountains stopped
  in two straight lines at the sides of the 4:3 area in the middle.
- On a wide screen the main menu has no more volcanoes hanging in the sky. The menu's map
  places six small volcanoes in mid-air, which on a 4:3 screen pass for volcanoes on the
  mountains painted behind the scene; on a wider screen they float, in the original game too.
  They are taken out of the menu's scene on a wide screen, and the painted mountains now grow
  with the scene up and down as well as sideways.

## [0.9.0] - 2026-12-02

### Added

- The key editor's **Grid** preset: every button gets the key of its place on the panel.
  Training, research and hero abilities sit on `Q W E R` / `A S D F`, a unit's Hold ground,
  Guard and Patrol on `X C V`, Everyone out on `X` and Upgrade on `C`, and the workers' build page
  on `Q W E R T Y U` (first row) and `A S D F G H J` (second row). Enter a building moves to `B`.
  Hero abilities and the held `A` and `S` share keys with the build page on purpose; with
  workers selected those keys build (`hotkeys.json`).

### Changed

- The key editor's presets are **Original** (the game's keys, until now **The game's keys**)
  and **Grid**; **Q W E R instead of F1-F4** is gone, since Grid puts the same keys on `Q W E R`
  and the rest of the panels on the grid too (`hotkeys.json`).

## [0.8.0] - 2026-11-29

### Added

- Health bars settings, in a panel of their own on the mod's page: when the bars show (when
  selected, as before; when damaged; always), where (under units and buildings, as before, or
  above them), their color (by health, as before, or the owner's player color), and **Fit the
  bar to the building**, which makes a tent's bar shorter than a fortress's.
- Responsive orders: in single player, orders are carried out at the next turn, within 0.2 s,
  instead of 0.4-0.6 s after they are given. **Responsive orders** on the mod's page turns it
  off. Multiplayer games and replays are not changed.
- `[Debug] LogOrders` writes how long orders take to be carried out to the log.
- `[Game] FastLoading=0` turns faster loading off, for comparing; the log says how long the
  game's database and each map took to load.
- The mod's page in the mod manager (0.2.0): its settings grouped under Display and Controls,
  and a list of what the mod does, in English and Russian (`mod.json`).

### Changed

- The health bars key (`\`) shows and hides the buildings' bars too, not only the units'.
- The **Resolution** setting in the mod manager has no hint any more: its list says what
  Desktop is (`mod.json`).
- The key editor's **Hero abilities on Q W E R** is now **Q W E R instead of F1-F4**: the units
  each building trains on `F1`-`F3` move to `Q W E` too, not only the hero abilities.
- Faster loading: the loading screen's flames keep up with the load instead of taking at least
  4 s to run along the ring, which the game waited for. A skirmish is ready in about 3 s
  instead of 5, the main menu's scene in 1 s instead of 4.
- Files the game reads a few bytes at a time are read whole at once and served from memory,
  instead of a call into Windows for every few bytes; the game's database loads in about 40 ms
  instead of 0.8 s.
- The attack button of units and workers shows the attack-move key (`A`) as a hint, on the
  button and in its tooltip title: it has no key of its own, and holding that key while
  ordering a move also attacks on the way.

### Fixed

- On a wide screen, health bars keep their 4:3 size instead of being drawn a third wider.
- The dimming behind the in-game Load and Save menus covers the whole screen, as it does behind
  the Esc menu, instead of only the 4:3 area in the middle.
- A crash of the original game in missions (seen in Siege of the Iron Hills), when a unit's
  path was shortened to a waypoint that was not ahead of it.
- A crash of the original game when quitting, when a part of the game looked up units after
  they were freed.
- On a wide screen, an ability's cooldown sweep covers its own button again, instead of being
  drawn a third wider and off to the side.
- When a game starts, the ground is drawn to the screen's edges at once. It used to be missing
  outside the 4:3 area of a wide screen, and sometimes everywhere, until the camera moved.
- The Goblin Slavemaster's Dark Banner button shows its key (the first ability key, which
  places it), and so does the title of its tooltip.
- The Fate powers show their keys too: each power's button on the Fate powers panel has its key
  drawn over the icon, and its tooltip's title ends with it, for example «Слепота (Q)», on both
  sides.

## [0.7.0] - 2026-11-28

### Added

- Order buttons show their keys, for workers and other units alike: Hold ground, Guard, Patrol
  and Harvest.
- With only workers selected, the build page shows each building's key.

### Changed

- The hint of **Keys on buttons** is shorter and names orders and the build menu.

## [0.6.0] - 2026-11-28

### Added

- Each button with a key shows it over its icon: the selected building's units, heroes and
  research at every level, upgrade, demolish and eject; hero and unit abilities, a passive one
  until it is learned; the idle worker and Fate powers buttons.
- Ability tooltips end their title with the key.
- **Keys on buttons** (`[Interface] KeysOnButtons`) turns the letters off.

## [0.5.0] - 2026-11-28

### Added

- Tooltip titles end with the key that presses the button, for example "Patrol (T)": units to
  train or summon, research at every level, order buttons and the workers' build menus.
  `[Interface] ShowKeys=0` turns it off.

## [0.4.0] - 2026-11-27

### Added

- Change any key in the mod manager: all 204 keys the game lets you change, in 30 groups, with
  search, a warning when two keys clash (Swap, Take it or Keep both), presets (the game's keys,
  hero abilities on Q W E R) and a cheat sheet to print.
- The keys are kept in `Hotkeys.ini` and apply to every profile; a change in the game's own key
  screen is written back to it.

## [0.3.1] - 2026-11-27

### Fixed

- The loading screen's flames burn along the ring's runes instead of a row too high. This
  happened without the patch too.
- No crash when a new game is started.

## [0.3.0] - 2026-11-27

### Changed

- Cutscenes' cinematic bars span the whole screen; the speakers' frames stay in the 4:3 area,
  with their 3D heads inside them.
- Hero portraits at the screen's edge can be clicked.
- The wider view is used on the battlefield only: the main menu's scene and cutscenes keep the
  game's framing.

### Fixed

- Labels shrink to fit their boxes again, so long Russian labels no longer spill out.

## [0.2.0] - 2026-11-27

### Added

- A wider view on wide screens (Hor+, `[Display] WidenView`).
- The dimming behind in-game menus covers the whole screen.
- Hero portraits and messages stay at the screen's edges.

## [0.1.0] - 2026-11-26

### Added

- The game renders at the desktop's resolution, or the size in `TheOnePatch.ini`.
- Menus and the HUD keep their 4:3 shape in the middle of the screen: controls, text, word wrap,
  the mouse, the cursor and the minimap.
