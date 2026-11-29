# The One Patch changelog

Versions match `version` in [mod.json](mod.json). Made for `Rings.exe` 1.01.0011.

## [Unreleased]

### Added

- Responsive orders: in single player, orders are carried out at the next turn, within 0.2 s,
  instead of 0.4-0.6 s after they are given. **Responsive orders** on the mod's page turns it
  off. Multiplayer games and replays are not changed.
- `[Debug] LogOrders` writes how long orders take to be carried out to the log.
- The mod's page in the mod manager (0.2.0): its settings grouped under Display and Controls,
  and a list of what the mod does, in English and Russian (`mod.json`).

### Fixed

- On a wide screen, an ability's cooldown sweep covers its own button again, instead of being
  drawn a third wider and off to the side.
- When a game starts, the ground is drawn to the screen's edges at once. It used to be missing
  outside the 4:3 area of a wide screen, and sometimes everywhere, until the camera moved.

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
