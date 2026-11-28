# Features

Plans for the mod manager and its mods, written before they are built (see `CLAUDE.md`). Each
feature has a status: **Planned**, **In progress** or **Done**, with the version it shipped in.
Newest first. A large design may live in its own file, linked from here.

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
