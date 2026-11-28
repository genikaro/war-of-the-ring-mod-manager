# The One Patch

The main patch for War of the Ring: modern resolutions first, then keys, fixes and
quality-of-life changes.

## Features

**Any resolution, defaulting to the desktop's.** The game only knows eight fixed display
modes (640×480 to 1600×1200 in the original executable, or a fixed widescreen list in
community-patched ones), and a size it does not know falls back to the default mode. The patch
makes every fullscreen mode mean the configured size, so the game renders at your monitor's
native resolution. The 3D view uses the real width/height, so units and buildings are not
stretched.

**A wide screen shows more of the battlefield (Hor+).** The game keeps a fixed horizontal
field of view, so a 16:9 screen used to see the same width as 4:3 and less height. The patch
widens the camera on the battlefield instead: the vertical view is the 4:3 one and the sides
show more (60° → 75° horizontally at 16:9). The main menu's 3D scene and cutscenes keep the
game's framing, which fills the screen without showing the empty space around their sets.

**Menus and the HUD keep their 4:3 shape.** The interface is laid out in normalized
coordinates for a 4:3 screen and was stretched to the width of a wide screen. With the patch it
is drawn at its true proportions in a 4:3 area centered on the screen: menus get dark bars at
the sides, and in game the console sits in the middle of the bottom edge while the world fills
the whole screen. Clicks, the mouse cursor, text, word wrap and the minimap's markers follow
the same layout, and labels shrink to fit their boxes as the game intends (it measured them
against the full screen width, so long Russian labels spilled out). Some parts follow the
screen instead:

- the **dimming behind in-game menus** (Esc, objectives) covers the whole screen;
- the **cinematic bars** of cutscenes span the whole width; the speakers' frames stay in the
  4:3 area, with their animated 3D heads drawn inside them;
- the **hero portraits** stay at the right edge and the **messages** at the top-left corner,
  the same distance from the screen's edge as at 4:3; the portraits can be clicked there.

**The loading screen's flames burn on the runes.** Two flames etch the ring, one along the top
row of runes and one along the bottom row, from the ring's left end to its right. The game
draws them with whatever field of view the last 3D camera had. That is 45° only on the first
frame after the game starts; then the scenes being loaded (or the battlefield, after a mission)
leave 58–75°, which lifted both flames a row too high: the bottom row's flame burned on the top
runes, the top row's above the ring, and neither reached the ring's ends. This happens without
the patch too, at any resolution. Menus now draw their effects at 45°, and on a wide screen
they stay inside the 4:3 area like the rest of the interface.

**Change any key, for every profile.** Settings → **Hotkeys: Change…** lists all 204 keys the
game lets players change, in 30 groups (camera, unit orders, hero abilities, each building…), in
English or Russian, with a line on what each does and a search by action or by key. Click a row
and press the new key. When two keys would clash by the game's rules, it names the other key
and offers to swap, take the key or keep both; keys that already clash are shown in amber,
including five clashes in the game's own defaults. **Hero abilities on Q W E R** is one click,
with the keys it displaces moved to free ones, and **The game's keys** resets everything. A
cheat sheet page lists every key to print. The keys are saved in `Hotkeys.ini` and apply to
every profile; without that file each profile keeps its own keys, as without the patch. A
change made in the game's own key screen is written back to `Hotkeys.ini`.

**Tooltips say which key presses the button.** The title of a button's tooltip ends with its
key, for example «Гондорский мечник (F1)» or «Патрулирование (T)»: units to train or summon,
research at every level, the order buttons and the workers' build menus. The key is the one in
use, so it follows a change in the editor.

**Buttons show their key.** With one of your buildings selected, each button on its panel has
its key drawn over the icon (units, heroes, research at every level, upgrade, demolish, eject),
as do the idle worker and Fate powers buttons. With a hero or other unit selected, its ability
buttons show the ability keys, and an ability's tooltip title ends with its key too; a passive
ability shows its key only until it is learned, since the key learns it. Units' and workers'
orders (Hold ground, Guard, Patrol, Harvest) and the workers' build page show their keys too.
**Keys on buttons** in the Settings window turns the letters off. Grid keys are planned in
[HOTKEYS.md](HOTKEYS.md).

## Settings

`TheOnePatch.ini`, next to the DLL. The mod manager's **Settings** button edits all but the
`[Debug]` ones:

| Key | Default | Meaning |
| --- | --- | --- |
| `[Display] Width`, `Height` | `0` | Render resolution in pixels; `0` uses the desktop's. |
| `[Display] WidenView` | `1` | `1` shows more to the sides on a wide screen (Hor+); `0` keeps the game's view. |
| `[Interface] Keep4x3` | `1` | `1` keeps menus and the HUD 4:3 and centered; `0` stretches them as the game does. |
| `[Interface] ShowKeys` | `1` | `1` ends a button's tooltip title with its key; `0` leaves the titles as the game writes them. Not in the Settings window yet. |
| `[Interface] KeysOnButtons` | `1` | `1` draws each button's key over its icon (**Keys on buttons** in the Settings window); `0` draws none. |
| `[Debug] KeyFont`, `KeySize`, `KeyAlignH`, `KeyAlignV`, `KeyMarginX`, `KeyMarginY` | `2`, `30`, `1`, `1`, `4`, `3` | The look of the keys on the buttons: Fonts table id, text size and margins in thousandths of the screen, and the game's alignment values. Read every couple of seconds, so they can be changed while the game runs. `KeyTune=1` also logs the console's widgets. |
| `[Debug] LogScreens` | `0` | `1` logs every screen as it opens (by its Screens table index), plus details for research: 3D model viewports and moving quads. |

`Hotkeys.ini`, also next to the DLL, is written by the key editor and by the patch when the
game saves a profile's keys. It lists the keys that differ from the game's, by the names in
`hotkeys.json` (`GUARD=G`, `QUICK_SAVE=Ctrl+Q`, `GARRISON=` for no key); see
[HOTKEYS.md](HOTKEYS.md). Delete it to let each profile keep its own keys again.

`TheOnePatch.log` is written next to the DLL on every start: the settings, the resolution, the
camera's field of view, how many patch sites were applied, and when keys were set from
`Hotkeys.ini`.

## Checked

On Windows 11 at 1920×1080 with the Russian `Rings.exe` 1.01.0011 (SHA-256 `7d9e30a7…b435a`,
itself a community widescreen-patched executable): the main menu, single player menu,
skirmish setup, a skirmish match (selection, unit portraits, command card, tooltips, minimap
markers and clicks, cursor), loading a saved game, the in-game menu and objectives, the Light
campaign map and its first mission (hero portrait, messages and their line wrapping, mission
cinematic). The loading screen's flames on the first load and on a skirmish started from the
menus, at 1920×1080 and 1440×1080.

Keys, at 1920×1080: keys from `Hotkeys.ini` in the game's own key screen; a key changed there
written back to `Hotkeys.ini` on **OK**; a moved key (the tech tree on `K`) working in a Light
skirmish; tooltip titles with keys on the Citadel's buttons and a worker's orders; keys drawn on
the building panels of both sides, and on Aragorn's ability buttons (`Q W E`, the passives `W`
and `E` gone once learned).

## Known issues and next steps

- **Not checked yet:** save/load menus, campaign briefings, victory/defeat screens, chat, and the
  Evil side's campaign. Anything still drawn the stretched way will show up there first.
- The in-game resolution list now has one entry, the configured size.
- **Keys:** tooltips are checked on the Light side only (the Citadel, heroes, a worker's
  orders). The keys on the building panel's buttons and on ability buttons (passives until
  learned) are checked in game, and the keys on unit and worker orders and on the worker build
  page on the Light side; not checked on their own are the keys in ability tooltips. Next: grid
  keys ([HOTKEYS.md](HOTKEYS.md)).
- **No windowed mode.** The game never reads `Fullscreen` in `Rings.ini`: it always runs
  exclusive fullscreen on the main screen.
- Only one executable has been tried. Another build of `Rings.exe` may have different code at
  the patched addresses; the patch then skips those sites and says so in the log.

## How it works

The DLL is loaded by the loader before the game starts and changes code only in memory. Every
site is checked against the bytes the game has there first. Addresses are for `Rings.exe`
1.01.0011.

**Resolution** (`src/resolution.c`)

| Address | What it is | Patch |
| --- | --- | --- |
| `0x5A64E0` | Mode index (`eax`) → width (`*edi`), height (`*esi`); used to list the adapter's modes, size the back buffer and answer "how big is the screen" | Indices 2–9 return the configured size |
| `0x5A65C7` | `Rings.ini` Width/Height → mode index; unknown sizes become index 4 | Always index 2 |

**View** (`src/view.c`)

| Address | What it is | Patch |
| --- | --- | --- |
| `0x557212` | Main camera: field of view (`0xB4D200`, horizontal, radians) and aspect → projection (`0x5A9274`) and culling frustum (`0x5A9550`) | The field of view it loads at `0x557287` is widened so the vertical view is the 4:3 one, while the console screen is shown (its instance's byte `+0x31`) |

**Interface** (`src/interface.c`). `GET_RENDER_SIZE` (`0x5A6453`, `ecx` = &width, `eax` =
&height) answers the screen size to everything. The patched sites lay the interface out in a
4:3 width (height × 4/3), moved right by half the spare width:

| Where | What it does |
| --- | --- |
| `0x5DD183` calls in `0x5DCBC4`, `0x5DCC34`, `0x5DCCAE`, `0x5DCD12`, `0x5DCD50` | A quad's pixel rectangle (`+0x84`…`+0x94`) is redone from its normalized one (`+0x74`…`+0x80`) before its four screen-space vertices are built; a quad without art (`+0x9C` = 0) covering the whole width keeps the whole screen |
| `0x5D2880`, `0x5D0E97` | Lays out a text line: left edge = width × anchor (`+0x2C`), aligned; then places each glyph |
| `0x5D183F` | A text box's clip rectangle |
| `0x5D2189`, `0x5D200E`, `0x5D230F`, `0x5D2489`, `0x5D0AE9` | Text measuring for word wrap and the caret |
| `0x5D1C2B` | Builds a text; its normalized width (`+0x20`), which the game checks against the label's box to shrink the font, is pixels / width |
| `0x5C546D` … `0x5C5A70` (10) | Interface mouse handlers: pointer pixel → normalized |
| `0x46C6ED`, `0x46C73F`, `0x46C90A` | The game's pointer helpers: "is the pointer over the HUD", minimap clicks |
| `0x496D3A`, `0x5DA78F` | The icon that follows the pointer, and the cursor |
| `0x4B7C86`, `0x4B70D7` calls in `0x498A83`, `0x498DBD`, `0x49AA49`, `0x499A76`; the vertices in `0x499D8D` | Minimap markers, alerts and the camera frame, remapped from stretched pixels into the interface area |
| `0x47220C` | The messages panel's pixel size, for scrolling by whole pixels |
| `0x5EF291` call in `0x5C99DD` | A 3D model's viewport in a screen: screen width × normalized x, remapped into the interface area when drawn on the screen |
| `0x555CE1` | A cutscene speaker's 3D head: viewport = screen size × its frame's normalized rectangle |

**Screens at the edges.** Screens open through `0x5C8D2F` (Screens table index on the stack);
every widget starts in `0x5CE8B9` with its normalized rectangle at `+0x50`…`+0x68`, and each
update re-reads its position from the layout's animation track (`0x5DBE63`, called from the
widget update `0x5CE9FF`; the size from `0x5DBF25` right after). Widgets created while
`SCREEN_GAME_CONSOLE_HERO_PORTRAITS` (12) or `SCREEN_GAME_CONSOLE_MESSAGES` (60) opens are
remembered with their side, and their tracked x is moved by half the spare width, so their
quads and texts follow. For `SCREEN_CINEMATIC_BARS` (57), widgets starting at the left edge
move left and grow by the spare width, so the bars span the screen; the others stay put. A
screen's own hit test
(`0x5CA0FB`) checks the pointer against rectangles made when it opened (a list at `+0x2C0`);
for screens 12 and 60 the point moves back by the same shift first, so clicks reach the moved
widgets.

The battlefield view widens only while the console screen (5) is shown. The patch checks that
screen's visible byte only while the remembered instance is still there: starting a new game
frees the console, and 0.3.0 read the freed memory and could crash on the game's first frame.

Left to the game's own math, which is right for a full screen: the 3D world and what is drawn
in it (selection circles, the selection box). Health bars have not been looked at yet.

**Interface effects** (`src/effects.c`). Sprite effects placed by screens (effect widgets,
vtable `0x727500`; the pool at `0xBF7900`, drawn by `0x648594`) live in a small 3D space: the
camera stands at (0, −5, 0) looking along +y, z up. Their projection is copied from the last
camera (`0x74FC30`, kept by `0x5A9550`) with the aspect set to 1.25.

| Address | What it is | Patch |
| --- | --- | --- |
| `0x5A9550` call at `0x407D0B` in `0x407B9D` | Menus' effects projection (the loading screen included) | Field of view 45°, the engine's default, instead of the last camera's; narrowed to the 4:3 area on wide screens |
| `0x5A9550` call at `0x407B3A` in `0x4078D6` | The HUD's effects projection | The battlefield camera's field of view without Hor+; narrowed to the 4:3 area |

**Keys** (`src/hotkeys.c`). A profile's keys are a table at profile + `0x4E0`: one {scan code,
modifier mask, enabled} per slot of `Hotkeys.lqr`, from `+4`. While `Hotkeys.ini` exists, the
patch sets every key, from the file or the game's defaults, each time the game fills a table:

| Address | What it is | Patch |
| --- | --- | --- |
| `0x4673B7` call at `0x55EB9C` | Load a profile's keys (the defaults `0x467401`, then the saved table) | Then the keys from `Hotkeys.ini` |
| `0x467401` calls at `0x55E8A9`, `0x4022A0` | The defaults, for a new profile and for the live table (`0xB51450`) at start | The same |
| `0x46736C` call at `0x55EA28` | Save a profile's keys | Then the keys that differ from the defaults are written to `Hotkeys.ini` |

The defaults the patch compares against come from calling `0x467401` on a table of its own.
When a profile becomes active the game copies its table into the live one and registers every
key again (`0x413271`, `0x46886C`), so the keys from the file are the ones that work.

**Tooltip keys** (`src/tooltips.c`). The tooltip fill functions set a title with `0x5B6CAA`
(`ecx` = text id, `esi` = the title widget); the ten calls that do it for the two tooltips'
titles (`0x4AAB86` … `0x4ABA76`) go through the patch. When the text id is in
`src/hotkey_titles.h` (made from the game's database and its key registrations), the patch
takes the resolved title from the widget's string at `+0x1D8`, adds the key from the live table
(`0xB51454`), sets it with `0x5B6E8B` and puts the text id back at `+0x184`, so the game leaves
the title alone while the pointer stays on the same button.

**Keys on the buttons** (`src/key_letters.c`). A call in the frame function (`0x40771D`) goes
through the patch. Console buttons have a text the game never draws (font id -1 at `+0x1A8`);
the patch gives the slot buttons a font (`0x5B6E06`) and the key as text. While one of the
player's buildings is selected (`0x4B9C1A` returns 1), each of the 12 action slots gets the key
of what the building's panel table (`0xBC1568`, `{kind, id}` per slot and building type) puts
there: a unit or research by `src/hotkey_buttons.h`, or upgrade, demolish and eject. While a
unit or a mixed group is selected (3 or 4), slots 0-3 are its abilities and get the keys
`USE_BATTLE_GEAR_1`-`4`, except passive ones already learned (by the unit's own abilities, the
player's bought set and the spells' `UsageType`), and an ability's tooltip title the key of its
place (`src/hotkey_abilities.h`). Units and workers (2) get Hold ground, Guard and Patrol in slots
9-11, and workers Harvest in slot 7 and the build page in the console's middle (buttons
`0x68`-`0x76`, from the side's build list at `0xBC1468`). Otherwise the buttons get their font
back, with no text, so other panels that reuse them show no letters. See
[HOTKEYS.md](HOTKEYS.md).
