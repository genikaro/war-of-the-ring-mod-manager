# Hotkeys: design

**Status: phase 1 is built and checked in the game** (The One Patch 0.4.0): the key editor in
the mod manager, `Hotkeys.ini`, and the DLL that applies it. **Phase 2 is half built** (0.5.0):
tooltips show the key after the name; the letters on the buttons are not done. Phase 3 is a
proposal. The addresses are for
the Russian `Rings.exe` 1.01.0011; the database facts are from the same install's
`Database\Hotkeys.lqr`.

The game's hotkeys have three problems:

1. **They are not shown.** No button and no tooltip says which key presses it.
2. **It is not clear what each key does.** One panel mixes three key schemes, some labels are
   duplicated, wrong or missing, and nothing explains the keys you hold while clicking.
3. **They are hard to change.** The key screen is hidden in the profile editor. There are no
   presets and no mouse buttons, each action gets only one key, keys can't be shared, and each
   building's actions must be changed one at a time.

The plan below fixes them in three phases. Phase 1 needs almost no reverse engineering. Phase 2
is the main research work. Phase 3 builds on both.

## What the game has

### The Hotkeys table

`Database\Hotkeys.lqr` holds 230 hotkeys in 242 slots (the slot is the hotkey's id
everywhere: in profiles, in the exe's tables, in the registration code). Its columns:

| Column | Meaning |
| --- | --- |
| `GroupType` | The group the key screen lists it under (`HotKeyGroups`). |
| `InterfaceTextID` | Its name, an id in the `Hotkeys_Text` table of `Archives\Text.H2O`. |
| `ListingOrder` | Order within the group. |
| `DefaultKey`, `DefaultModifier` | Default key (`DIKeys` record → DirectInput scan code) and modifier (`DIModifiers` record → mask). |
| `KeySuffixTextID` | Always 0. |
| `GroupName`, `FriendGroups` | The conflict rule: the key's own letter, and the letters of the keys it may share a key with. |

The game's key screen shows six groups; 26 more keys are cheats in a hidden group:

| Group (`HotKeyGroups`) | Name in the game | Keys | Letter |
| --- | --- | --- | --- |
| Interface | Игра | 79: camera, volume, music, pause, menus, chat and voice messages, quick save/load, selection, control groups, heroes | `I` |
| Building | Строительство | 77: training, research and hero summoning in each building, plus upgrade, demolish, cancel, rotate, eject | `a`–`r` (one per building), `B` (all buildings) |
| Unit | Войска | 13: orders and hero abilities | `U` |
| Light worker | Работники: Свет | 13: build menu | `G` |
| Dark worker | Рабы: Тьма | 12: build menu | `E` |
| Fate | Волшебство | 10: Fate powers | `A` (Light), `C` (Dark) |
| Chat | Общение | none; the chat keys are under Игра | |
| Cheat | (hidden) | 26: debug keys, `Ctrl+B` places a Balrog, etc. | `C` |

**How conflicts work.** A key may share its key only with keys whose letters are in its
`FriendGroups`. The lists are symmetric, except that the two rotate-building keys list friends
that do not list them back. Nearly all interface keys (`I`) have no friends, so their keys must
be unique. Unit orders (`U`) are friends with every building and with Fate, but not with the
worker build menus (`G`, `E`). That is right for orders a worker can receive too (Harvest,
Guard). It is too strict for hero abilities, which no worker has.

**The default schemes**, by context:

| Context | Default keys |
| --- | --- |
| Unit orders | Guard `G`, Patrol `T`, Hold ground `H`, Garrison `R`, Harvest `Z`, Battle cry `Backspace`, Kill unit `Alt+X` |
| Held while clicking | `A` attack-move, `S` walk instead of run |
| Hero abilities | `F1`–`F4` |
| Training (every building) | `F1`, `F2`, `F3` in button order |
| Research | `Q W E R` / `A S D` (attack and armour first) |
| Summoning heroes | Initials: `A` Aragorn, `F` Frodo, `D` Gandalf, `G` Gimli, `L` Legolas; `G` Gollum, `S` Ka Mara, `M` Saruman, `R` Grishnakh, `L` Witch-king |
| Worker build menus | Mostly the building's initial (`B` barracks, `C` camp, `F` foundry), otherwise a free letter (`J` forge) |
| Fate powers | `Q W E R`, and `A` for Ent / Balrog |
| Buildings | Upgrade `U`, Demolish `Alt+X`, Cancel training `Backspace`, Eject `T`, Rotate `[` `]` |
| Control groups | `Ctrl`+digit assign, `Shift`+digit add, digit select |
| Heroes | `F5`–`F9` select the hero summoned 1st–5th |
| Camera | Numpad: `4`/`6` rotate, `8`/`2` zoom, `7`/`1` tilt, `5` reset; arrows scroll; `Ctrl+L` follow |
| Other | `` ` `` Fate panel, `I` idle worker, `.` next building, `Space` events, `Ctrl+A` units on screen, `Ctrl+C` combat units, `Alt+H` tech tree, `Ctrl+Q`/`Ctrl+W` quick save/load, `\` health bars, `'` tower range |

Keys are DirectInput scan codes, which name a key's position, not its letter. `Q` is the key
left of `W` on any layout, so on a Russian keyboard it is `Й`. That makes grid keys (phase 3)
work the same on every layout. `DIKeys` has 144 keys and no mouse buttons. Its codes for `F11`,
`F12` and the extra key left of `Z` are two lower than DirectInput's (85, 86, 84 instead of 87,
88, 86), so those keys can't be set from the game's own screen.

### The key screen

`SCREEN_MENU_CONTROLS` (Screens table index 16, `menu_controls.lsr`) is titled «Управление».
It can only be reached from the profile editor, through its Controls button
(`CONTROL_EDIT_PROFILE_MENU_CONTROLS_BUTTON`). It has a list of groups, a list of the group's
keys, **Reset** and **OK**. You pick a key, press a new one, and if that key is taken against
the rules the game asks whether to take it from the other key, which is then left unbound.

### Where keys are kept

Each player profile (`PlayerProfiles\<name>.wrp`, magic `LIQDPLRP`, version 1.8) stores its
keys at offset `0x103`: a `u32` count (242), then one `{i32 scan code, u32 modifier mask,
u32 enabled}` per slot. There is no checksum. The game copies the profile's table into the
live table that its input uses (`0x413271`).

The modifier masks are `LCtrl 1`, `RCtrl 2`, `Ctrl 3`, `LShift 4`, `RShift 8`, `Shift 12`,
`LAlt 16`, `RAlt 32`, `Alt 48`, and their sums for combinations; 0 is no modifier.

### What is only in the code

No table links a button to its hotkey. Which button a key presses is hard-coded in the
registration functions (`0x468EBF`–`0x46C3FA`), which call the input manager with a key, a
modifier and a callback. The tooltip (`CONTROL_TOOLTIPS_L_*`: title, subtitle, requirements,
description, food/ore/Fate cost) has no key line. The command panel has 12 action slots
(`CONTROL_CONSOLE_ACTION_PANEL_0`–`11`), up to 8 hero ability buttons
(`CONTROL_CONSOLE_UNITS_HERO_BATTLEGEAR_BUTTON_0`–`7`), a Fate powers button and an idle
worker button.

## Why each problem happens

**Not shown.** The tooltip has no field for a key and buttons draw no letter. The game could
not add one easily either, because which button uses which key exists only in code.

**Not clear.**

- One building's panel can mix three schemes: training on `F1`–`F3`, research on
  `Q W E R A S D`, heroes on their initials. Workers use initials, which change with the side.
- `A` and `S` are not commands you press. You hold them while giving an order. The key screen
  calls both «Переключатель» (a switch), and the Alt+R profile switch has the same label as
  `S`: «Переключатель "шаг/бег"».
- The defaults break the game's own rules five times. `Space` is both "go to events in turn"
  and "go to the last event", and both are interface keys, which may not share, so only one of
  them can work. Patrol shares `T` with both Tower build keys, Garrison shares `R` with Build
  Citadel, and attack-move shares `A` with Build Dark Arsenal; those are unit orders against
  worker build menus, which the rules keep apart.
- Tower attack range (`'`) has no name (`---`). The text table also has
  unfinished names (`хххMake passive`) and names for actions that have no key at all
  (previous/next unit, select all idle workers, deselect, go to selection, game speed).

**Hard to change.**

- The key screen is in the profile editor, not in Options, so it is easy to miss.
- Every building's training, research and summoning keys are separate entries: 70, plus 25
  worker build keys, changed one by one.
- One key per action, keyboard only, no presets, no export. The keys belong to one profile.
- Conflicts are by group, so they are too coarse (see the example below). A conflict also
  leaves the other key unbound without saying so in game.

### Example: a real profile

This is what one profile on this machine has changed:

| Key | Default | Now |
| --- | --- | --- |
| Hero abilities 1–4 | `F1`–`F4` | `Q W E R` |
| Quick save / load | `Ctrl+Q` / `Ctrl+W` | `F5` / `F8` |
| Select hero 1 / 4 | `F5` / `F8` | none (taken by quick save / load) |
| Garrison | `R` | none (taken by ability 4) |
| Build Elven Sanctuary | `E` | none (taken by ability 3) |
| Build Dark Arsenal | `A` | none |

Garrison and Build Elven Sanctuary lost their keys to abilities 4 and 3, although a hero's
ability and a worker's build menu hardly ever meet. **Build Goblin Hovel** still has `E`, the
same as ability 3, which the rules forbid. The game's conflict check (`0x48C5A8`) returns one
conflicting key, so the screen probably resolves only the first conflict it finds.

## How other games do it

| Game | What it does |
| --- | --- |
| StarCraft II | Standard, Grid and Classic profiles; the key is in every tooltip; conflicts are shown in red; profiles are files players share. |
| Warcraft III Reforged | A grid option, and `CustomKeys.txt` for any key. |
| Age of Empires IV | Grid keys as a preset, and the key letter on every button. |
| [War of the Ring Reforged](https://github.com/genikaro/war-of-the-ring-reforged) | Grid keys by key position with the letter in the button's corner (`docs/SKIRMISH.md`, "Grid hotkeys"). |

They have the same three parts in common. The key is printed where you look, there is one
simple scheme (a grid) for every panel, and keys live in a file players can share.

## Phase 1: change keys in the Mod Manager

Low risk. The DLL only rewrites the key table after the game loads it; it does not touch input.

**A Hotkeys window.** A new `hotkeys` option type in `mod.json` puts a **Hotkeys: Change…**
row in The One Patch's Settings. The window (`launcher/hotkeys.c`, drawn in `launcher/ui.c`)
lists every key:

- in 30 groups by what you have selected: camera, game, chat, selection, control groups, unit
  orders, hero abilities, Fate powers per side, any building, each side's worker build menu and
  each building. Names are in English or Russian, following the rest of the mod manager;
- with a line on what each key does, shown under the list for the row under the pointer. The
  held keys say "(hold)";
- with a search box that matches the action, the group or the key itself (`F1`, `Ctrl+Q`);
- click a row and press a key, with Ctrl, Shift or Alt if you want (`Esc` cancels). The window
  reads the scan code from the key message, so it records the same key the game sees on any
  layout;
- a changed key has a gold mark, a **↺** button back to the game's key, and a **×** button that
  removes it;
- a key that breaks the rules names the other key, with **Swap**, **Take it** (the other key is
  left without one) and **Keep both**. Because the game's own defaults break the rules, the
  window warns rather than refuses: a key that shares against the rules is shown in amber,
  with the reason under the list;
- a **Cheat sheet** link writes `Hotkeys.html` next to the DLL, with every key by group, and
  opens it.

**Presets** live in `hotkeys.json` and are applied with **Use**: **The game's keys** (every
default, which also resets all keys) and **Hero abilities on Q W E R**. The second moves the
keys that would clash to free ones: Garrison to `Y`, Build Citadel to `K`, Build Elven Sanctuary
to `V` and Build Goblin Hovel to `C`. **Grid** is added in phase 3.

**`Hotkeys.ini`**, next to the DLL. It lists only keys that differ from the game's defaults, so
the file is short and easy to share; every key it does not list has its default. Names are the
table's, without `HOTKEY_`. Keys use DirectInput's names without `DIK_` (`tools/dik.h`: `Q`,
`F5`, `BACK`, `NUMPAD5`, `GRAVE`). An empty value removes the key.

```ini
[Keys]
USE_BATTLE_GEAR_1 = Q
USE_BATTLE_GEAR_2 = W
USE_BATTLE_GEAR_3 = E
USE_BATTLE_GEAR_4 = R
QUICK_SAVE = F5
QUICK_LOAD = F8
SELECT_HERO_ONE = Ctrl+F5
SELECT_HERO_FOUR = Ctrl+F8
GARRISON = Y
CYCLE_ALERTS =
```

Modifiers are `Ctrl`, `Shift`, `Alt` (either side), `LCtrl`, `RCtrl`, `LShift`, `RShift`,
`LAlt`, `RAlt`, joined with `+`. Without a `Hotkeys.ini` the DLL leaves the keys alone, and
the window starts from the keys of the most recently saved profile, which it reads but does not
change (and says so under the list).

**In the game.** After the game reads a profile's keys (`0x4673B7`) or makes the defaults for a
new profile (`0x467401`), the DLL sets all 204 keys, from `Hotkeys.ini` or the defaults, with
the game's own setter (`0x4672F7`). The live table copied from it and the game's key screen
then agree. When the game writes the keys to a profile (`0x46736C`), the DLL writes the
differences to `Hotkeys.ini` too, so a change made in the game's key screen is not lost.

The game saves the keys into the profile as usual, so the profile keeps them when the game is
played without the mod (see Decisions).

**`hotkeys.json`**, in the mod's folder: what the window needs, so the Mod Manager does not
read the game's archives. It has the groups, the presets, and for each key its id and name, the
group it is listed in, its letter and friends and its default (copied from the table), and its
name and description in English and Russian. The names and descriptions are written for this
project, not copied from the game's text, because the project ships no game content; they can
also be clearer than the game's. The DLL needs only the ids and names, which
`tools/hotkey-names.ps1` writes to `src/hotkey_names.h`.

**Done when:**

- [x] a key changed in the Mod Manager reaches the game: the live key table read from the
  running game's memory after saving the Q W E R preset plus a changed key;
- [x] it shows in the game's key screen (Guard `J`, Garrison none, hero abilities `Q W E R`) and
  works in a skirmish (the tech tree, moved from `Alt+H` to `K`, opened on `K`);
- [x] a key changed in the game's key screen is in `Hotkeys.ini` afterwards: **OK** there saves
  the profile at once, and the patch wrote `GUARD=Y` back. (Closing the game saves nothing.)
- [x] a preset applies, and **The game's keys** gives the defaults;
- [x] without `Hotkeys.ini` the game's keys are what they would be without the mod.

## Phase 2: show keys in the game

The main reverse-engineering work.

- **Tooltips** get the key after the title in brackets, for example «Патрулирование (T)»
  (built, `src/tooltips.c`, `[Interface] ShowKeys`). Brackets rather than a middle dot, which
  the game's font may not have.
- **A letter in the corner** of each button that has a key: the 12 action slots, the hero
  ability buttons, the Fate powers button and the idle worker button. Hero portraits show `F5`–
  `F9`. A setting turns the letters off (`[Interface] ShowKeys`).
- **Which button has which key**: by what the button trains or researches (below). The few
  keys that are orders rather than units or research (Guard, Patrol, Upgrade…) need a short
  table of their own.
- **Drawing.** The letters use the game's own font, made and placed by the text code that
  `src/interface.c` already patches, so they scale with the interface and stay in the 4:3 area.

**Done when** every button with a key shows it, in both places, on both sides, and the letter
changes when the key is changed. The tooltip half is checked in a Light skirmish: the Citadel's
worker «Работник-человек (F1)», heroes «Фродо Бэггинс (F)» and «Гимли (G)», a worker's orders
«Удержание позиций (H)», «Охрана (Y)», «Патрулирование (T)», «Сбор ресурсов (Z)»; Force attack,
which has no key, shows none. The Dark side and research buttons are not checked yet.

### What phase 2 builds on

Found in the code; the tooltip part is now built on it.

**Keys are registered per selection.** `0x46886C` registers every key into a set of input
contexts, one per kind of selection: common sets (`0x46963E`, `0x468D86`, `0x468E1C`,
`0x469165`, `0x469CDB` and others), then one function per kind:

| Function | Keys it registers |
| --- | --- |
| `0x46A6B1` | Unit orders and hero abilities |
| `0x469768`, `0x469A37` | Light workers' and Dark slaves' build menus (with Harvest, Kill unit) |
| `0x46A4C1`, `0x46A5B4` | Light and Dark Fate powers |
| `0x46C066`, `0x46C192`, `0x46C2BE` | Citadel, Forge, Wilderness Outpost |
| `0x46B75E`, `0x46B7FD`, `0x46B9F0` | Goblin Hovel; Orc Mound and Beast Lair; Fortress of Mordor |
| `0x46BAEB`, `0x46BC46`, `0x46BDA1` | Dark Arsenal, Black Vault, Breeding Pit |
| `0x46B6EA`, `0x46B89C`, `0x46B90C`, `0x46B980` | Barracks, Beast Lair, Shadow Lair, Troll Den |
| `0x46BECD`, `0x46BF41`, `0x46BF7E`, `0x46BFF2`, `0x46C3EA` | Dwarf Hall, Ranger Post, Elven Sanctuary, Nature's Haven, House of Lore |

Each registration is `0x5FBB60(context, layer, key, enabled, modifiers, callback)`, with the
key, modifiers and enabled flag read from the live table (`0x46733F`, `0x46734E`, `0x46735D`,
each `ecx` = table, slot id on the stack).

**A key's callback says which button it presses.** Every training and summoning key's
callback is `push unit; call 0x467886`, and every research key's is
`push technique; call 0x4679D6`, with an id of `Units.lqr` or `Techniques.lqr`. For example
the Barracks' Swordsman key passes 7 (`UNIT_G_GONDOR_SWORDSMAN`), Aragorn's 0x10
(`UNIT_G_HERO_ARAGORN`), and the Forge's attack upgrade 1 (`TECHNIQUE_IRON_BLADES`). So the button
that trains unit X or researches technique Y has the key whose callback passes X or Y, and the
mod can build that table from the code alone. The other keys' callbacks are their own small
functions (Guard `0x465F6B`, Patrol `0x46709D`, a hero ability `0x466DCE`…).

**Every key a player can change is registered here**, apart from the camera keys, Pause, the
music tracks, Go to the last event and Tower attack range, which the game probably reads
elsewhere by their slot (not checked). An earlier version of this page said House of Lore's
research keys were never registered; they are, by `0x46C3EA`, which the first scan of the
registration code stopped just short of.

**Tooltips.** The tooltip screen (vtable `0x7217D0`) keeps two tooltips, at `+0x2E8` (left)
and `+0x390` (right). `0x4AA1F7` collects each one's widgets (title text at `+0x44`, subtitle
`+0x4C`, requirements `+0x88`, …). The fill functions (`0x4AA529`–`0x4AC019`, one per kind of
thing under the pointer) set the title with `0x5B6CAA` (`ecx` = text id of the GameConsole
table, `esi` = widget). That resolves the id (`0x597564`, text table, id, string) into the
widget's own string at `+0x1D8` (UTF-16: capacity, buffer, length in characters) and keeps the
id at `+0x184`; `0x5B6E8B` sets a widget's text from any such string. A title's id comes from
`InterfaceTextIDs.lqr`: a unit's `InterfaceTextIDUnitName`, a technique's `InterfaceTextIDName`,
a building's `InterfaceTextIDName`, or an order button's own record
(`INTERFACE_TEXT_ID_ACTION_PANEL_UNITS_GUARD_MODE` …).

**Letters on the buttons: not found yet.** What is known about the action panel:

- Its 12 slots are button widgets (vtable `0x727130`) with control ids `0x23`–`0x2E` at
  `+0x44`; they sit in a row of 16 widget pointers (the 12 slots, then the 4 overlays
  `0x7A0`–`0x7A3`). A slot's icon is a render node at `+0x178`; `0x5CE873` sets an icon by art
  id (`edi`, kept at `+0x17C`), but the building panel's icons are set another way (`+0x17C`
  stays `-1`). A slot does not store what it trains or researches.
- The console hover function `0x4A8096` handles the production queue by walking the selected
  building's queue (`+0xDA0`, items whose first dword is a unit id) and research in progress
  (`0x4411D0` / `0x4411F7`), placing each with a runtime record (`0x66A7C0` unit, `0x66A800`
  technique: `+0x20` / `+0x40` is the queue widget's index). After that it loops over 14 widgets
  at `+0x604` with 12-byte descriptions at `+0xBB60` (type 0–4, id, extra), written by
  `0x4A3E..` and `0x4A45B1..`; but the object found holding the slot row has no widgets at the
  `+0x514`… fields that function reads, and its table does not describe the Citadel's buttons,
  so the building panel's own fill code is still to be found.
- Two traps for the search: capstone stops at the first byte it cannot decode unless
  `skipdata` is on (whole-code scans silently miss most of the exe), and `0x46C3EA` lies past
  `0x46C400`.

`src/hotkey_titles.h` maps 134 title ids to hotkey slots: every key whose callback trains,
summons or researches (each level of a research chain, which share a key), the order buttons,
and the workers' build menus by building name. After a title is set the patch appends the
live table's key and keeps the id, so the game skips the title while the same thing stays
under the pointer.

**Testing it needs someone at the game, on the main screen.** The game never reads its
`Fullscreen` setting (the setting object at `0x80F504` is only made and destroyed), so it
always runs exclusive fullscreen on the main screen, switching it to the game's resolution;
test at the desktop's resolution. It reads the absolute Windows cursor, minimizes when it loses
focus, and draws nothing while in the background; ordinary screen captures of it are black.
Its screenshot key only sets a flag (`0x80E5A4`) that the next frame acts on, which also works
from outside while a screen eats the key. The game takes `-map <name>` and `-replay <file>` on
its command line (`0x401DE0`), not yet tried in front.

**Testing it needs someone at the game.** The game draws nothing while its window is in the
background, so a test can't watch the HUD while someone works on the other screen. The game
also takes `-map <name>` and `-replay <file>` on its command line (`0x401DE0`); `-map
MP02_Bilbos_Bluffs` did not visibly start a match in a background window, which is worth trying
again with the window in front.

## Phase 3: grid keys and more

- **Grid keys.** `Q W E R` / `A S D F` / `Z X C V` press the action slot in that position,
  whatever is selected. That replaces about 95 keys: each building's training, research and
  summoning keys and the worker build keys. It is one setting (`[Keys] Grid=1`) and a preset.
  It works on any layout, because scan codes are positions, and the letters from phase 2 make
  it learnable at a glance. The action panel is 4 columns × 3 rows (seen in game). One thing
  to settle first: new keys for `A` and `S`, which are held while clicking and would clash with
  the grid's middle row.
- **A second key for any action**, registered with the same callback.
- **Mouse buttons 4 and 5**, which `DIKeys` does not have.
- **Finer conflict rules.** Hero abilities could share keys with worker build menus. Before
  allowing it, test what the game does when both are live (a hero and a worker selected
  together).
- **The key screen under Options**, as a button next to the others.
- **Actions the game named but never gave a key**: previous/next unit, select all idle
  workers, deselect, go to selection, game speed.

## Decisions

- **One `Hotkeys.ini` for every profile, or one per profile?** Recommended: one for all, like
  the rest of the mod's settings. Per profile could come later as `[Keys.<profile>]`.
- **Should the mod's keys reach the profile file?** The game saves the keys with the profile,
  as it does after a change in its own key screen. The alternative is to set them only in the
  live table, but then the game's key screen shows different keys from the ones that work.
  Recommended: let the game save them. The game writes its own profile, and the Mod Manager
  still changes nothing in the game folder.
- **Grid keys on by default?** Recommended: no. The game's keys stay the default and the grid
  is a setting and a preset.

## Open questions

- Does setting a key in the live table take effect at once, or only when the registrations run
  again (on selection change, or on the next mission)? This decides whether phase 1 can apply
  changes without restarting the game.
- Is the conflict check at `0x48C5A8` the only one? Does it read `FriendGroups` one way or both
  ways, and does it really stop at the first conflict (the Goblin Hovel case)?
- When two live registrations share a key, which one fires?

Answered in the game: **OK** in the key screen saves the profile at once (closing the game
saves nothing), and the action panel is 4 × 3.

## Rings.exe addresses

All for 1.01.0011. Found by reading the code; phase 1 checks each site's bytes before patching,
as the other patches do.

| Address | What it is |
| --- | --- |
| `0x55E987`, `0x55EAA8` | Profile save and load (keys at file offset `0x103`) |
| `0x4672F7` | Set a key: `eax` = id, `edx` = modifier mask; on the stack the table, scan code, enabled |
| `0x46732D`, `0x467340`, `0x46734F`, `0x46735E` | A key's entry, scan code, modifier, enabled |
| `0x46736C`, `0x4673B7` | Write / read a key table to / from a profile file |
| `0x467401` | Defaults: `0x467411` (hard-coded part), then `0x4674D5`, which reads `Hotkeys.lqr` through `0x66A720` (a record: `+0x14` key, `+0x18` modifier), `0x66ACE0` (scan code) and `0x66AD00` (mask) |
| `0x4672C8` | Copy a key table |
| `0x413271` | Copies the profile's table (profile `+0x4E0`) into the live table (object `0xB51450`, entries from `0xB51454`; 242 × 12 bytes) |
| `0x468EBF`–`0x46C3FA` | Registration functions: each calls the input manager `0x5FBB60` (key, enabled, modifier, callback, …); for example `0x46B7FD` registers id `0x73` |
| `0x5167F1`–`0x517F21` | Builds the modifier mask from the keys held |
| `0x47121E`–`0x4714C7` | The key screen's handler (gets screen 16 through `0x48C0AF`; the current profile is `0x55F965(0, 1) + 0x4E0`) |
| `0x48C5A8` | Conflict check: the conflicting id, or −1 |
| `0x46D6FE` | The "take this key?" dialog; its yes / no callbacks are `0x4713E3` / `0x4713F5` |
| `0x46886C` | Registers every key into its input contexts; the per-selection functions are listed under "What phase 2 builds on" |
| `0x467886`, `0x4679D6` | Train or summon a unit (`Units.lqr` id), research a technique (`Techniques.lqr` id): what the building keys' callbacks call |
| `0x4AA1F7`, `0x5B6CAA` | A tooltip's widgets (title text at `+0x44`); set a widget's text by text id (`ecx`), as the tooltip fill functions do for titles |
| `0x4AAB86`, `0x4AAC7A`, `0x4AB09C`, `0x4AB1A0`, `0x4AB2CA`, `0x4AB36B`, `0x4AB40E`, `0x4AB6DC`, `0x4AB75E`, `0x4ABA76` | The calls that set a tooltip's title, which phase 2 hooks (`src/tooltips.c`) |
| `0x5B6E8B`, `0x597564` | Set a widget's text from a string (`esi` = widget); a text table's string for an id |
| `0x55EB9C`, `0x55E8A9`, `0x4022A0`, `0x55EA28` | The calls phase 1 hooks (`src/hotkeys.c`): load a profile's keys, defaults for a new profile, defaults for the live table at start, save a profile's keys |

To list the table again, from the Reforged repository's `tools`:
`python lqr.py list Hotkeys` (with `REFORGED_INSTALL` pointing at the game).
