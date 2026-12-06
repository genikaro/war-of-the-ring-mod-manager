# The One Patch

The main patch for War of the Ring: modern resolutions first, then keys, fixes and
quality-of-life changes. Screenshots of the game without and with it are in the
[main README](../../README.md#before-and-after) and the [gallery](../../docs/GALLERY.md).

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
game's framing; the main menu's scene loses the six small volcanoes its map places in mid-air,
which on a wide screen hang in the sky.

**Menus and the HUD keep their 4:3 shape.** The interface is laid out in normalized
coordinates for a 4:3 screen and was stretched to the width of a wide screen. With the patch it
is drawn at its true proportions in a 4:3 area centered on the screen: menus get dark bars at
the sides, and in game the console sits in the middle of the bottom edge while the world fills
the whole screen. Clicks, the mouse cursor, text, word wrap, the minimap's markers and the
cooldown sweeps over abilities follow the same layout, and labels shrink to fit their boxes as the game intends (it measured them
against the full screen width, so long Russian labels spilled out). Some parts follow the
screen instead:

- the **dimming behind in-game menus** (Esc, Load, Save, Settings, Objectives) covers the whole
  screen;
- the **cinematic bars** of cutscenes span the whole width; the speakers' frames stay in the
  4:3 area, with their animated 3D heads drawn inside them;
- the **hero portraits** stay at the right edge and the **messages** at the top-left corner,
  the same distance from the screen's edge as at 4:3; the portraits can be clicked there.

**A smaller HUD, if you like.** **HUD size** on the mod's page (`[Interface] HudScale`) draws
the console at the bottom of the screen at 90, 80 or 75 % of its size, centered on the bottom
edge, so more of the battlefield shows above it. The tooltips that sit on the console shrink
with it. Its buttons, texts, key letters, minimap, 3D portrait and cooldown sweeps all follow,
and clicks land on what is drawn.

**The loading screen's flames burn on the runes.** Two flames etch the ring, one along the top
row of runes and one along the bottom row, from the ring's left end to its right. The game
draws them with whatever field of view the last 3D camera had. That is 45° only on the first
frame after the game starts; then the scenes being loaded (or the battlefield, after a mission)
leave 58–75°, which lifted both flames a row too high: the bottom row's flame burned on the top
runes, the top row's above the ring, and neither reached the ring's ends. This happens without
the patch too, at any resolution. Menus now draw their effects at 45°, and on a wide screen
they stay inside the 4:3 area like the rest of the interface.

**The ground is there from the first frame.** The game works out which patches of ground are
in view only when the camera moves, with whatever view was set at that moment. At the start of
a game that was the 4:3 view from before the console was shown, so the sides of a wide screen
had no ground, and sometimes the loading screen's view, so there was no ground at all, until
the camera moved. The patch works it out again whenever the view itself changes.

**Faster loading.** Most of a map's load was spent waiting for the loading screen's flames:
they run along the ring's runes to show the progress, but at most a whole ring in 4 s, and the
game waited for them to reach the end after the map was ready. With the patch they keep up with
the real progress (a whole ring in 0.5 s at most), so a skirmish is ready in 3 s instead of
5 s, the main menu's scene in 1 s instead of 4 s, and a saved game in 7 s instead of 8 s.

The game also reads most of its data a field at a time, often 4 bytes, and every read is two or
three calls into Windows (five for a file inside an archive). Once a file turns out to be read
that way (32 small reads), the patch reads the rest of it in one go and the game's own in-memory
file mode serves the remaining reads; the game gets the same bytes. The game's database now
loads in about 40 ms instead of 0.8 s. Files read in big blocks (music, speech), files of which
only a header is read, files over 32 MB, the archives themselves and movies are read as before.
The log says how long the database and each map took to load.

**Two crashes of the original game are gone.** The game writes a crash dump into its folder
when it crashes, and two crashes showed up there without any mod:

- **in missions** (Siege of the Iron Hills, twice): when a unit's path is shortened to the
  farthest waypoint it can walk to in a straight line, the waypoints before it are removed; when
  that waypoint was not ahead of them, the removal ran off the end of the path and crashed. The
  patch checks first and keeps such a path as it is. Only a path that would have crashed is
  treated differently, so replays and multiplayer stay in step;
- **on quitting**: the shutdown frees the units before a part of the game that still looks
  units up; the lookup now finds none instead of reading freed memory.

**Orders are carried out at once in single player.** The game sends your orders as a turn
every 200 ms and carries a turn out two turns after it was sent, even with no other player to
wait for: every move, attack, unit trained or research started happened 0.4-0.6 s after the
click, as if over a slow connection. In single player the patch sends your turn just before it
is carried out, so orders happen at the next turn, within 0.2 s. The game's simulation and
speed are the same, replays recorded with the patch play without it, and multiplayer games and
replays being watched keep the game's own turns. See [ORDERS.md](ORDERS.md).

**Change any key, for every profile.** On the mod's page, **Hotkeys: Change…** lists all 204 keys the
game lets players change, in 30 groups (camera, unit orders, hero abilities, each building…), in
English or Russian, with a line on what each does and a search by action or by key. Click a row
and press the new key. When two keys would clash by the game's rules, it names the other key
and offers to swap, take the key or keep both; keys that already clash are shown in amber,
including five clashes in the game's own defaults. Two presets are one click each:
**Original** puts every key back to the game's, and **Grid** gives each button the key of its
place on the panel: `Q W E R` / `A S D F` / `Z X C V` on the action panel (training, research,
hero abilities, Hold ground `X`, Guard `C`, Patrol `V`) and `Q W E R T Y U` / `A S D F G H J`
on the workers' build page; it also puts quick save and quick load on `F5` and `F8` and selects
the first three heroes with `F1`-`F3`. A preset takes effect as soon as it is picked; keys that match no
preset show as **Custom**, which also brings your own keys back after trying a preset.
**Export…** writes the keys to a file to share or keep, and
**Import…** reads one back. A cheat sheet page lists every key to print. The keys are saved in
`Hotkeys.ini` and apply to every profile; without that file each profile keeps its own keys, as
without the patch. A change made in the game's own key screen is written back to `Hotkeys.ini`.

**Tooltips say which key presses the button.** The title of a button's tooltip ends with its
key, for example «Гондорский мечник (F1)» or «Патрулирование (T)»: units to train or summon,
research at every level, the order buttons, the workers' build menus and the Fate powers. The
key is the one in use, so it follows a change in the editor.

**Buttons show their key.** With one of your buildings selected, each button on its panel has
its key drawn over the icon (units, heroes, research at every level, upgrade, demolish, eject),
as do the idle worker and Fate powers buttons. With a hero or other unit selected, its ability
buttons show the ability keys, and an ability's tooltip title ends with its key too; a passive
ability shows its key only until it is learned, since the key learns it. The Goblin
Slavemaster's Dark Banner (War Post) shows the first ability key, which places it. Units' and
workers' orders (Hold ground, Guard, Patrol, Harvest) and the workers' build page show their keys
too. Attack has no key of its own in the game, so its button shows the key you hold while
ordering a move to attack on the way (`A`), as a hint. On the Fate powers panel, each power
shows its key (`Q W E R`, and `A` for the Ent or the Balrog, unless changed).
**Keys on buttons** on the mod's page turns the letters off. Grid keys are planned in
[HOTKEYS.md](HOTKEYS.md).

**Health bars your way.** The game shows a unit's or building's health bar only while it is
selected or under the pointer (your own units only under the pointer), and every bar while the
health bars key (`\`) is on. The mod's page has a Health bars panel: **When to show**
(*When selected*, the game's way; *When damaged*, also on everything hurt; *Always*, the key
turned on at the start), **Where** (*Under*, the game's way, or *Above*), **Color** (*By
health*, green, yellow and red, or *Player color*; poisoned units stay purple and burning
buildings orange) and **Fit the bar to the building** (a building's bar about as wide as the
building on the screen, so a tent's is short and a fortress's long, and bars shrink as the
camera zooms out). The key now covers buildings too, and on a wide screen bars keep the size
they have at 4:3.

**Heroes easier to spot (optional).** Two switches in the Heroes panel on the mod's page, both
off by default. **Glow under heroes** lights the ground under every hero you see, yours or the
enemy's, with a soft glow in its owner's color, as in Warcraft III. **Gold frame on hero health
bars** puts a gold frame around a hero's health bar; the bar shows when any unit's would and is
as big.

## Settings

`TheOnePatch.ini`, next to the DLL. The mod's page in the mod manager edits all but the
`[Debug]` ones:

| Key | Default | Meaning |
| --- | --- | --- |
| `[Display] Width`, `Height` | `0` | Render resolution in pixels; `0` uses the desktop's. |
| `[Display] WidenView` | `1` | `1` shows more to the sides on a wide screen (Hor+); `0` keeps the game's view. |
| `[Interface] Keep4x3` | `1` | `1` keeps menus and the HUD 4:3 and centered; `0` stretches them as the game does. |
| `[Interface] HudScale` | `100` | The console and the tooltips over it, in percent of the game's size (**HUD size** on the mod's page: 100, 90, 80 or 75); anything from 50 to 100 works. Used while `Keep4x3=1`. |
| `[Interface] ShowKeys` | `1` | `1` ends a button's tooltip title with its key; `0` leaves the titles as the game writes them. Not on the mod's page yet. |
| `[Interface] KeysOnButtons` | `1` | `1` draws each button's key over its icon (**Keys on buttons** on the mod's page); `0` draws none. |
| `[Game] ResponsiveOrders` | `1` | `1` carries out single player orders at the next turn (**Responsive orders** on the mod's page); `0` keeps the game's two turns of delay. |
| `[Game] FastLoading` | `1` | `1` lets the loading screen's flames keep up with the load and reads files whole that the game reads a few bytes at a time; `0` keeps the game's own loading. The log gives the load times either way, for comparing. Not on the mod's page. |
| `[HealthBars] Show` | `0` | When the health bars show: `0` while selected or under the pointer, as the game shows them; `1` also on every damaged unit and building; `2` always (the health bars key starts on). |
| `[HealthBars] Place` | `0` | `0` under units and buildings, as the game draws them; `1` above them. |
| `[HealthBars] Colors` | `0` | `0` green, yellow or red by health; `1` the owner's player color. |
| `[HealthBars] Scale` | `0` | `1` makes a building's bar about as wide as the building on the screen; `0` keeps the game's width for every building. |
| `[Heroes] Bar` | `0` | `1` puts a gold frame around a hero's health bar, which shows when any unit's would; `0` leaves it like any other unit's. |
| `[Heroes] Glow` | `0` | `1` lights the ground under every visible hero with a soft glow in its owner's color; `0` draws none. |
| `[Debug] HeroGlowSize`, `HeroGlowAlpha` | `220`, `255` | The glow's radius in hundredths of the hero's selection ring and its strength (0-255); read again every second with `LiveHealthBars=1`, for tuning. |
| `[Debug] LiveHudScale` | `0` | `1` reads `[Interface] HudScale` again every second while the game runs, to compare sizes in one game. |
| `[Debug] LogHealthBars` | `0` | `1` logs the boxes of the first units and buildings drawn, for research. |
| `[Debug] LiveHealthBars` | `0` | `1` reads `[HealthBars]` again every second while the game runs, with `HealthBarsAboveGap` and `HealthBarsFit` (thousandths, `6` and `600`) and `HealthBarsBuildingTop` (hundredths of a building's half height, `150`), for tuning. |
| `[Debug] LogOrders` | `0` | `1` logs how long each batch of orders took from being given to being carried out, and the average every 20 batches and at the end of a game. |
| `[Debug] KeyFont`, `KeySize`, `KeyAlignH`, `KeyAlignV`, `KeyMarginX`, `KeyMarginY` | `2`, `30`, `1`, `1`, `4`, `3` | The look of the keys on the buttons: Fonts table id, text size and margins in thousandths of the screen, and the game's alignment values. Read every couple of seconds, so they can be changed while the game runs. `KeyTune=1` also logs the console's widgets. |
| `[Debug] LogViews` | `0` | `1` logs every distinct viewport and projection the game sets, with the address of the call, for research. |
| `[Debug] LogScreens` | `0` | `1` logs every screen as it opens (by its Screens table index), plus details for research: 3D model viewports, moving quads and the main menu's band quads. |

`Hotkeys.ini`, also next to the DLL, is written by the key editor and by the patch when the
game saves a profile's keys, each time whole or not at all (through `Hotkeys.ini.tmp`), so a
failed save leaves the keys it had. It lists the keys that differ from the game's, by the names in
`hotkeys.json` (`GUARD=G`, `QUICK_SAVE=Ctrl+Q`, `GARRISON=` for no key); see
[HOTKEYS.md](HOTKEYS.md). Delete it to let each profile keep its own keys again.

`TheOnePatch.log` is written next to the DLL on every start: the settings, the resolution, the
camera's field of view, how many patch sites were applied, when keys were set from
`Hotkeys.ini`, the first few times the ground in view was worked out again for a new view, how
long the database and each map took to load and how many files were read whole, and whenever
one of the crash fixes stepped in.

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

Responsive orders, at 1920×1080 on 2026-11-29: a skirmish, where orders are carried out at once
and the game starts and plays as before. The cooldown sweeps over Grishnakh's abilities, on
their own buttons, the same day. The ground at the start of a game, the same day: it reaches
the screen's edges at once.

Reading files whole and the two crash fixes, on 2026-11-29, outside the game: a test program
mapped `Rings.exe`, loaded the patch and drove the game's own code. All patch sites applied; the
game's file functions gave a test file's exact bytes through reads, seeks, the end of the file,
closing and reopening, and turned it into memory only for a field-at-a-time reader; the unit
lookup answered none once the table was freed; the path check let the removal run for waypoints
ahead and kept the path for one that was not. Then in game, the same day: the intro movie, the
main menu, a skirmish and a saved game, with load times from the log and `FastLoading` on and
off; quitting to Windows from a running game seven times, with no crash dump.

Health bars, at 1920×1080 on 2026-11-29, in a skirmish on each side: the game's look with the
defaults; Always from a game's start, with `\` hiding units' and buildings' bars; When damaged
showing a hurt building and hiding full ones; Above over infantry, Ents, tents, towers and a
fortress; player colors; fitted bars from a tent's to a fortress's.

HUD size at 75 %, at 1920×1080 on 2026-12-04, in a Light skirmish: the console, its buttons,
texts, key letters and minimap; tooltips on buildings, orders and abilities, fitted to their
text and sitting on the console.

The English `Rings.exe` 1.01.0011 without the widescreen fix (SHA-256 `1874e8c3…4dd3ac`), on
2026-11-29, started from the mod manager 0.3.0 with the English game's files: every patch site
applied, the database and the main menu loaded. It differs from the widescreen executable only
in the sizes in its two display mode tables and in its camera's field of view, 45° instead of
60°, so with Hor+ a 16:9 screen sees about 58° across instead of 75°: the original game's
distance, wider. Not yet looked at in game.

## Known issues and next steps

- **Health bars:** not checked yet on a hurt unit on the screen, with poison or fire, on a
  summoned unit's second bar, or in a big battle with every bar on. With **Above**, a tent's bar
  sits a little high: the game's boxes for buildings are not tight.

- **Faster loading** and **the crash fixes** are not yet checked in a campaign mission, its
  cinematics, or for music and speech by ear. Neither crash can be brought about on demand.

- **Responsive orders** are played in a skirmish only: saved games, a campaign mission,
  replays and a LAN game are still to be checked, and the delay measured with
  `[Debug] LogOrders` ([ORDERS.md](ORDERS.md)).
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
- Two executables have been tried: the Russian edition's widescreen one, and the English one
  without the widescreen fix (every site applies, not yet played). Another build of `Rings.exe`
  may have different code at the patched addresses; the patch then skips those sites and says
  so in the log.
- **English executable:** the Options screen's resolution list is filled from a second mode
  table (`0x48CAB2`) the patch leaves alone. On the widescreen executable its entry happens to
  read 1920 × 1080; on the English one it may read 640 × 480 whatever the size really is. Not
  checked yet.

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
| `0x557212` | Main camera: field of view (`0xB4D200`, horizontal, radians) and aspect → projection (`0x5A9274`) and culling frustum (`0x5A9550`) | The field of view it loads at `0x557287` is widened so the vertical view is the 4:3 one, while the console screen is shown (its instance's byte `+0x31`) and the map is not the main menu's scene (the current map's path, UTF-16 at `0xB6A9C4`, ends in `MenuScene.wor`, set by `0x48DE01`) |
| `0x412ADF` (`MAP_LOAD`) returning at `0x412AB0` | A map has loaded | When it is the main menu's scene on a screen wider than 4:3, its six "Mini Volcano" objects (Objects record 39 at an object's `+0xF0`; the objects in play are listed at `0xBD9150`) are deleted with `0x4D6FD1` (`ecx` = `0xBD9148`), as `ObjectDeleteObject` (`0x4C82D8`) does: the map places them in mid-air, and on a wide screen they hang in the sky |

**Interface** (`src/interface.c`). `GET_RENDER_SIZE` (`0x5A6453`, `ecx` = &width, `eax` =
&height) answers the screen size to everything. The patched sites lay the interface out in a
4:3 width (height × 4/3), moved right by half the spare width:

| Where | What it does |
| --- | --- |
| `0x5DD183` calls in `0x5DCBC4`, `0x5DCC34`, `0x5DCCAE`, `0x5DCD12`, `0x5DCD50` | A quad's pixel rectangle (`+0x84`…`+0x94`) is redone from its normalized one (`+0x74`…`+0x80`) before its four screen-space vertices are built; a quad without art (`+0x9C` = 0) covering the whole width keeps the whole screen, and so does one tinted black (`+0xF4`) that stops at most 0.01 short of either edge, with or without art (the Load and Save menus' dimming stops 2 pixels short), and so do the quads `SCREEN_MENU_BG_EFFECTS` (24) places while it opens, whatever their width, while the map is the main menu's scene: the two halves of the menu's band of mountains in front of its 3D scene (x -0.001 w 0.499 and x 0.497 w 0.504), which must be stretched as the scene is, across and, about the middle of the scene's viewport (1.0402 screen heights tall, `0x70CF10`), up and down by the same width / 4:3 width, since the scene is its 4:3 picture made bigger (in the 4:3 area its mountains ended in straight lines; stretched only across, as the game does, the scene's volcanoes hung in the sky above them) |
| `0x5D2880`, `0x5D0E97` | Lays out a text line: left edge = width × anchor (`+0x2C`), aligned; then places each glyph |
| `0x5D183F` | A text box's clip rectangle |
| `0x5D2189`, `0x5D200E`, `0x5D230F`, `0x5D2489`, `0x5D0AE9` | Text measuring for word wrap and the caret |
| `0x5D1C2B` | Builds a text; its normalized width (`+0x20`), which the game checks against the label's box to shrink the font, is pixels / width |
| `0x5C546D` … `0x5C5A70` (10) | Interface mouse handlers: pointer pixel → normalized |
| `0x46C6ED`, `0x46C73F`, `0x46C90A` | The game's pointer helpers: "is the pointer over the HUD", minimap clicks |
| `0x496D3A`, `0x5DA78F` | The icon that follows the pointer, and the cursor |
| `0x4B7C86`, `0x4B70D7` calls in `0x498A83`, `0x498DBD`, `0x49AA49`, `0x499A76`; the vertices in `0x499D8D` | Minimap markers, alerts and the camera frame, remapped from stretched pixels into the interface area |
| `0x5ABB52` call at `0x4BC143` in `0x4BBBD1` | The clock sweep over each ability on cooldown: 10 vertices per button from its normalized rectangle × the screen size (`0x41246E`); their x is remapped into the interface area before the vertex buffer is unlocked |
| `0x47220C` | The messages panel's pixel size, for scrolling by whole pixels |
| `0x5EF291` call in `0x5C99DD` | A 3D model's viewport in a screen: screen width × normalized x, remapped into the interface area when drawn on the screen |
| `0x555CE1` | A cutscene speaker's 3D head: viewport = screen size × its frame's normalized rectangle |

**Screens at the edges.** Screens open through `0x5C8D2F` (Screens table index on the stack);
every widget starts in `0x5CE8B9` with its normalized rectangle at `+0x50`…`+0x68`, and each
update re-reads its position from the layout's animation track (`0x5DBE63`, called from the
widget update `0x5CE9FF`; the size from `0x5DBF25` right after). Widgets created while
`SCREEN_GAME_CONSOLE_HERO_PORTRAITS` (12) or `SCREEN_GAME_CONSOLE_MESSAGES` (60) opens are
remembered with their side (a screen's are forgotten when it opens again: opening one first frees
its widgets, `0x5C8BF5`, and a new game opens them all anew), and their tracked x is moved by
half the spare width, so their
quads and texts follow. For `SCREEN_CINEMATIC_BARS` (57), widgets starting at the left edge
move left and grow by the spare width, so the bars span the screen; the others stay put. A
screen's own hit test
(`0x5CA0FB`) checks the pointer against rectangles made when it opened (a list at `+0x2C0`);
for screens 12 and 60 the point moves back by the same shift first, so clicks reach the moved
widgets.

**A smaller HUD** (`HudScale` = s < 1). The widgets created while `SCREEN_GAME_CONSOLE` (5) or
`SCREEN_GAME_TOOLTIPS` (10) opens are listed again each time the screen opens. A tooltip widget,
and a console widget whose tracked y is below 0.5 (all but a few texts at the top right), is
moved towards the bottom center of the 4:3 area, `x' = 0.5 + (x − 0.5) × s`,
`y' = 1 + (y − 1) × s`, and its tracked size is multiplied by s. Its quads, the minimap's
overlays (`0x498A83` and the others read the minimap widget's `+0x50`…`+0x68`), the 3D portrait
and the cooldown sweeps follow the rectangle. Text labels (vtable `0x7269B0`) and buttons
(`0x727130`) keep their text's size, a fraction of the screen height, at `+0x190` and its margins
at `+0x194` and `+0x198`; their text layout `0x5B6EC1` (vtable `+0xEC`) runs with those scaled
by s and put back after, and `0x5B6A94` lays a text out again whenever its widget's size changes.
The hit test's point is mapped back for screens 5 and 10, `x = 0.5 + (x' − 0.5) / s`,
`y = 1 + (y' − 1) / s`; for the console only below y 0.5, and a point that maps above its panel
hits nothing, so a click just above the smaller console reaches the battlefield. Each of the nine
kinds of tooltip (`0x4AC179` and the others) fits its panel to its text by code: the height is
the description's bottom + 0.01 − the panel's top, at least 0.2, and `0x4AD8F5` moves the
tooltip's widgets so its top is that height above 0.7239583, where the game's console starts.
Those are constants the game shares with other code (`0x72A598`, `0x72A6F0`, `0x70C6FC`), so the
tooltips' 35 loads of them read the patch's own copies instead, scaled with the console.

The battlefield view widens only while the console screen (5) is shown. The patch checks that
screen's visible byte only while the remembered instance is still there: starting a new game
frees the console, and 0.3.0 read the freed memory and could crash on the game's first frame.
Every screen's destructor ends in the base screen's (`0x5C8B34`, `ecx` = screen), where the patch
forgets the screen. That destructor leaves a screen vtable (the base one, `0x726BD0`) and the
Screens index (`+0x1C`) in the freed memory, so the patch's own check of the memory could take a
freed screen for a live one. Each screen also has a count that goes up when it opens or is freed:
a new game's console can get the old one's address, and the count still tells them apart. With
`Keep4x3=0` the screen opening and freeing are still hooked for Hor+ and the key letters
(`WidenView=1` or `KeysOnButtons=1`); before, Hor+ did nothing with both `Keep4x3` and
`KeysOnButtons` off.

Left to the game's own math, which is right for a full screen: the 3D world and what is drawn
in it (selection circles, the selection box). Health bars are drawn there too, in screen
pixels; see **Health bars** below.

**Terrain** (`src/terrain.c`). The terrain's list of visible patches is made by walking its
quadtree against the culling frustum (`0x641E9B`, from `0x6353B4`), and remade only when the
camera says it moved. The render rebuilds the camera's projection and view every frame
(`0x556C3B`, `0x556BB8`), so a new field of view shows at once but the list keeps the old one.

| Address | What it is | Patch |
| --- | --- | --- |
| `0x556E11` calls at `0x40602A`, `0x406A62` | At the start of a battlefield frame: has the camera (`0xB51100`) been placed (`+2`) or moved (`+0x28`)? If so the list is remade with the frustum set now, the previous render's | Also yes when the view and projection (`0x74FC00`…`0x74FC47`) differ from those the list was last made with, while the camera is placed on a loaded map (`0xB6BC30`) |

**Health bars** (`src/health_bars.c`). Each battlefield frame the frame function resets the
bar object (`0xB74DE0`, `0x4B87B6`, which also puts the screen size in it), queues the units'
bars (`0x447DFC`, the list `0xB66F88`) and the buildings' (`0x52BF48`, the list `0xB67064`) as
quads, at most 1,000 a frame, and draws them. A bar is two quads (`0x4B887A`): a black
background and the fill. The game's sizes are fractions of the screen: units 5% of its width,
buildings 25%, both 0.76% of its height.

| Address | What it is | Patch |
| --- | --- | --- |
| `0x447DFC` call at `0x4074A2` | The units' bars: the unit seen (`0x53599B`), alive, not hidden from the player; while the \ key's flag (`0xB9A618`) is off, only while its fade (`+0xBF0`) is up, which rises while it is selected or highlighted (own units: highlighted only, `+0xBE6`); under the bottom of its box (`0x437A15`) | The patch's own loop with the same checks: also every damaged unit (`Show=1`), above the top of its box (`Place=1`), filled with the owner's color (`+0x504`; player `+0xA4`, `Colors=1`) |
| `0x52BF48` call at `0x4074A7` | The buildings' bars: only while the building's fade (object `+0x850`) is up, whatever the key; under its footprint on the screen (`0x4B896F`); a second bar for one's own building that trains or researches | The same, and with the key's flag or when damaged; above 1.5 × its box's half height over its position (`Place=1`); as wide as 60% of its footprint, between a unit's width and the game's (`Scale=1`) |
| `0x4B805C` | `mov byte [esi+0x25838], 0`: the key's flag cleared when a game starts | Sets it instead with `Show=2` |

Both loops size bars from the 4:3 width while `Keep4x3` is on, and skip bars off the screen.
With `[Heroes] Bar=1`, before a hero's bar (a Units id with `IsHero`; the type record at
`+0xD0` starts with it) the units' loop queues a gold bar 3 pixels bigger on each side (its
color from the game's `0x59A646`), which the bar's own black background covers but for a frame.

**Hero glow** (`src/heroes.c`). The game has no art for a glow (its selection rings are runic
circles, already gold or red), so the patch makes a 64 × 64 texture when it first draws, white
with a soft halo for alpha, in Direct3D 9's managed pool, which survives a device reset. It draws
with the game's device (`0x80E680`) itself:

| Address | What it is | Patch |
| --- | --- | --- |
| `0x4BAFF5` calls at `0x406652`, `0x40711E` | Draws the selection rings queued by `0x4BB10F` (`edi` = the ring renderer `0x80EBE8`), in the two battlefield frame functions | First a patch of ground under every hero the player sees (the health bars' checks), 6 × 6 cells at the ground's height (`0x63501C`) plus 6 cm, tinted with the owner's color, added to the picture (additive blending), depth-tested without writing depth; every device state it changes is read before and put back after |

**Interface effects** (`src/effects.c`). Sprite effects placed by screens (effect widgets,
vtable `0x727500`; the pool at `0xBF7900`, drawn by `0x648594`) live in a small 3D space: the
camera stands at (0, −5, 0) looking along +y, z up. Their projection is copied from the last
camera (`0x74FC30`, kept by `0x5A9550`) with the aspect set to 1.25. Once the effects are drawn,
the render sets that same struct again with the old aspect put back (`0x407B60`, `0x407D2B`), as
the projection for the rest of the frame, so the patch changes a copy and passes that instead:
until 0.9.0 it changed the struct itself, and the narrowed field of view stayed for the main
menu's scene, which came out three quarters as big and cut off at the 4:3 area's edges.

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

**Quick save and quick load** (`src/hotkeys.c`). Their callbacks (`0x467CE2`, `0x467DE5`,
registered by `0x469165` in every input context) act only in single player (`0xB6B0C0` = 0) and
save to or load from `<game>\Saves\<profile +0xAC>\<text 0x176F>`. The game opens files with
`CreateFileA`, the path converted to the system's ANSI code page (`0x593762`), so the Russian
name «Быстрое_сохранение» became `???????_??????????` on a Windows without a Cyrillic code page,
and the save failed without a word. Neither key shows anything, so the log says what each did:

| Address | What it is | Patch |
| --- | --- | --- |
| `0x597564` calls at `0x467DA2`, `0x467EA4` | The quick save's file name: text `0x176F` of screen 7's table | Kept if the ANSI code page holds it, else `Quick_Save` (set with `0x593850`) |
| `push 0x467CE2` at `0x4695DF`, `push 0x467DE5` at `0x4695B2` | The callbacks the keys get | The patch's own, which log the key (network mode, saving allowed by `0x74D31F`) and go on to the game's |
| `0x5829DE` call at `0x467DC6`, `0x582A66` call at `0x467EBE` | Save to / load from a path (`edi` / `eax`) | Then the path and whether it worked go in the log |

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
place (`src/hotkey_abilities.h`). The Goblin Slavemaster's (Units 50) slot 0 always gets
`USE_BATTLE_GEAR_1`, and so does its tooltip title (GameConsole 3000): `0x49D343`, which the
button and the key both call, starts placing a War Post (building 1, `0x4AFB39`) there. Units
and workers (2) get Hold ground, Guard and Patrol in slots 9-11 and, as a hint, the attack-move
key (`FORCEATTACKMOVE_MODIFIER`) on Force attack in slot 8, which no key presses (its tooltip
title, GameConsole 8100, gets it too), and workers Harvest in slot 7 and the build page in the
console's middle (buttons
`0x68`-`0x76`, from the side's build list at `0xBC1468`). Otherwise the buttons get their font
back, with no text, so other panels that reuse them show no letters. The buttons are looked up
in the console screen again each time it opens or is freed (the count above), not only when its
address changes: 0.11.0 went on writing to a freed console's buttons when the new console had
the same address, and loading a saved game during a game could crash. See
[HOTKEYS.md](HOTKEYS.md).

**Responsive orders** (`src/orders.c`). Orders collect in a buffer (`0xB5070C`); at each turn
boundary the turn update (`0x410F1C`) gathers the next turn (session `0xB4F724`: `+8` next turn
to carry out, `+0x10` last turn sent) and carries it out (`0x510AB0`), then sends the buffer
(`0x510D4E`) until the last turn sent is the next turn plus the latency. While there is no
network (`0xB6B0C0` = 0) and no replay plays (`0x404CBA`), the patch changes four calls, and
only all four together. It takes over when the turn timer starts the game (`0x410D9D`), for
that session only (sessions are counted at `0x80E7E0`): the session runs while the map loads,
and a turn carried out then would read players that do not exist yet.

| Address | What it is | Patch |
| --- | --- | --- |
| `0x510D4E` call at `0x410E88` | The empty turns sent when a game starts (in `0x410D9D`) | Not sent |
| `0x510AB0` call at `0x410FD6` | Gather and carry out the next turn | First the buffer is sent as that turn, if it has not been |
| `0x6016B2` call at `0x4111B3` | The send loop's "last turn sent" | All sent, so the loop sends nothing |
| `0x6016B2` call at `0x411166` | "Last turn sent" before the loop | One less, so the game still runs the turn's ticks |

With `[Debug] LogOrders=1` the turn update's call at `0x408306` goes through the patch too; it
looks at the buffer and the turn counters before and after it and logs the time from the first
order in the buffer to the turn that carries it out.
