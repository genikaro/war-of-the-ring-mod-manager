# Features

Plans for the mod manager and its mods, written before they are built (see `CLAUDE.md`). Each
feature has a status: **Planned**, **In progress** or **Done**, with the version it shipped in.
Newest first. A large design may live in its own file, linked from here.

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
