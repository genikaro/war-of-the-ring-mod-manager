# Hotkeys: design

**Status: phase 1 is built and checked in the game** (The One Patch 0.4.0): the key editor in
the mod manager, `Hotkeys.ini`, and the DLL that applies it. **Phase 2 is mostly built**:
tooltips show the key after the name (0.5.0, checked in game); letters on the building panels'
buttons and on ability buttons (0.6.0) are checked in game; keys in ability tooltips are built
but not checked on their own; letters on unit and worker orders and on the worker build page
(0.7.0) are checked on the Light side. Letters and tooltip keys on the Fate powers are checked in
game (2026-11-29). Of phase 3, grid keys are built as the **Grid** preset (2026-12-02, checked
in the mod manager, not yet in game); the rest is a proposal. The addresses are for the Russian `Rings.exe` 1.01.0011; the database
facts are from the same install's `Database\Hotkeys.lqr`.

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

**Presets** live in `hotkeys.json` and take effect as soon as they are picked from the list
under the keys: **Original** (every default, which also resets all keys) and **Grid** (phase 3,
below). A preset's `note`, if any, is said under the list when it is picked. The list's box names
the preset the keys match, or **Custom** when they match none; before a preset replaces keys of
the player's own the editor keeps them, and the **Custom** entry brings them back. Until 2026-12-02 the second preset was **Q W E R instead of
F1-F4**, which put every key on `F1`-`F4` on `Q W E R` (the hero abilities and the units of the
11 buildings that train on `F1`-`F3`) and moved Garrison to `Y`, Build Citadel to `K`, Build
Elven Sanctuary to `V` and Build Goblin Hovel to `C`; Grid does the same for those keys and
puts every other panel on the grid too.

**Import and export** (2026-12-02): **Export…** writes the editor's keys to a file the player
picks, in the format of `Hotkeys.ini`; **Import…** reads a file with a `[Keys]` section, sets
every key back to the game's and then the file's keys. Neither reaches the game until **Save**.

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
- **A letter on** each button that has a key: the 12 action slots, the hero ability buttons,
  the Fate powers button and the idle worker button (built, `src/key_letters.c`, for building
  panels, abilities, orders, the worker build page, the Fate powers and those two buttons).
  Hero portraits could
  show `F5`-`F9`. **Keys on
  buttons** on the mod's page turns the letters off (`[Interface] KeysOnButtons`).
- **Which button has which key**: by what the button trains or researches (below). The few
  keys that are orders rather than units or research (Guard, Patrol, Upgrade…) need a short
  table of their own.
- **Drawing.** The letters use the game's own font, made and placed by the text code that
  `src/interface.c` already patches, so they scale with the interface and stay in the 4:3 area.

**Done when** every button with a key shows it, in both places, on both sides, and the letter
changes when the key is changed. The tooltip half is checked in a Light skirmish: the Citadel's
worker «Работник-человек (F1)», heroes «Фродо Бэггинс (F)» and «Гимли (G)», a worker's orders
«Удержание позиций (H)», «Охрана (Y)», «Патрулирование (T)», «Сбор ресурсов (Z)»; Force attack,
which has no key of its own, showed none (it now shows the attack-move key as a hint). The Dark side and research buttons are not checked yet.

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

**Letters on the buttons** (`src/key_letters.c`: the building panel, checked in a Dark
skirmish; ability buttons, checked with abilities on `Q W E R`, including Aragorn's passives
showing `W` and `E` until learned).

- **Drawing.** Every console button (vtable `0x727130`) has a text of its own that the game
  never draws: its font id at `+0x1A8` is -1. Setting a font with `0x5B6E06` (`esi` = widget,
  `ebx` = Fonts id, or -1 to drop it) and a text with `0x5B6E8B` makes the button draw the text
  over its icon. Alignment is at `+0x188` / `+0x18C`, size at `+0x190` and margins at `+0x194` /
  `+0x198` (floats, fractions of the screen). The laid-out glyphs are at `+0x1B0` (8 dwords) and
  are drawn whatever the font id: the layout `0x5B6EC1` rebuilds them for any non-empty text, even
  with no font, and keeps the old ones when the text is empty. So giving a slot back needs an
  empty text, its font, and `0x5B7449` (`esi` = widget + `0x1B0`) to free the glyphs. The 12 action slots are controls `0x23`-`0x2E` of
  the console (screen 5); they sit in a row of 16 widget pointers (the 12 slots, then the 4
  overlays `0x7A0`-`0x7A3`). The idle worker button is control `0x1C`, Fate powers `0x06`.
- **The building panel's layout is a table.** `0x52749E` builds it when a map loads: at
  `0xBC1568`, 12 entries of `{kind, id}` (8 bytes) for each of the 41 building types (a row is
  `0x60` bytes; the type is the building's `+0xF0`). Units the building trains (its record's
  `+0xF8`-`+0x10C`) fill the first free slots, each research goes to the slot in its own record
  (`+0x44`), the upgrade fills from the end, and slots 8-11 get the special kinds. The click
  handler `0x49BE69` reads an entry with `0x5277B8` (`ecx` = type, `edx` = slot, the table on the
  stack), and the panel fill `0x4A5812` copies the row and swaps a finished research for its
  next level (`+0x10` of a technique's record is the next level's id).

  | Kind | The button | Key |
  | --- | --- | --- |
  | 1 | Trains or summons unit `id` | Its training key (`src/hotkey_buttons.h`) |
  | 2 | Researches technique `id` | Its research key; later levels share the first level's |
  | 4 | Upgrades the building | `UPGRADE_BUILDING` |
  | 6 | Demolishes it (yes / no buttons `0xDC` / `0xDD`) | `DEMOLISH_BUILDING` |
  | 7 | Ejects its garrison | `EJECT_ALL_GARRISONED_UNITS` |
  | 5, 8, 9 | Cursor modes (rally and others) | None |

- **When it is shown.** `[0xB52080]` is the console object, 0 outside a match. `0x4B9C1A` (no
  arguments) returns what is selected: 1 a building (`[0xB506DC]`, owner from its vtable
  `+0x24`, compared with the local player `[0xB50618]`), 2 only workers (the worker build keys
  work only then), 3 one other unit, 4 a mixed group, 5-6 other panels; `0x496EEF` picks the
  panel's fill function by it. The console's `+0xB4F4` is its side (1 Light, 2 Dark). The console
  keeps its widgets from `+0x43C` (controls `0xC2`, `0xEE`, 0-2, ...), the 12 slots at `+0x4F4`
  and their 4 overlays (`0x7A0`-`0x7A3`, over slots 0-3) at `+0x524`.
- **Abilities.** With one unit or a mixed group selected, `0x4A6591` fills slots 0-3 with the
  abilities of the unit (or the group's current type) and the overlays with the purchase / use
  frames. A click on control `0x23`-`0x26` calls `0x49D343` with 0-3, as the keys
  `USE_BATTLE_GEAR_1`-`4` do (callbacks `0x466DCE`...); `0x43A85D` finds the unit's ability whose
  BattleGear record has that `SpecificIndex` (`+0x20`). So slot N has the key of
  `USE_BATTLE_GEAR_N+1`, and an ability's tooltip (title set at `0x4AAC7A`) the key of its
  `SpecificIndex`: `src/hotkey_abilities.h` lists the 53 ability names, with the BattleGear id of
  the 13 passive ones. Text id 7300 is both the Wraith's Darkness and a Black Vault research, so
  the tooltip picks by what is selected.
- **Passive abilities have a key only until bought.** `0x49D343` first checks whether the player
  has bought the ability (bit `gear id` of the bit set at player record `+0x348`, its bits at `+8`,
  `0x40A9D2`; the player record is `[0xB505E4+4] + player × 0x560`, in use when `+0x90` is not
  -1). If not, the key buys it when the player can afford it (`0x5425AE` compares the record's
  purchase costs, `0x517F78` sends the order); the hero panel shows the purchase overlay on every
  ability not bought. Once bought, the key uses an ability only when its spell's `UsageType`
  (Spells record `+0x38`, read by `0x541E40`: item `+0x18` → `+0xC` → `+0x38`) is 1 (clicked with a
  target) or 2 (without); 0 is passive and 3 context-sensitive. So the letter shows on an ability
  not bought, or bought and clicked; the tooltip does the same with the passive abilities' ids.
  The letters check the unit's own list: the first selected unit of the current type
  (`[0xB506D4]`, a Units id compared with `[[unit+0xD0]]`) in the selection list `0xB5064C`, its
  abilities at `+0xDA0` (item `[0]` a BattleGear id; BattleGear records at `[0x750F70]`, `0x74`
  bytes, `SpecificIndex` at `+0x20`). Both lists are linked lists of `{next, ?, element}` nodes,
  walked without the game's iterators (`0x4B7986`, `0x5301DE`), which also move a cursor at the
  list's `+0x24`. This covers abilities that research gives too, such as the Rangers' Camouflage,
  which the Units table does not list.
- **A trap: stale letters.** The first build showed "F1", "F2"… on a hero's ability buttons. They
  were the training keys of the building selected before: the patch gave the slots their font
  back (-1) but left its text, and the layout kept drawing it with no font. The game itself draws
  no key on any button: it sets no text on the ability buttons or their overlays, reads key
  entries only in the key screen (`0x48C5A8`, `0x48C7D4`), and only the `DIK_Keys` table holds
  key names.
- **Orders.** The click dispatcher `0x49AFB5` picks a handler by selection kind: `0x49BE69`
  (building), `0x49C0C1` (workers), `0x49C746` (one unit), `0x49CB8B` (mixed group), `0x49D208`,
  `0x49CA69`. Workers and other units share slots 8-11: 8 Force attack (cursor mode 4, no key),
  9 Hold ground (`0x51723F`, as `HOLD_GROUND`'s callback), 10 Guard (mode 2), 11 Patrol (mode 3);
  workers also have slot 7 Harvest (mode `0xA`, as `HARVEST`). `0x4A63D0` fills the workers'
  slots 7-11 with art `0x139`, `0x136`, `0x13D`, `0x138`, `0x13A` (Light) or `0x12A`, `0x127`,
  `0x12E`, `0x129`, `0x12B` (Dark). No key callback sets cursor mode 4 (the keys set modes 1, 2,
  3, 5, 6 and `0xA`), so Force attack really has no key; `FORCEATTACKMOVE_MODIFIER` (`A`) only
  changes a move order while it is held. The button now shows that key as a hint, and its
  tooltip title (GameConsole 8100, «Принудительная атака») ends with it, because both attack on
  the way.
- **The Dark Banner.** Slots 0-3 of a unit call `0x49D343` with the slot, as the
  `USE_BATTLE_GEAR_N` keys do. Before it looks at the unit's abilities, it starts placing a War
  Post (building 1, `0x4AFB39`, the Dark Banner, GameConsole 3000) when the unit is a Goblin
  Slavemaster (Units 50, `0x32`) and the slot is 0; the click handler gives that button a
  building's tooltip (`0x49C7BE`). So the Slavemaster's slot 0 always has `USE_BATTLE_GEAR_1`.
- **The worker build page** is not in the action slots: with only workers selected, buttons
  `0x68`-`0x76` in the console's middle (where a group's portraits are otherwise; `0x67` is the
  worker's portrait) build entries 1-15 of the side's list. The lists are at `0xBC1468` (Light)
  and `0xBC1468 + 0x80` (Dark), 16 entries of `{kind, Buildings id}` (kind 3, added at run time by
  `0x4CA226`); `0x497301` checks the building can be placed and `0x4AFB39` starts placing it, as
  each `BUILD_*` key's callback does (`push id; pop eax; call 0x4AFB39`), so
  `src/hotkey_buttons.h` maps the 25 Buildings ids to their keys. In a Light skirmish the list
  held the worker itself first (`{1, unit 39}`, the portrait), then the buildings, with one
  `{0, 0}` gap; a building whose key is unbound (Elven Sanctuary in a profile that gave `E` to
  ability 3) shows no letter.
- **The Fate powers panel.** With nothing selected and the panel open (selection kind 5: no unit,
  no building, console `+0x438` set), the panel fill `0x4A4C74` puts the side's powers in slots
  0-4 in a fixed order, and its click handler `0x49D208` casts them by slot: Light Blind,
  Brambles, Heroic Legacy, Blessed Wind, Ent (`GlobalSpells` 4, 6, 5, 3, 1); Dark Bog, Murder of
  Crows, Vile Surge, Obelisk, Balrog (7, 8, 2, 9, 0). Each `FATE_*` key's callback
  (`0x467B37`-`0x467CA8`) casts the same id through `0x4B049F` (`esi` = `0xB520F0`). A slot is
  filled only when the player has the power: `0x54509E` (`ecx` = `0xB73FD8`, `eax` = player, the
  power on the stack) checks the byte at `+1`, then the bit of a bit set per player at
  `+4 + player × 12`, its bits at `+8`; `0x544DB1` (can it be cast now) only greys the button.
  The hover code (`0x4A7DA9`) opens the tooltip `0x4AB15B` (`GlobalSpells` records at
  `[0x751108]`, `0x80` bytes; the title's text record at `+0x2C`), whose title is set at
  `0x4AB1A0`; the titles are the powers' names, GameConsole 9000-9040 (Light) and 9500-9540
  (Dark).
- **Unit and research keys.** `src/hotkey_buttons.h` maps 34 units and 38 research chains to
  their keys, from the key callbacks. The Citadel's worker key (`0x467780`) picks the worker by
  race (units `0x25`-`0x27`); the Dark side's slave is Goblin Hovel's key.
- Two traps for the search: capstone stops at the first byte it cannot decode unless
  `skipdata` is on (whole-code scans silently miss most of the exe), and `0x46C3EA` lies past
  `0x46C400`. The registration code is not one pattern: the first key of a function often has a
  `mov` between the callback and the slot id, so a byte scan misses it; follow the instructions.

`src/hotkey_titles.h` maps 144 title ids to hotkey slots: every key whose callback trains,
summons or researches (each level of a research chain, which share a key), the order buttons,
the workers' build menus by building name, and the Fate powers (added on 2026-11-29; the first
version was made from units, research and buildings only and missed them). After a title is
set the patch appends the live table's key and keeps the id, so the game skips the title while
the same thing stays under the pointer.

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

- **Grid keys: built as the Grid preset** (2026-12-02). The first idea was a mode in the DLL
  (`[Keys] Grid=1`) in which `Q W E R` / `A S D F` / `Z X C V` press whatever button is in that
  slot. It is not needed: a building's buttons never move, so the preset gives each key the
  letter of its button's slot once, in `hotkeys.json`, and the DLL applies it like any other
  keys. It works on any layout, because scan codes are positions, and the letters from phase 2
  show it on every button. The slots, read from `Rings.exe`:

  - **The action panel** (4 × 3) is filled per building type when a map loads (`0x5273DE`,
    reading the Buildings and Techniques tables): slot 9 Eject when the building is
    garrisonable, slot 10 the rally point when it trains units or has a gather point, slot 11
    Demolish, slot 8 a tower's attack when it has a defense; then the units it trains in the
    first free slots (`UnitProduced1`-`6`); each first-level research in the slot of its
    `SpecificIndexForPurchasing`; and the upgrade (`PromotesTo`) in the last free slot from 11
    down. So the Citadel is worker `Q`, Frodo `W`, Gimli `E`, Aragorn `R`, Legolas `A`, Gandalf
    `S` at every level, as the game's log of slot `{kind, id}` pairs showed for level 5; the
    Fortress is Gollum, Witch-king, Ka Mara, Grishnákh on the top row and Saruman under, as
    captured in game. Every research is on its slot by default already.
  - **The worker build page** is two rows of 8 buttons (`0x67`-`0x76`): the worker's portrait,
    then 7 buildings, and under it a gap and up to 7 more. Its lists are filled at `0x44BC5D`
    (`{kind, Buildings id}`, Light at `0xBC1468`, Dark at `+0x80`): Light Citadel, Mill,
    Foundry, Tower, Camp, Barracks, Dwarf Hall, *gap*, Forge, Ranger Post, Wilderness Outpost,
    Nature's Haven, Elven Sanctuary, House of Lore; Dark Goblin Hovel, Slaughterhouse, Smelter,
    Orc Mound, Beast Lair, Fortress of Mordor, Dark Arsenal, *gap*, Tower, Breeding Pit, Shadow
    Lair, Black Vault, Troll Den. Grid gives the rows `Q W E R T Y U` and `A S D F G H J`.
  - **Orders.** Hero abilities `Q W E R` (slots 0-3); Hold ground, Guard and Patrol `X C V`
    (slots 9-11; Force attack in slot 8 has no key). Harvest (slot 7, `F`) keeps `Z`, because
    `F` is on the build page that workers see at the same time. Enter a building has no
    button and moves from `R` (ability 4) to `B`. Upgrade is `C`, its slot on the Camp and the
    Tower; on the Citadel and the Fortress the upgrade is in slot 9 (`X`), but `X` is Everyone
    out, which may not share with Upgrade. The held `A` and `S`, Demolish and Kill keep their
    keys.
  - **Function keys** (2026-12-04). With the abilities and the training keys on letters,
    `F1`-`F4` are free: heroes 1-3 are selected with `F1`-`F3`, and quick save and quick load
    move to `F5` and `F8`, as in most games. Heroes 4 and 5 get no key, since hero 4's `F8` is
    quick load's now.
  - **Shared keys.** The game registers keys per input context (`0x46886C`). Context 1 gets the
    common keys, then the unit orders and hero abilities (`0x46A6B1`), then the build keys of
    the local player's side only (`0x469768` when the player record's `+0xAC` is 1, Light;
    `0x469A37` when it is 2, Dark), so the two sides' build keys never meet. Context 2 gets the
    same without build keys. By their keys, context 1 is the workers' and context 2 the other
    units' (which selection picks which context is not traced). A context is copied into one
    table, one callback per key, modifiers and press or release (`0x7E8D98`, 16 slots of
    `{callback, argument}` per key), by `0x5FB7CE`, which overwrites; so on a shared key the
    build key wins in context 1. Hero abilities on `Q W E R` therefore never stand in the build
    page's way (workers have no abilities, and context 2 has no build keys), but the game's
    rules forbid them to share, so the editor marks them and the preset's note says why. With workers selected,
    `A` and `S` start placing a Forge and a Ranger Post (Light) or a Tower and a Breeding Pit
    (Dark) as well as being held; the default `A` already did that for the Dark Arsenal.
- **A second key for any action**, registered with the same callback.
- **Mouse buttons 4 and 5**, which `DIKeys` does not have.
- **Finer conflict rules.** Hero abilities could share keys with worker build menus: the input
  contexts above say they never meet in play. Still to check in game: a hero and a worker
  selected together, and whether the editor should then stop marking them.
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
- **Grid keys on by default?** No. The game's keys stay the default and the grid is a preset.

## Open questions

- Does setting a key in the live table take effect at once, or only when the registrations run
  again (on selection change, or on the next mission)? This decides whether phase 1 can apply
  changes without restarting the game.
- Is the conflict check at `0x48C5A8` the only one? Does it read `FriendGroups` one way or both
  ways, and does it really stop at the first conflict (the Goblin Hovel case)?

Answered in the game: **OK** in the key screen saves the profile at once (closing the game
saves nothing), and the action panel is 4 × 3. Answered in the code: when two registrations in
one context share a key and modifiers, the later one fires (`0x5FB7CE` overwrites the key's
entry); see the Grid keys in phase 3.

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
| `0xBC1568`, `0x5273DE`, `0x5277B8` | The building panel's table (`{kind, id}` × 12 per building type), the function that builds it on map load (its units loop is at `0x52749E`), and its reader |
| `0x44BC5D`, `0xBC1468` | Fills the worker build pages (`{kind, Buildings id}` × 16, Light, then Dark at `+0x80`), called on map load from `0x49600C` |
| `0x5FBB60`, `0x5FC01C`, `0x5FB7CE`, `0x7E8D98`, `0x5FB8E7` | The input manager: register a key in a context (appended to its list); set a key's callback in the live table (overwrites); the live table (`0x80` bytes per key: 16 `{callback, argument}` by Ctrl, Shift, Alt and press or release); call a key's callback |
| `0x49BE69`, `0x4A5812` | The building panel's click handler and fill function |
| `0xB52080`, `0x4B9C1A`, `0x496EEF` | The console object; what is selected (1 a building, 2 only workers, 3 one other unit, 4 a mixed group); the panel fill dispatcher |
| `0x4A6591`, `0x49D343`, `0x43A85D` | Fill the ability buttons (slots 0-3); use ability N (from a click or `USE_BATTLE_GEAR_N+1`); find the unit's ability with `SpecificIndex` N |
| `0xB5064C`, `0xB506D4`, `0x750F70` | The selected units (a linked list); the Units id whose abilities the panel shows; BattleGear records (`0x74` bytes) |
| `0xB505E4`, `0x55CCE5`, `0x40A9D2`, `0x5425AE` | The players (records of `0x560` at `[+4]`); a player's record; a bit set's test (bought abilities at `+0x348`); can the player afford an ability |
| `0xB506DC`, `0xB50618` | The selected building; the local player |
| `0x5B6E06` | Set a widget's font (`esi` = widget, `ebx` = Fonts id or -1) and lay its text out again |
| `0x516F09` | Queue a command (`0xB5070C`, id, kind 1 train / 2 research / 3 upgrade, building) |
| `0x40771D` | The call in the frame function that `src/key_letters.c` hooks |
| `0x4A4C74`, `0x49D208` | Fill the Fate powers panel (slots 0-4 by side); cast the power of a clicked slot |
| `0xB73FD8`, `0x54509E`, `0x544DB1`, `0x4B049F` | The Fate powers; does the player have a power; can it be cast now; cast it (`esi` = `0xB520F0`) |
| `0x4A7DA9`, `0x4AB15B`, `0x751108` | The Fate powers' hover code; their tooltip's fill; the `GlobalSpells` records (`0x80` bytes) |

To list the table again, from the Reforged repository's `tools`:
`python lqr.py list Hotkeys` (with `REFORGED_INSTALL` pointing at the game).
