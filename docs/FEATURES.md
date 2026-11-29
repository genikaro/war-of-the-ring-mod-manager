# Features

Plans for the mod manager and its mods, written before they are built (see `CLAUDE.md`). Each
feature has a status: **Planned**, **In progress** or **Done**, with the version it shipped in.
Newest first. A large design may live in its own file, linked from here.

## Keys on the Fate powers (The One Patch)

**Status: Done** (in The One Patch's next release). Checked in game on 2026-11-29.

**Goal.** The Fate powers panel (opened with `` ` `` or its button) was left out of phase 2 of
[HOTKEYS.md](../mods/the-one-patch/HOTKEYS.md): its buttons show no letter and their tooltips'
titles no key, although each power has one (`Q W E R`, and `A` for the Ent or the Balrog). Show
them, as on every other panel.

**Why they were missing.** The panel uses action slots 0-4, but only when nothing is selected
(selection kind 5, `0x4B9C1A`), which the letters skipped; and the title table
(`src/hotkey_titles.h`) was made from units, research and buildings, not from `GlobalSpells`.

**Design.** Found in `Rings.exe`:

- The panel fill (`0x4A4C74`) and its click handler (`0x49D208`) put the powers in slots 0-4 by
  the console's side: Light Blind, Brambles, Heroic Legacy, Blessed Wind, Ent (`GlobalSpells` 4,
  6, 5, 3, 1); Dark Bog, Murder of Crows, Vile Surge, Obelisk, Balrog (7, 8, 2, 9, 0). A slot is
  filled only when the player has that power (`0x54509E`: a bit set per player at `0xB73FD8`),
  and each power's key casts the same id (callbacks `0x467B37`-`0x467CA8`).
- `src/key_letters.c`: with selection kind 5, each of slots 0-4 whose power the player has gets
  its power's key (`FATE_*`).
- The tooltip (`0x4AB15B`, from the hover code at `0x4A7DA9`) sets its title at `0x4AB1A0`,
  which the patch already hooks; the titles' ids are the powers' names, GameConsole 9000-9040
  and 9500-9540. `src/hotkey_titles.h` gets those ten.

**Files.** `mods/the-one-patch/src/key_letters.c`, `src/hotkey_titles.h`; the mod's
`HOTKEYS.md`, `README.md` and `CHANGELOG.md`.

**Checks.** In game, on each side: open the Fate powers panel; each power shows its key, the
tooltip's title ends with it (for example «Слепота (Q)»), a changed key shows the new one, and
a power the player does not have shows no letter. The other panels' letters are unchanged.

## Dimming behind every in-game menu (The One Patch)

**Status: Done** (in The One Patch's next release). Checked in game on 2026-11-29 at 1920 ×
1080, in a skirmish on Хитрый Бильбо, with the game's own screenshots against one taken before
any menu opened. Brightness at the left and right edges (outside the 4:3 area), where 1.00 is
not dimmed: Esc menu 0.42 and 0.40, Load 0.42 and 0.41, Save (after its move) 0.42 and 0.40,
Settings 0.41 and 0.41, the exit question 0.40 and 0.40; inside the 4:3 area beside the panels
0.36-0.48. The skirmish setup and the stats screen keep their dark bars, and the main menu looks
as before. Not checked: Objectives, which a skirmish greys out. The tech tree has no dimming in
its layout: its page fills the 4:3 area and the game shows undimmed at the sides (1.00).

**Goal.** Since 0.2.0 the dimming behind the in-game Esc menu covers the whole wide screen, but
behind some of the menus it opens it still covers only the 4:3 area in the middle. Cover the
whole screen behind all of them.

**Why.** The patch spreads a quad over the whole screen when it has no art (`+0x9C` = 0) and
spans the width: left edge at most 0.001, right edge at least 0.999. The game's own layouts
(`Screens.H2O`) do not all place their dimming exactly. The Esc menu's, Settings', Objectives',
the tech tree's and the dialog boxes' are 0, 0, 1 × 1. The Load menu's is at x −0.00187, so its
right edge is 0.99813. The Save menu's starts at 0, 0 and moves to that same place (its second
key). Both are 2 pixels off at 1024 wide, so the patch keeps them in the 4:3 area like any
other control. All of them are black at 57-60% (`0x91000000`-`0x98000000`). (The numbers come
from the `.lsr` records: an id and the number of keys, then for each key its time and three
more words, the rectangle x, y, z, scale, w, h and the color.)

**Design.** In `op_place_control`, a quad tinted black (each of red, green and blue at most
`0x0F`, `+0xF4`) covers the whole screen when its left edge is at most 0.01 and its right edge
at least 0.99, with or without art. A plain quad without art still needs 0.001 and 0.999, as
before. The art does not matter for black: Settings' dimming record holds a value where the Esc
menu's has none, which may be art, and a black quad shows nothing that stretching could
distort. The slack is for black only because the layouts also have white controls that nearly
span the width (the unit tech trees' panels, the in-game Settings frame, the Tutorials
background, two invisible strips in the multiplayer menu), which must stay in the 4:3 area. No
setting: it is a fix.

**Files.** `mods/the-one-patch/src/interface.c`; the mod's `README.md` and `CHANGELOG.md`.

**Checks.** In game at 1920 × 1080, in a skirmish: the dimming behind the Esc menu and behind
Load, Save, Settings, Objectives and the tech tree reaches both edges of the screen; the menus
themselves, the console, the hero portraits and the cinematic bars look as before. The main
menu's screens keep their dark bars at the sides.

## Dropdown lists, and fewer labels

**Status: Done** (in the mod manager's next release). Checked on 2026-11-29 with screenshots at
96 DPI, in English and Russian: both pages, the resolution list open (below its box) and
scrolled with the wheel, picked with a click (`TheOnePatch.ini` got 1600 × 900) and with Enter,
Down, Down, Enter (1366 × 768); Esc and a click outside close it, and that click does not reach
the switch under it. The preset list opens above its box, and **Use** applied the preset picked.
Not checked: other DPIs.

**Goal.** A value picked from a list is picked by stepping through it with arrows: the
resolution on a mod's page (up to 40 sizes) and the preset in the key editor. Show the whole
list instead, and take away the labels that only repeat what is already on screen.

**Design.**

- A dropdown: a box with the value and a down arrow. A click, Space or Enter opens its list
  under the box (above it when there is no room below), with the current entry marked by a
  gold bar; up to 9 rows show, the rest scroll with the wheel. A click on an entry, or Enter,
  picks it; a click anywhere else, Esc or Tab closes the list. The arrow keys, Page Up/Down,
  Home and End move through the list; the pointer and the keys share one highlight.
- The resolution is a dropdown; the pick is written to the mod's `.ini` at once, as before.
- The key editor's preset is a dropdown, and **Use** still applies the chosen preset.
- The labels that go: the On / Off words beside each switch (the switch shows it), the GAME
  heading over the sidebar's one game row (it says "The game"; the row and the mod list move up),
  the line under the game page's title, and the game page's tip about dropping `Rings.exe`
  (the folder chooser and the "Game not found" text still say it). The One Patch's Resolution
  hint ("Desktop uses your screen's own resolution") goes too: the list says "Desktop (1920 ×
  1080)".

**Files.** `launcher/ui.c` (the dropdown's layout and painting, the labels), `launcher/main.c`
(opening, keys, the wheel, picking), `launcher/launcher.h` (ids and the open list's state),
`launcher/text.c` (strings no longer used), `mods/the-one-patch/mod.json` (the hint),
`docs/CHANGELOG.md`, `mods/the-one-patch/CHANGELOG.md`.

**Checks.** Screenshots at 96 DPI, English and Russian: both pages and the key editor, each list
open, the resolution list scrolled; `TheOnePatch.ini` after picking a resolution; a preset
picked and applied with **Use**; the keys (open with Enter, move, pick, Esc) and a click outside
closing the list.

## Faster loading (The One Patch)

**Status: In progress.** Built and checked outside the game (2026-11-29): a test program mapped
`Rings.exe`, loaded the patch and drove the game's own file functions on a test file. All four
sites applied; reads, seeks, the end of the file, closing and reopening gave the file's exact
bytes; a field-at-a-time reader was turned into memory at the 32nd read, a header reader, a
block reader and a marked file were not. The game's reader went through the file 4 bytes at a
time in 3 ms instead of 615 ms. Archive entries are not tested (that needs the game's archives).

In game (2026-11-29, 1920 × 1080; skirmish Light against Dark on Хитрый Бильбо, and one saved
game): the intro movie plays, and the main menu, the skirmish and the saved game load and play;
quitting to Windows from a game five times left no crash dump. Load times from the log:

| Load | `FastLoading=1` | `FastLoading=0` |
| --- | --- | --- |
| Database (start) | 47 ms | 828 ms |
| Main menu scene | 4,104 ms | 4,079 ms |
| Skirmish | 5,185 ms | 5,245 ms |
| Saved game | 8,109 ms | 8,413 ms |

Maps hardly changed, so the plan grew a second part, the loading screen's flames, below. The
first build also logged every pass of the loading thread's loop as a map load; it now logs only
real loads (`0x80E466` set).

With the faster flames, the same day: the main menu scene loads in 1.1 s instead of 4.1 s, the
skirmish in 3.0 s instead of 5.2 s and the saved game in 6.8 s instead of 8.1 s. Sampled from
outside, the game leaves its loading state and its simulation starts ticking 0.05-0.2 s after
the log's load time: the skirmish plays at 3.2 s (5.1 s before), the saved game at 7.0 s. The
wait for the flames is now 150 ms. Both games played on, and quitting to Windows left no dump.
Still to do: a mission cinematic, music and speech, and a campaign mission.

**Goal.** Game data is read a field at a time, each field with its own system calls. Read a file
whole once its reader turns out to read it that way, and serve the rest from memory, without
changing a byte of what the game reads. And do not keep the player waiting for the loading
screen's flames once the map is loaded.

**Why.** Every file is a file object (`0x594CE0` reads, `0x594E72` seeks, `0x594F75` tells,
`0x5950DB` sizes, `0x59516C` closes; `+0` its kind: 1 a file on disk, 2 an entry in an archive,
3 a buffer in memory). A read of a file on disk is `SetErrorMode`, `ReadFile`, `SetErrorMode`;
a read of an archive entry also seeks the archive (`0x596E9A`), which calls `GetFileSize` and
`SetFilePointer` first. 3,871 of the game's 5,987 read calls read 4 bytes. Reading the
`Database` files 4 bytes at a time this way took 2.4-3.8 s in a test program, against 5 ms with
one read per file. The game already supports kind 3 everywhere (read, seek, tell, size, close
frees the buffer), but never uses it for a file.

The flames: the loading screen's two flames run along the ring's runes to show how far the load
is. The map loader (`0x412ADF`) raises the target as it goes (`0x80E468`, to 1.0 at the end),
and the loading screen (`0x4ADBFF`, every frame) moves the flames toward it at most 0.00025 of
the ring per ms (a whole ring in 4 s), with that step smoothed by 1% per frame. When its work
is done, the loader sleeps in 50 ms steps until the flames reach the end (`0x413578`): timed in
game, 3.1 s of the main menu scene's 4.1 s load, 2.2 s of the skirmish's 5.1 s, 1.4 s of the
saved game's 8.0 s. The game stays in its loading state through that wait, and the simulation
does not run (sampled from outside: no ticks until the load ends).

**Design.**

- The patch takes the read function (`0x594CE0`). For a file on disk or an archive entry that is
  only read, it counts the small reads (64 bytes or less) in two spare bytes of the file object
  (`+5`, `+6`; the game never uses `+5`-`+7`). At the 32nd it reads the whole file with one call,
  closes the file or entry, and turns the object into kind 3 at the same position. A file whose
  reader reads only a header, or reads in big blocks (music, speech), is left as it is.
- Files over 32 MB stay as they are, and so do two kinds that must: the archives' own files
  (opened at `0x59650E`, read by every entry) and movies, whose handle Bink reads directly
  (`0x5951F0`, called at `0x6646DC`). Both are marked when they are opened.
- The close function (`0x59516C`), which every open calls first, clears the two bytes.
- The flames follow the real progress closely: the two multiplications in `0x4ADBFF` take the
  patch's own constants instead of the game's shared ones (0.00025 at `0x4ADC30`, 0.01 at
  `0x4ADC70`, which 185 other instructions use): at most 0.002 of the ring per ms (a whole ring
  in 0.5 s), smoothed by 10% per frame. Nothing else reads the flames' progress
  (`0x754408`-`0x754410`).
- `[Game] FastLoading=1` (default) turns it on; `0` leaves loading as it was, for comparing.
  The log says how long the database (`0x66B3B0`) and each map (`0x412ADF`) took to load, and
  how many files were read whole, either way.

**Files.** `mods/the-one-patch/src/loading.c` (new), `main.c`, `one_patch.h`,
`TheOnePatch.ini`, `mod.json` (the fixes listed on the mod's page), the mod's `README.md` and
`CHANGELOG.md`.

**Checks.** The log lists every patch site applied. With `FastLoading` 1 and 0: the time to
the main menu, a skirmish map's load and a saved game's load, from the log; with the faster
flames, the game leaves its loading state as the log says the load ended. In game with it on:
the intro movie and a mission cinematic play, music and speech play, a skirmish, a saved game
and a campaign mission load and play.

## Two crashes of the original game (The One Patch)

**Status: In progress.** Built and checked outside the game (2026-11-29), in the same test
program: both sites applied; the lookup answers none once the unit table is freed (the
unpatched code returned a pointer into nothing), and the path check let the removal run for a
waypoint ahead, the second and the last, and kept the path for the first and for one not ahead.
In game (2026-11-29): skirmishes and a saved game play as before, and quitting to Windows from a
running game seven times left no crash dump; neither guard had to step in. Still to do: a
campaign mission, and in time the two guards' log lines in players' logs.

**Goal.** The game writes a crash dump into its folder when it crashes. Seven dumps there show
two crashes that happen without any mod. Stop both.

**Why.**

- **In missions** (two dumps, Siege of the Iron Hills): a unit's path is shortened by finding
  the farthest waypoint it can walk to in a straight line (walking back from the end) and
  removing the waypoints before it (`0x4303BE`). The removal loop (`0x4304E7`) walks forward
  from the second waypoint until it meets the one found; in the dumps that one was not ahead of
  it, so the loop ran off the end of the list and read a null node (`0x5301E4`). The list code
  itself is correct, so why the found waypoint was not ahead is not known.
- **On quitting** (one dump without mods, one with The One Patch): the shutdown (`0x402C27`)
  frees the unit table (`0xBC2AE0`, in `0x402D97`) before it tears down a manager (`0xBC2948`,
  in `0x402970`) whose objects still look units up by id. The lookup (`0x404482`) returns
  id × 0xF70 + the table, which is now 0, and the caller reads that address (`0x404463`).

**Design.**

- At `0x4304D7`, before the removal, the patch walks forward from the second waypoint; when it
  does not meet the found one, it skips the removal, as when no shortcut is found. Only a path
  that would have crashed the game is treated differently, so replays and multiplayer stay in
  step. The log says when this happens.
- In the lookup, at `0x4044A0`: no unit (0) when the table is gone, which the callers already
  handle. While a game runs the table always exists.
- No setting: they are fixes.

**Files.** `mods/the-one-patch/src/crashes.c` (new), `main.c`, `one_patch.h`, `mod.json`, the
mod's `README.md` and `CHANGELOG.md`.

**Checks.** The log lists both sites patched. Neither crash can be brought about on demand, so:
a skirmish, a campaign mission and quitting to the desktop from a game work as before; the
log notes it whenever the path guard skips a removal.

## Terrain drawn at the start of a game (The One Patch)

**Status: Done** (in The One Patch's next release). Checked in game on 2026-11-29: the ground
reaches the screen's edges as soon as a game starts.

**Goal.** When a game starts, the ground outside the old 4:3 area is missing at the sides of a
wide screen, and sometimes no ground is drawn at all, until the camera moves. The whole
ground should be there from the first frame, whatever the screen.

**Why.** The terrain keeps a list of its visible patches, made by walking its quadtree against
the culling frustum (`0x641E9B`, called from `0x6353B4`). The game remakes the list only when
the camera says it moved: at the start of each frame (`0x40602A`, `0x406A62`) it asks the camera
(`0x556E11`: the flag at `+2`, else the moved flag at `+0x28`) and, if so, remakes the list
with the frustum that is set at that moment, which is the one the previous frame's render left.
The camera rebuilds its projection every frame while it renders (`0x556C3B`, `0x556BB8`), so
the picture follows a new field of view at once, but the list does not:

- The list is first made while the map loads, before the console is shown, when Hor+ is not on
  yet: with the 4:3 field of view. Once the console is shown the picture is wider, and the
  sides have no ground until the camera moves.
- The camera's first-frame request (`+2`, set when it is placed) can be answered while the
  frustum is still the loading screen's, which sees none of the map: no ground at all.

**Design.** The patch takes the two calls to `0x556E11`. It keeps a copy of the view and
projection (`0x74FC00`…`0x74FC47`: eye, target, up, field of view, aspect, near and far) as
they were when the list was last remade; when they differ now, it answers that the camera moved,
so the game remakes the list with the frustum of the battlefield, and keeps the new copy. While
nothing changes it answers what the camera says. Only while a map is loaded (`0xB6BC30`). No
setting: it is a fix, and it does not depend on Hor+.

**Files.** `mods/the-one-patch/src/terrain.c` (new), `one_patch.h`, `main.c`; the mod's
`README.md` and `CHANGELOG.md`; `mod.json` (the fixes listed on the mod's page).

**Checks.** At 1920 × 1080, with the camera kept still at the start: a skirmish, a saved game
and a campaign mission show the ground to both edges from the first frame; the log says how
often the patch remade the list (once or twice per start, not every frame). Scrolling, zooming,
the Esc menu and a cutscene look as before. With `WidenView=0`, the ground is there too.

## Responsive orders (The One Patch)

**Status: In progress.** Built and played in a skirmish (2026-11-29): orders feel immediate.
The first build crashed on every start, because it carried out a turn while the map was still
loading; the patch now takes over only when the turn timer starts the game. Still to do: the
measurement, saved games, a campaign mission, replays and a LAN game.

**Goal.** In single player every order happens about half a second after it is given: a move,
an attack, a unit trained, research started. Carry orders out at the next turn instead, 0-200 ms
later, without changing the game's simulation, replays or multiplayer.

**Why.** The game runs its lockstep turns in single player too: orders are sent as a turn every
200 ms, and the turn is carried out two turns later (the latency of 1 plus one more, because of
how the game counts the turns on the way). The research, with addresses, is in
[ORDERS.md](../mods/the-one-patch/ORDERS.md).

**Design.** While the game has no network and is not playing a replay, the patch sends the
player's turn just before the game carries it out, instead of two turns ahead: it skips the
empty turns sent at the start, sends the buffer before the turn is gathered, and stops the send
loop after it, keeping the turn's ticks. The setting is `[Game] ResponsiveOrders` (default 1),
**Responsive orders** on the mod's page. `[Debug] LogOrders` logs how long orders take.

**Files.** `mods/the-one-patch/src/orders.c` (new), `main.c`, `one_patch.h`, `TheOnePatch.ini`,
`mod.json` (the option and a feature), the mod's `README.md` and `CHANGELOG.md`, `ORDERS.md`;
`tools/imports/kernel32.def` (`GetTickCount`, `QueryPerformanceCounter`,
`QueryPerformanceFrequency`).

**Checks.**

- Measure from an order to its execution with `[Debug] LogOrders=1`, with
  `ResponsiveOrders` off and on: about 500 ms before, about 100 ms after.
- Skirmishes on both sides at normal, slowest and fastest speed: units move and fight,
  buildings train and research, Fate powers, pause, quick save and load; the game's own speed
  stays the same (ticks per second).
- A campaign mission with its scripts and a cinematic.
- A replay recorded with the patch, played without it to the end, and an old one with it.
- A LAN game: the patch stays off and says so in its log.

## A page for each mod

**Status: Done** (mod manager 0.2.0, 2026-11-28)

**Goal.** The window was cramped: the game, the mod list and Play in one 640 × 600 column, and a
mod's settings in a box over all of it. Give each mod its own page, with a proper description
and a clear layout for its options.

**Design.**

- The window grows to 920 × 620. A sidebar on the left stays in view: the title, the game with
  its status, the mods with a tick box each (a click on the name opens its page), Open mods
  folder, the status line and Play.
- The game's page, shown at start: the game folder with Change / Find game, the mods the game
  starts with, and a line on how to use the pages.
- A mod's page: its name, version and the game build it was made for, a "Use this mod" switch
  and any warning; then its description, its settings in a panel per group (label and hint on
  the left, the control on the right: a switch, the resolution between arrows, or the key
  editor's button), Reset to defaults, "What it does", and a link to the mod's folder. It is
  laid out by the height of its text and scrolls with the wheel and with the keyboard focus.
- Each setting is written to the mod's `.ini` as it is changed, so there is no Save / Cancel.
- The key editor and the folder chooser stay boxes over the window, centered in it.
- `mod.json`: an option's `group` names the heading of its panel; `features` lists what the mod
  does as `{title, text}`.

**Files.** `launcher/ui.c` (layout and painting), `launcher/main.c` (pages, saving on change,
the wheel), `launcher/launcher.h` and `launcher/mods.c` (groups, features), `launcher/text.c`
(strings), `tools/imports/user32.def` (`CharUpperBuffW` for headings),
`mods/the-one-patch/mod.json`, the READMEs.

**Checks.** Screenshots at 96 DPI in English and Russian: both pages, scrolling, Tab focus and
the key editor; the `.ini` files after clicking the switches, the resolution, Reset and the
mod's switch. Not checked: the folder chooser on screen, and other DPIs.

## Hotkeys (The One Patch)

**Status: In progress.** Phase 1, the key editor and `Hotkeys.ini`, is done (0.4.0). Phase 2,
keys in tooltips and on buttons, is mostly done (0.5.0 to 0.7.0). Phase 3, grid keys, is a
proposal.

The plan is [HOTKEYS.md](../mods/the-one-patch/HOTKEYS.md).
