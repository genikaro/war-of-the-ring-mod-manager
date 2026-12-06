# Features

Plans for the mod manager and its mods, written before they are built (see `CLAUDE.md`). Each
feature has a status: **Planned**, **In progress** or **Done**, with the version it shipped in.
Newest first. A large design may live in its own file, linked from here.

## Fewer false virus alarms (mod manager, The One Patch)

**Status: In progress;** released in the mod manager 0.5.2 and The One Patch 0.11.3
(2026-12-06), checked as below. Whether Defender's cloud model passes the release shows only
once it is downloaded.

**Goal.** Windows Defender blocked the 0.5.1 release zip when it was downloaded from ModDB
(2026-12-06): `Trojan:Win32/Tecabans.STV!cl`, a verdict of Microsoft's cloud machine learning on
that one file, which then stood for the same zip on GitHub too. Each file in it scans clean on
its own, and so do the older zips. In November `build\loader.exe` was flagged once the same way
(`Program:Win32/Bearfoos.AE!ml`). The binaries look like hand-made malware to such a model:
small, no C runtime, unsigned, `loader.exe` and `TheOnePatch.dll` with no version info, and
`launch.c` loads the mods into the game the way malware injects code. The 0.5.1 zip itself is
reported to Microsoft as a false positive. Make the next builds look less like malware; nothing
here can guarantee that the model passes them.

**Design.**

1. *Version info for every binary.* `loader.exe` gets `loader/loader.rc`: version info
   ("War of the Ring Mod Manager loader", `loader.exe`) and a manifest, `loader/loader.manifest`
   (run as the user, the supported Windows versions; no assembly identity, so it holds no
   version). The mod manager's version moves from `launcher/launcher.rc` into
   `launcher/version.h`, which both `.rc` files include, so that a release still sets it in one
   place (and in `launcher.manifest`). Each mod DLL gets version info made by `build.ps1` from
   its `mod.json`: `name` (its English text) as the description and product name, `version`,
   and `dll` as the file name. A mod needs nothing of its own for it.
2. *`LoadLibraryW` from the import table* (`loader/launch.c`). The address of `LoadLibraryW`
   for the remote thread came from `GetProcAddress(GetModuleHandleA("kernel32.dll"), ...)`, the
   textbook pattern of an injector. It is now taken from the program's own imports (the same
   address: kernel32 is mapped at the same place in every 32-bit process). `LoadLibraryW` joins
   `tools/imports/kernel32.def`.
3. *No `loader.exe` in the release zip.* It is the command-line way in, for development;
   players use `ModManager.exe`, which has the same launch code. `build.ps1` still builds it,
   and `run.ps1` still uses it. The release zip holds `ModManager.exe`, `LICENSE` and the mods.

Signing the binaries would help the most, but needs a certificate (SignPath Foundation for open
source, or Azure Artifact Signing): a later step.

**Files.** `loader/loader.rc`, `loader/loader.manifest`, `launcher/version.h` (new);
`launcher/launcher.rc`, `loader/launch.c`, `tools/imports/kernel32.def`, `build.ps1`;
`CLAUDE.md` (where the version is set), `README.md` (the layout table), both changelogs.

**Checks.** Done on 2026-12-06 (Windows 11), except the last:

- `./build.ps1` builds with no warnings.
- The version info (file properties): `ModManager.exe` "War of the Ring Mod Manager" 0.5.1.0
  as before; `loader.exe` "War of the Ring Mod Manager loader" 0.5.1.0, with its manifest;
  `TheOnePatch.dll` "The One Patch (a War of the Ring mod)" 0.11.2.0. `loader.exe` imports
  `LoadLibraryW` and neither `GetProcAddress` nor `GetModuleHandleA`; the launch code in both
  programs reads the address from `__imp__LoadLibraryW@4`.
- `loader.exe` starts a stand-in `Rings.exe` (a small 32-bit program that writes whether a
  test DLL's file was there when its own code ran) with the test DLL, then with
  `TheOnePatch.dll` and the test DLL: each time the DLLs load, the stand-in runs after them,
  and `TheOnePatch.log` ends with `ready`. `ModManager.exe` was not started against it; it
  builds the same `launch.c`.
- Defender (`MpCmdRun -Scan`) finds nothing in the three binaries or in a zip with the new
  contents.
- The 0.5.2 release, downloaded from ModDB and GitHub, is not blocked.

## Fixes from a code review: launching, saving, paths, patch safety (mod manager, The One Patch)

**Status: In progress;** released in the mod manager 0.5.1 and The One Patch 0.11.2
(2026-12-06), checked outside the game (the checks below), not yet checked in game.

**Goal.** A review of the code (2026-12-06) found places where a failure was reported as
success, or left the game or the player's files in a bad state. Each was checked against the
code. Fix them all, so that a launch, a save or a patch either works or says that it did not.

**Design.**

1. *A mod that takes over 30 s to load counted as loaded* (`loader/launch.c`). The wait's
   result was ignored, and a thread still running has the exit code 259 (`STILL_ACTIVE`), which
   is not 0. Now only a thread that ended counts, with its exit code read. A timeout closes the
   game and is its own error, `WOTR_MOD_TIMEOUT`: the manager says the mod did not finish
   loading within 30 seconds and links its log; `loader.exe` says the same.
2. *The game could stay parked on its entry point* (`loader/launch.c`). Putting the entry
   point's two bytes back, their protection, the instruction cache and resuming the main
   thread were not checked, and neither were the thread's suspend and resume while it is parked.
   Each is now a step that must work, or the launch fails and closes the game. Every failure
   goes through one cleanup: the game is terminated and waited for (up to 5 s, so it is gone
   from the process list before the manager checks for a running game), and the process and
   thread handles are closed. Each mod's path in the game's memory is freed once it is loaded.
3. *Closing the manager while the game starts stranded the game* (`launcher/main.c`). Close
   (the button, Alt+F4 or the taskbar) ended the manager and its launch thread with it, which
   left `Rings.exe` suspended or spinning on its entry point, and **Play** then said that the
   game is already running. Now `WM_CLOSE` during a launch hides the window and remembers the
   request; the launch finishes (the game starts, or a failed start is closed), then the
   manager quits.
4. *The screen hooks could install half-way* (`interface.c`, `key_letters.c`). The hook on a
   screen opening (`0x5C8D2F`) and the one on its freeing (`0x5C8B34`) were installed one by
   one. With only the first, the key letters could write to a freed console, the crash fixed in
   0.11.1. Now both sites are checked first and both are hooked, or neither (the freeing first,
   which alone does nothing). `op_screens_tracked()` says whether they are in; the key letters
   are not installed without them, and Hor+ never widens (it already finds no screen).
5. *A patch site was read without checking that it can be read* (`main.c`). On a `Rings.exe`
   the patch does not know, an address could point at no memory, and reading it would crash the
   game in `DllMain`. `op_readable(addr, len)` checks with `VirtualQuery` that the bytes are
   committed and readable, and `op_code_is(addr, expect, len)` checks that before comparing;
   the patch helpers use it, and so do the all-or-none checks in `loading.c` and `orders.c`
   that read the code themselves. Making the code writable is checked too: a site that cannot
   be made writable is skipped and logged. The test in a stand-in `Rings.exe` (below) found one
   more read while installing: `set_hud_scale` in `interface.c` reads the game's three tooltip
   constants, and now leaves its own values when they cannot be read (the tooltip sites that
   would use them are then skipped too).
6. *Paths with characters outside the system's code page* (`main.c`, `hotkeys.c`, and every
   live re-read of the settings). The DLL took its folder from `GetModuleFileNameA`, so in such
   a folder it found neither `TheOnePatch.ini` nor `Hotkeys.ini` and wrote no log: the game ran
   on the defaults while the manager showed the player's settings. Now the DLL keeps its paths
   in UTF-16 and uses the `W` functions. `op_ini_int(section, key, fallback)` reads
   `TheOnePatch.ini` for every module, in place of each module's own `GetPrivateProfileIntA`.
7. *Settings that could not be written looked saved* (`launcher/main.c`, `launcher/mods.c`).
   A mod's option, a mod's tick, the language and the game folder are written at once, and
   the result was ignored: a manager under `Program Files` (it runs as the user, and Windows
   does not redirect its writes) saved nothing and said nothing. Now a failed write shows an
   error under the mod list naming the file ("the file or its folder may be read-only"), and
   the option or tick goes back to what the file still holds. A language or game folder that
   could not be saved is used all the same until the manager is closed.
8. *Saving the keys emptied `Hotkeys.ini` before the new keys were written*
   (`launcher/hotkeys.c`, the DLL's `hotkeys.c`). Both now write `Hotkeys.ini.tmp` beside it,
   check the write, then move it over the old file (`MoveFileExW`, replacing it). On a failure
   the old file is whole. The game's writer logs a failure instead of success.
9. *`mod.json` was read loosely, and a broken one hid the mod* (`launcher/json.c`,
   `launcher/mods.c`). The reader now takes JSON as written in RFC 8259: nothing after the
   value, numbers by the JSON grammar, only the escapes JSON has, no raw control characters in
   strings. Numbers are read as integers clamped to the `int` range, a fraction dropped (an
   exponent applied). A mod folder whose `mod.json` cannot be read, is not valid JSON (with the
   line of the error), or names no `"dll"` shows in the list with that reason, and cannot be
   ticked, like a mod whose DLL is missing. A folder without a `mod.json` is still not a mod.

**Files.** `loader/launch.c`, `launch.h`, `loader.c`; `launcher/main.c`, `mods.c`, `json.c`,
`hotkeys.c`, `util.c`, `ui.c`, `text.c`, `launcher.h`; `tools/imports/kernel32.def`;
`mods/the-one-patch/src/main.c`, `one_patch.h`, `interface.c`, `key_letters.c`, `hotkeys.c`,
`loading.c`, `orders.c`, `health_bars.c`, `heroes.c`, `debug_views.c`; both changelogs.

**Checks.** Done on 2026-12-06 (Windows 11, code page 1252), except the last:

- `./build.ps1` builds with no warnings.
- `loader.exe` against a stand-in `Rings.exe` (a small 32-bit program that writes a file once
  it runs) and test DLLs: a DLL that loads starts the stand-in; one whose `DllMain` returns
  `FALSE` gives the load error, and no stand-in is left; one whose `DllMain` sleeps 35 s gives
  the timeout error after 30.1 s, the stand-in never ran and none is left. The loader before
  the fix, with the slow DLL, said `game started` after 35 s.
- `TheOnePatch.dll` loaded by `loader.exe` into the stand-in from `t\Моды Ωmega\`: before the
  `set_hud_scale` fix it crashed in `DllMain` (the loader then reported the load error and left
  nothing running); after it, the game starts, `TheOnePatch.log` is written next to the DLL with
  `config: Width=1234` from the `.ini`, `keys: … Hotkeys.ini decides the keys`, all 121 sites
  skipped as not the expected code, `key letters: not shown, the screen hooks are not in place`,
  and `ready`.
- The JSON reader, built on its own, 34 cases: `{}garbage`, `{"x":-}`, `{"x":1e+}`,
  `{"x":"\q"}`, a raw line break in a string, `01`, `1.`, `.5`, `[1,]` and an empty file are
  refused, with the right line; `2147483648` reads as `2147483647`, `-2147483649` as
  `-2147483648`, `1.5e1` as `15`, `15e-1` as `1`; escapes and surrogate pairs come out right, a
  lone surrogate as U+FFFD; the mod's `mod.json` and `hotkeys.json` still read.
- `file_replace` on its own: it writes a new file and replaces one; on a read-only file it
  returns 0, the old content stays, and no `.tmp` is left.
- The manager (a copy with The One Patch, the slow test mod and two broken ones, driven by
  posted clicks): the broken mods show `mod.json has an error on line 3.` and
  `mod.json names no DLL ("dll").`, greyed. With `TheOnePatch.ini` read-only, a click on
  **Wider view** shows the save error under the mod list, the switch stays on and the file is
  unchanged. Closed 1 s after **Play** with the slow mod ticked, the window went at once, the
  manager quit 28 s later when the start timed out, and no stand-in was left; the manager before
  the fix quit at once and left the stand-in suspended.
- In game, with every option on, the log still has every site patched and the game plays as
  before (to be checked in play).

## Hor+ with the stretched HUD and no key letters (The One Patch)

**Status: In progress;** released in The One Patch 0.11.1 (2026-12-05), not checked in game
yet. It will be checked in play: with `Keep4x3=0` and `KeysOnButtons=0`, a battle on a wide
screen shows more to the sides, and the log has `view: camera fov … -> … mrad`.

**Goal.** `[Display] WidenView=1` (Hor+) did nothing when `[Interface] Keep4x3=0` and
`[Interface] KeysOnButtons=0` were both set. A wide screen then saw the same width as 4:3 and
less height, as without the patch. Make Hor+ work whatever the interface settings are.

**Why.** `view.c` widens the camera's field of view only while `op_view_widens()` says the
console screen (5) is shown. That reads the console's instance, which the patch learns only from
its hook on the screen opening (`0x5C8D2F`). With `Keep4x3=0` that hook, and the screen-freeing
hook at `0x5C8B34` that goes with it, were installed only for the key letters. Found while
reading the code for the load crash fix below.

**Design.** With `Keep4x3=0`, `op_interface_install` installs the screen opening and freeing
hooks when the key letters or Hor+ need them (`KeysOnButtons=1` or `WidenView=1`). They only
remember each screen's instance; with `Keep4x3=0` nothing else in them changes the interface.
No setting.

**Files.** `mods/the-one-patch/src/interface.c`; the mod's `README.md` and `CHANGELOG.md`.

**Checks.** `./build.ps1` builds. In game, with `Keep4x3=0`, `KeysOnButtons=0` and
`WidenView=1` at 1920 × 1080: the log has `view: camera fov 1047 -> 1312 mrad` in a battle, the
battle shows more to the sides, and the main menu's scene keeps the game's view.

## No crash when a saved game is loaded during a game (The One Patch)

**Status: Done** (The One Patch 0.11.1, 2026-12-05). Checked on 2026-12-05
(Russian `Rings.exe` 1.01.0011, 1920 × 1080, every option on, `[Debug] LogScreens=1`). Twelve
saves were loaded one after another from the in-game Load menu, Evil and Good missions, with no
crash and no crash dump. Every load logged `29 of 29 buttons found`, and the letters showed.
From the 8th to the 12th load, the new console got the freed one's address (`0x19598FF8`) five
times in a row, the case that crashed 0.11.0. Quitting to Windows from the game left no dump.

**Goal.** In The One Patch 0.11.0, loading saved games one after another from the in-game Load
menu sometimes froze the game on the loading screen, at about the 3rd to 6th load (2026-12-04,
every option on). The game's crash dialog was hidden behind the fullscreen window. The game
without the patch never did. Stop it.

**Why.** Both crash dumps (`Rings 1.01.0011 12.04.2026 9.54.18 PM.dmp` and `10.22.59 PM.dmp`)
show the same access violation: the game's string copy (`0x6D0163`, from the set-text function
`0x5B6E8B`) writes through `0x3F422C96` and `0xBE632A80`, which are floats, not pointers. The
call came from the key letters (`set_text` in `op_key_letters_frame`). The widget it wrote to
(`0x17EC3F88`, `0x1CC15308`) was no longer a button: its text pointer (`+0x1D8`) held a float.
The log of a crashed run ends with the key letters naming a unit's abilities after the map
loaded, without the `key letters: console screen at …, 29 of 29 buttons found` line that every
other load has.

- The key letters found the console's buttons again only when the console screen's address
  changed. A new game frees the console with its buttons and makes a new one, and the heap can
  put the new one at the old address. Then the letters went on writing to the old, freed buttons.
- The patch's test that a remembered screen still exists (its memory is there, a screen vtable,
  its Screens index at `+0x1C`) can also pass for a freed screen: the screens' base destructor
  (`0x5C8B34`) sets the vtable to the base screen's (`0x726BD0`) and leaves the index alone.
  Until the memory is reused, a freed console looks alive.

**Design.**

- `interface.c`: every screen is destroyed through the base destructor `0x5C8B34`. Each of the
  64 screen classes' destructors calls it or jumps to it. The patch hooks its start (10 bytes:
  `push esi; push edi; mov edi,ecx; lea eax,[edi+0x2C0]`), and the screen is forgotten there:
  its instance no longer counts as live. Each Screens index gets a generation, counted up when
  the screen opens (`0x5C8D2F`, which first frees its old widgets through `0x5C8BF5`) and when
  it is freed. `op_screen_generation(screen)` gives it. The destructor is hooked whenever the
  screen opening is (`Keep4x3=1`, `KeysOnButtons=1`, or since the Hor+ fix above
  `WidenView=1`).
- `key_letters.c`: the buttons are found again whenever the console's generation changes, not
  only its address. With no live console, the letters touch nothing.
- Other pointers the patch keeps: `interface.c`'s lists of edge and HUD widgets and the menu
  band's quads only compare pointers the game passes in, and an entry is dropped when a widget
  is made at the same address. The health bars and the heroes' glow keep none. So the key
  letters were the only code that wrote to a freed screen's widgets.
- No setting: it is a fix.

**Files.** `mods/the-one-patch/src/interface.c`, `src/key_letters.c`, `src/one_patch.h`; the
mod's `README.md` and `CHANGELOG.md`.

**Checks.** `./build.ps1` builds. The log lists 87 of 87 interface sites patched. From the
in-game Load menu, ten or more loads one after another never crash, and each load logs
`key letters: console screen at …, 29 of 29 buttons found`, including a load where the address
is the same as the last one. The letters still show on the buttons.

## An icon for the mod manager

**Status: Done** (mod manager 0.5.0, 2026-12-04). Checked on Windows 11 the same day: Explorer shows it on `build\ModManager.exe` in Details and Extra large icons, and the
running window's taskbar button and its Alt+Tab tile show it. Not checked: a change of DPI while
the window is open (the class icons keep the sizes of the start).

**Goal.** `ModManager.exe` shows the plain default program icon in Explorer, on the taskbar and
in Alt+Tab. Give it an icon of its own, drawn for the project: no art, logo or lettering from
the game or its publishers.

**Design.**

- A gold ring on a dark rounded tile, in the window's own colors (the sidebar's dark blue-grey,
  the gold of its title and frame), with a faint ember glow inside the ring. The ring is shaded
  as polished metal, lit from the top left. From 128 px up its band carries a line of runes,
  invented for the icon (angular strokes, no real script or inscription), cut dark into the gold
  with a fiery glow; at 64 px they were only a rough texture, so 16-64 px show the plain ring,
  its band made wider at 16 and 24 px.
- `tools/draw-icon.ps1` draws it: a small renderer in C# (through `Add-Type`, in Windows
  PowerShell) works out each pixel from the shapes, 8 × 8 samples a pixel, and writes
  `launcher/ModManager.ico` with 16, 24, 32, 48, 64, 128 and 256 px (32-bit with alpha; 256 as
  PNG). The script is the icon's source: change it and run it again to redraw the icon. With
  `-Preview <file.png>` it also writes a sheet of every size.
- `launcher/launcher.rc` names the `.ico` as icon 1, the program's icon in Explorer. The window
  class takes it as `hIcon` (the system's large icon size, for the taskbar and Alt+Tab) and
  `hIconSm` (the small size), loaded with `LoadImageW`, which joins `tools/imports/user32.def`.
- The window has no system title bar (it draws its own caption, with the sidebar's title), so
  the icon does not show over the window itself.

**Files.** `tools/draw-icon.ps1` (new), `launcher/ModManager.ico` (new), `launcher/launcher.rc`,
`launcher/main.c`, `tools/imports/user32.def`, `docs/CHANGELOG.md`, `README.md` (the layout
table's `tools/`).

**Checks.** `./build.ps1` builds; the preview sheet at every size, the 16 px one still a ring;
`build\ModManager.exe` in Explorer (details and large icons view) shows the icon; the running
window's taskbar button and Alt+Tab show it.

## Quick save, quick load and heroes on F-keys in Grid (The One Patch)

**Status: In progress;** released in The One Patch 0.10.0 (2026-12-04). `F5` and `F8` are
checked in game (see below); `F1`-`F3` and the mod manager's checks are still open.

**Goal.** The idea was quick save and quick load buttons; keys do it better. The **Grid** preset
puts quick save on `F5` and quick load on `F8`, where most games have them, and the first three
heroes on `F1`-`F3`. **Original** keeps the game's keys.

**Design.** Grid already moves every key that defaults to `F1`-`F4` (the hero abilities and the
training keys of 11 buildings) onto letters, so `F1`-`F4` are free there. Grid adds
`QUICK_SAVE` `F5`, `QUICK_LOAD` `F8`, `SELECT_HERO_ONE`-`THREE` `F1`-`F3`, and no key for
`SELECT_HERO_FOUR` and `FIVE`: hero 4's default `F8` is now quick load's. Interface keys may share
a key with no other key, so these seven clash with nothing in Grid. A preset's `""` is already
"no key" (`dik_parse`), so the mod manager needs no change. Keys saved with the earlier Grid now
match no preset and show as **Custom**; picking Grid again adds the new keys.

**Files.** `mods/the-one-patch/hotkeys.json`; the mod's `HOTKEYS.md`, `README.md` and
`CHANGELOG.md`.

**Checks.** In the mod manager: picking Grid sets the seven keys and marks no key in amber beyond
Grid's shared ones; export and import keep them. In game: `F5` saves, `F8` loads, `F1`-`F3`
select heroes 1-3.

**Quick save and load did nothing** (reported 2026-12-04 with `F5` and `F8`). Found, fixed and
checked in game the same day: in a skirmish `F5` saved to `Saves\Dude\Quick_Save` and `F8`
loaded it, twice in a row (the log says "done" for each, and the map loaded again).

- The keys reach their callbacks: `QUICK_SAVE` (146) and `QUICK_LOAD` (147) are in the common
  key set `0x469165`, which `0x46886C` registers in every input context; the callbacks are
  `0x467CE2` and `0x467DE5`.
- Both act only in single player (network mode `0xB6B0C0` = 0). They build
  `<game>\Saves\<profile +0xAC>\<text 0x176F of screen 7's table>` and call the save function
  `0x5829DE` or the load function `0x582A66`, which do nothing while `0x74D31F` is 0 (1 at start;
  only mission scripts change it). Neither shows anything on the screen. On success the load
  function itself puts the game into loading (state 9, `0x560B45`).
- A log of each press and each save or load showed the cause: in a skirmish, network mode 0,
  saving allowed, and `quick save to "...\Saves\Dude\Быстрое_сохранение": failed`, then the
  load found no file. The game opens files with `CreateFileA` (`0x594A9B`), the UTF-16 path
  converted to the system's ANSI code page (`0x593762`, `WideCharToMultiByte` with `CP_ACP`).
  This Windows uses code page 1252, which has no Cyrillic: the name became
  `???????_??????????`, and `?` cannot be in a file name. The original game does the same; on a
  Russian Windows (1251) it works.
- **Fix** (`src/hotkeys.c`): the two text lookups that give the quick save's name (`0x597564` at
  `0x467DA2` and `0x467EA4`) go through the patch, which keeps the name when the ANSI code page
  holds it and sets `Quick_Save` otherwise (`0x593850`). The log keeps a line for each press of
  either key and for each save or load they make. `GetACP` joins `tools/imports/kernel32.def`.
- Not fixed: a save or profile name typed in Cyrillic on such a Windows fails the same way in the
  game's own menus. Every file the game opens goes through the ANSI path, so a fix would mean
  opening files with their UTF-16 names throughout.
- **Checks.** In a skirmish: `F5` (the log says "done"), then `F8` loads it; the Load menu lists
  `Quick_Save`.

## Main menu scene fills a wide screen (The One Patch)

**Status: In progress;** released in The One Patch 0.10.0 (2026-12-04). The main menu is fixed
and checked in game (2026-12-04, screenshot
14: the menu's 3D world is at the same size as with `Keep4x3=0`, fitted 1.00, and its band of
mountains reaches both edges with no straight cuts). The volcanoes still floated above the
mountains (screenshots 15-17; the original game does the same on a wide screen). The band growing
up and down too (screenshot 18: its peaks 80 px higher) did not make them look right, so they
are taken out on a wide screen: checked in game the same day (the log: "the main menu's scene
without its 6 floating volcanoes"; the sky is clear). Not yet checked: a skirmish and quitting
back to the menu (see Checks).

**Goal.** On a wide screen the main menu's scene shows the empty space at the sides of its set
(the 0.9.0 screenshot in the main README, since removed). Make it fill the screen.

**What was found** (2026-12-04, 1920 × 1080, Russian executable, screenshots from the game's
own key, and `[Debug] LogViews`, new, which logs every viewport, projection and terrain list
remake the game makes, with the code that made it):

- With the patch the 3D world was three quarters as big as without it (fitted between
  screenshots: 1.32-1.33 both ways): a 75° picture instead of the game's 60° (tan 30° /
  tan 37.5° = 0.753). Two patch bugs did it. **Hor+** widened the main camera (`0x557299`: 1312
  instead of 1047 mrad), because the game makes the console screen, visible flag set, at
  startup before the menu's scene loads. And **the effects' projection leaked**: both renders
  copy the current projection into a struct of their own, set its aspect to 1.25 for the
  interface's sprite effects (`0x407B3A` HUD, `0x407D0B` menus), and once the effects are drawn
  set that same struct again with the old aspect put back, as the projection for the rest of
  the frame (`0x407B60`, `0x407D2B`). `src/effects.c` narrowed the field of view in that struct
  itself, so the "restore" set 1312 (the HUD's 60° narrowed to the 4:3 area) or 1009 mrad (the
  menus' 45° narrowed).
- With both fixed, the world was at full size, but the dark mountains still ended in straight
  vertical lines at x = 236 and the right-hand match, with red sky beyond, while the soldiers in
  front went on past them (with `Keep4x3=0`: no lines). The terrain was not it: the log shows
  the game remaking the menu's terrain list from the menu's own camera (eye 50.05, 1.79,
  10.42 m, the scene's camera waypoint; 60°). The mountains are a flat picture: the only picture
  of `SCREEN_MENU_BG_EFFECTS` (24, `menu_bgeffects.lsr`, opened just before the main menu) is a
  full-width band (x 0, w 1, centered at y 0.4977, h 0.5042: 265-810 pixels down), and the
  interface patch put it in the 4:3 area like any picture. It is drawn by two widgets, one half-width
  quad each, placed 0 wide while the screen opens and sized at their widgets' first update:
  x -0.001 w 0.499 and x 0.497 w 0.504. No quad of it is full width, which is why the first two
  tries to stretch it (below) found nothing.
- Ruled out on the way: the console on the game's list of screens on display (`0x5C5445`), a 45°
  cap for the menu, the 3D model viewport remap (`MODEL_RECT`), and remaking the menu's terrain
  list (the game already does).

**Design.**

- `op_camera_fov` does not widen while the current map is the menu's scene: the current map's
  path (a path object at `0xB6A9B0`, its UTF-16 text inline at `+0x14`) ends in
  `MenuScene.wor`, which `0x48DE01` sets whenever the menu's scene loads. A skirmish or mission
  sets its own map first, so the battlefield widens as before.
- The effects' stubs copy the caller's projection parameters into the patch's own and pass that
  copy to the projection setter, in the caller's argument slot; the game's struct keeps its field
  of view, so its restore gives back the camera's.
- The band of mountains spans the screen, stretched as the game draws it without the patch, so
  it stays lined up with the 3D scene (which fills the screen with the game's horizontal field of
  view) and the scene's volcanoes stay on its mountains. The quads screen 24 places while it
  opens are remembered, whatever their width (a new opening starts the list again), and while the
  current map is the menu's scene (`op_is_menu_scene`, view.c) each is mapped to the whole
  screen; one placed while another screen opens has had its memory reused and is forgotten.
  Tries that did not work: making screen 24 a "both edges" screen like the cinematic bars' (57)
  moved the band to the left edge but kept its width (a picture's quads take their size from the
  picture, not the widget), so it ended at x = 1440; stretching only full-width quads, placed as
  the screen opens or as its widgets update, found none, because the band is two halves.
- The band grows up and down as much as across. The scene keeps the game's horizontal field of
  view, so on a wide screen it is its 4:3 picture made bigger by the screen's width over the 4:3
  width (1.33 at 16:9) about the middle of its viewport, and cropped at the top and bottom. The
  menu camera's viewport (`0x556BB8`) is as wide as the screen and 1.0402 screen heights tall
  (`0x70CF10`; 1920 × 1123), so that middle is 0.5201 screen heights down. Stretched only sideways,
  the band left the 3D volcanoes (dark cones with burning tips, above the middle) hanging in the
  sky above its mountains, as in the original game on a wide screen; in the 4:3 picture (the 0.9.0
  screenshot) they sit inside its mountains. Each band quad's pixel y and height
  are set from its normalized ones: y = (0.5201 + (ny − 0.5201) × grow) × height,
  h = nh × grow × height, so placing it again does not grow it twice.
- The volcanoes are taken out on a wide screen. `MenuScene.wor` places six "Mini Volcano"
  objects (Objects record 39; the map's objects 86-91, read with War of the Ring Reforged's
  `tools/world_scene.py`), several in mid-air: Mini Volcano 0, scaled 0.29, hangs 7.4 m up 22 m
  in front of the camera; 3, 4 and 5 stand 6-9 m up near the far edge of the 128 m map. Even with
  the band grown they stayed in the sky (screenshot 18). Once a map has loaded (the end of
  `MAP_LOAD`, `loading.c`) and it is the menu's scene on a screen wider than 4:3, `view.c` walks
  the objects in play (the list at `0xBD9150`: a node's `+0` is the next, `+8` the object), takes
  those whose Objects record (`+0xF0`, set by `0x4D3432`) is 39 and not being removed (bit 20 of
  the handle at `+0xA0`), and deletes each with the object manager's delete (`0x4D6FD1`,
  `ecx` = `0xBD9148`), as the scripts' `ObjectDeleteObject` (`0x4C82D8`) does. The log says how
  many.
- No setting: they are fixes.

**Files.** `mods/the-one-patch/src/view.c`, `src/effects.c`, `src/interface.c`,
`src/debug_views.c` (the logger), `main.c`, `one_patch.h`; the mod's `README.md` and
`CHANGELOG.md`. The main README's menu screenshots were removed on 2026-12-06 instead of
retaken.

**Checks.** The main menu at 1920 × 1080 with `Keep4x3=1`: the scene as with `Keep4x3=0`,
the mountains reaching both edges, no volcanoes in the sky, the menu in the 4:3 area; the log
says "the main menu's scene without its 6 floating volcanoes" and
"interface: the main menu's band of mountains spans the screen (2 quads)". In a skirmish the battlefield still widens and the HUD's effects (the Fate
orb) and the loading screen's flames look as before; quitting back to the menu too.

## Heroes easier to spot (The One Patch)

**Status: Done** (The One Patch 0.10.0, 2026-12-04). Built and checked in game on 2026-12-04: the glow and the
gold frame both work as meant. The bar's first version (always shown, 1.5 × the size, in a gold
frame) was too much: it now follows the game's rules and size and only gets the frame.

**Goal.** In a crowd a hero looks like any other unit. Two optional changes, each a switch in a
new **Heroes** panel on the mod's page, both off by default: a glow in the owner's player color
at the hero's feet, like Warcraft III's hero glow, and a gold frame around a hero's health bar.

**What was found.**

- **Which units are heroes.** `Units.lqr` has an `IsHero` column: 16 records (Ka Mara,
  Gandalf, Frodo, Boromir, Legolas, Gimli, Aragorn, Gollum, the Witch-king, Grishnákh,
  Saruman, Faramir, Erkenbrand, Théoden, Gandalf the White, the camel rider; ids `0x01`,
  `0x0B`-`0x10`, `0x1E`, `0x20`, `0x23`, `0x24`, `0x36`, `0x38`, `0x46`, `0x48`, `0x4F`). A
  unit's type record (`+0xD0`) starts with its Units id, so a short table in the patch is
  enough, and it covers enemy heroes too. (`SELECT_HERO_ONE`'s callback, `0x466582`, reads only
  the local player's heroes, from the console's list at `+0xCC34`, filled by `0x49A8E6`.)
- **Selection rings.** One renderer object (`0x80EBE8`, set up by `0x4BAD4B`) draws them all
  each battlefield frame: `0x4BB10F` walks the units and, for each whose bar fade (`+0xBF0`)
  is up, queues a quad at its feet (`0x4BB2F8`, or `0x4BB553` for the opaque types), sized by
  its type's ring radius (`+0x34`), turning slowly; `0x4BAFF5` draws the queue (vertex format
  `0x142`: position, an ARGB color per vertex, one texture). The color is the game's white with
  the fade as alpha (`0x59A7BB`), so a ring could be tinted. The art is eight UVAs
  (`0x4F`-`0x56`, loaded by `0x4BAE4B`): ornate runic rings, already gold or red, for the Light
  or Dark side, solid or faded. Tinted with a player color they turn muddy, and none is a soft
  glow.
- **Other art.** `glowmask.tga` is lightning cracks, `yellowglow.tga` a flat yellow, the
  console's palantir glow a starburst animation; the spot shadow under every unit is a dark
  blob. No soft round light to tint.
- **So a glow needs a texture of the patch's own**, a soft round gradient made when the game
  starts, drawn with Direct3D 9 directly: the device is at `0x80E680` (made by `0x5A6293`,
  reset at `0x5A6F80`). After the game's rings, the patch would draw one quad per hero the
  player sees, in its owner's color, then put back every render state it changed. The device is
  made without `D3DCREATE_PUREDEVICE` (hardware or software vertex processing, multithreaded:
  `0x5A6E34`-`0x5A6E6A`), so its state can be read back. The game itself uses the fixed-function
  transforms (world `0x5A9419`, view `0x5A948D`, projection `0x5A957F`), and the ring draw sets
  an identity world before its own quads (`0x59B202`, `0x5A93D1`).

**Design.**

- `[Heroes] Bar=1` (**Gold frame on hero health bars**): a hero's bar shows when any unit's
  would (**When to show**, the `\` key, selection and the pointer) and is as big, with a gold
  frame outside it: a bar 3 pixels bigger on each side, full and gold (made with the game's own
  color function, `0x59A646`), is queued just before it, so the bar's black background covers
  its middle and leaves a 2-pixel gold band inside a 1-pixel black edge. The frame fades with the
  bar. Where and color follow the Health bars settings.
- `[Heroes] Glow=1` (built): a soft glow in the owner's color (player `+0xA4`, as the health
  bars use) at the feet of every hero the player sees, own and enemy. Selection is not touched.
  - **Texture.** Made on the first draw: 64 × 64 `A8R8G8B8`, white, its alpha a halo (a bright
    band a little past half the radius, a faint core, nothing at the edge), in the managed pool,
    so it survives the device being reset.
  - **When.** The two calls of the ring draw (`0x4BAFF5` at `0x406652` and `0x40711E`) go
    through the patch, which draws the glows first, so the crisp rings stay on top.
  - **What.** For each hero that passes the health bars' checks (seen, alive, not hidden from
    the player), a 6 × 6 grid centered on its position (`+0xBC0`), 2.2 × its type's selection
    ring radius (`+0x34`), each corner at the ground's height (`0x63501C`; a unit on an object,
    `+0x110`, gets its own height) plus 6 cm, colored with the owner's color. All heroes go in
    one `DrawPrimitiveUP`.
  - **How.** Additive blending (source alpha, one), depth test on, no depth writes, no culling,
    lighting and fog off, texture × vertex color. Every render state, texture stage state,
    sampler state, the world matrix, the texture, the shaders, the vertex format or declaration
    and stream 0 are read before and set back after, so the game's cache of the device's state
    stays right.
  - `[Debug] HeroGlowSize` (hundredths of the ring radius, 220) and `HeroGlowAlpha` (255), read
    every second with `LiveHealthBars=1`, for tuning in game.

**Files.** `mods/the-one-patch/src/health_bars.c`, `src/heroes.c` (new), `main.c`,
`one_patch.h`, `TheOnePatch.ini` (`[Heroes]`), `mod.json` (the Heroes panel, two switches, a
feature); the mod's `README.md` and `CHANGELOG.md`.

**Checks.** With both off, nothing changes. With the frame on: a hero's bar shows and hides
exactly as a unit's does (under the pointer, selected, the `\` key, each **When to show**), is
the same size, and has the gold frame, under and above (`Place`) and in player color
(`Colors`); other units' bars are as before. With the glow on (done, 2026-12-04): it shows in
the owner's color under the hero and leaves the rest of the picture as it was. Still to see:
slopes and bridges, a hero dying or going out of sight, alt-tab, a big battle's frame rate.

## A smaller HUD (The One Patch)

**Status: In progress;** released in The One Patch 0.11.0 (2026-12-04), with the checks named
here still open. Research done 2026-12-04: it can be done. Built behind
`[Interface] HudScale`. Checked in a skirmish at 75 % the same day: the console, its buttons,
texts and minimap work. The tooltips were too tall (below); fixed and checked again the same
day: they fit their text. Still open: 90 and 80 %, the Dark side, and the fix shipped with it
for the list of widgets kept at the screen's edges filling up after about eight games (built,
not yet seen in a game).

**Goal.** At 1920 × 1080 the console takes the bottom quarter of the screen. Draw it smaller, at
a scale the player picks.

**Found.**

- The console is one screen, `SCREEN_GAME_CONSOLE` (5, `GameConsole.lsr`, 216 widgets): the
  minimap, the action panel, the portraits and the resources. Its panel is `x 0, y 0.724, w 1,
  h 0.276` of the 4:3 area; all but four widgets lie below `y 0.5`. The four above are small
  texts at the top right (`x 0.747-1, y 0-0.143`) that are not part of the panel. The hero
  portraits (12) and the messages (60) are screens of their own and already keep to the edges.
  The tooltips (10, `GameTooltips.lsr`) are two panels, left and right, each `0.724` tall and
  ending where the console starts, so a tooltip sits on top of the console's side panel.
- **Every widget is placed from its layout's tracks** (`0x5DBE63` position, `0x5DBF25` size,
  absolute, re-read on every update by `0x5CE9FF`, which every widget class calls). Both are
  already hooked (`op_widget_tracked`, `op_widget_sized`). A widget's `SetSize` passes the size
  on to its quads (pictures: `0x5CE828` to `0x5DCCAE`).
- **A text's size is a fraction of the screen height** kept per widget: text labels (type 2,
  vtable `0x7269B0`) and buttons (type 1, `0x727130`) keep it at `+0x190`, with margins at
  `+0x194` and `+0x198`; their layout (`0x5B6EC1`, reached through vtable `+0xEC`) turns it into
  pixels (`0x5D1C2B`: height × size). `SetSize` (`0x5B6A94`) lays the text out again whenever the
  size changes. The key letters are the buttons' own texts, so they follow.
- **Whether the pointer is over the interface** is not a fixed region. `0x46C90A` turns the
  pointer into normalized coordinates and `0x46C81B` asks each visible screen's hit test
  (vtable `+0x13C`, `0x5CA0FB`) in turn; `0x4958A7` does the same for one screen. The hit test
  uses rectangles made when the screen opened, where the layout put them; it is already hooked
  (`SCREEN_HIT_TEST`) for screens 12 and 60.
- **The minimap's overlays** (`0x498A83` and the others) are placed from the minimap widget's
  current rectangle (`+0x50`, `+0x54`, `+0x64`, `+0x68`), so they follow a scaled minimap. So do
  the 3D portrait (`MODEL_RECT`) and the cooldown sweeps (the button's rectangle).

**Design.** `[Interface] HudScale`, a percentage of the game's size (100, the default; 50-100),
as a list under Display on the mod's page (100, 90, 80, 75 %), used while `Keep4x3` is on. In
`src/interface.c`:

- The widgets created while screens 5 and 10 open are remembered (a list started again each
  time the screen opens).
- In `op_widget_tracked`, a console widget whose layout puts it below `y 0.5`, and every tooltip
  widget, moves towards the bottom center of the 4:3 area: `x' = 0.5 + (x − 0.5) × s`,
  `y' = 1 + (y − 1) × s`. `op_widget_sized` scales its width and height by `s`. The texts at the
  top right stay where they are.
- `0x5B6EC1` is wrapped: for such a widget, the text size and margins are scaled by `s` while it
  lays its text out, and put back after.
- `op_hit_point` maps the point back for screens 5 and 10:
  `x = 0.5 + (x' − 0.5) / s`, `y = 1 + (y' − 1) / s` (for the console only below `y 0.5`, and a
  point that maps above the panel's widgets hits nothing).
- `[Debug] LiveHudScale=1` reads `HudScale` again every second while the game runs, to compare
  scales in one game.

**The tooltips' height.** At 75 % a tooltip with a short text was a third taller than its
content. Each of the nine kinds of tooltip (`0x4AC179` and the others) places its own widgets:
the rows under the title by code, then the panel's height is the description's bottom + 0.01
(`0x72A598`) - the panel's top, at least 0.2 (`0x72A6F0`), and `0x4AD8F5` moves every widget so
the panel's top is that height above 0.7239583 (`0x70C6FC`), the game's console top; the rest of
the panel hides behind the console. Those three are the game's shared constants, unscaled, so the
smaller console left a gap of (1 − s) × 0.276 and the least height stayed 0.2. The tooltips' 35
loads of them (`fld`/`fadd dword ptr [address]`) now read the patch's own copies: the console's
top at the scale, `1 + (0.7239583 − 1) × s`, and `0.2 × s`, `0.01 × s`.

The hero portraits and the messages keep their places at the edges.

**Files.** `mods/the-one-patch/src/interface.c`, `one_patch.h`, `main.c`, `TheOnePatch.ini`,
`mod.json`; the mod's `README.md` and `CHANGELOG.md`.

**Checks.** At each scale, on both sides: every console button is clicked where it is drawn,
text fits, the minimap's dots, clicks and camera frame line up, a click just above the console
reaches the battlefield, and tooltips, cooldown sweeps and key letters fit their buttons. Things
that might not follow and need a look: widgets the game moves by code rather than by their
tracks, the action panel's progress bars, and parts drawn by the item tracks of `0x5DC036`
(types 8 and 11).

## Key presets Original and Grid; import and export (mod manager, The One Patch)

**Status: In progress;** released in the mod manager 0.4.0 and The One Patch 0.9.0
(2026-12-02), with the checks in game still to do. Built on 2026-12-02 and checked in the mod
manager at 96 DPI, in English and Russian: the header links fit; the list opens on Custom for a profile with keys of
its own and shows Original, Grid and Custom; picking Grid sets the 66 keys in the list at once,
marks exactly the shared keys in amber and shows the note; removing one key turns the list to
Custom and clears the note; Original gives back the game's keys, and Custom then brings back
the edited keys; **Export…** wrote a new file with the 66 keys; **Import…** of that file after
Original brought them back ("Keys from “grid-export.ini”: 66"); **Import…** of an `.ini` without
`[Keys]` warned and changed nothing; **Cancel** left no `Hotkeys.ini`. Not checked yet: the keys
in game (the build page and a building panel with Grid, `Q` with workers and with a hero, a
hero and a worker selected together), other DPIs.

**Goal.** The key editor offers two presets, **Original** (the game's keys) and **Grid** (every
button's key is its place on the panel), instead of **The game's keys** and **Q W E R instead of
F1-F4**. Players can export the keys to a file and import a file, to share them or keep a copy.

**The preset list shows what the keys are.** Picking a preset sets its keys in the list at once
(there is no **Use** button). The list's box names the preset the keys match, worked out from
the keys themselves (`hk_current_preset`), so a key changed by hand, an import or the keys read
at opening that match no preset show **Custom**. Before a preset replaces keys of the player's
own, the editor keeps them, and the list's last entry, **Custom**, brings them back; so trying a
preset loses nothing. As before, nothing reaches the game until **Save**.

**Grid is a fixed list of keys, not a mode.** A building's buttons always sit in the same slots,
so giving each key the letter of its button's slot is enough; no code has to look at the panel
while the game runs (the "dynamic" grid of [HOTKEYS.md](../mods/the-one-patch/HOTKEYS.md)
phase 3 is dropped). The slots come from `Rings.exe` 1.01.0011:

- The 4 × 3 action panel is `Q W E R` / `A S D F` / `Z X C V`. The panel table (`0x5273DE`)
  puts Eject in slot 9 (`X`), the rally point in 10 and Demolish in 11, a tower's attack in 8;
  the units a building trains fill the first free slots; each research sits in the slot its
  record names (`SpecificIndexForPurchasing`); the upgrade takes the last free slot. Research
  and the Fate powers are already on their slots by default.
- The worker build page is two rows of 7 behind the worker's portrait. Its lists are made at
  `0x44BC5D`: Light Citadel, Mill, Foundry, Tower, Camp, Barracks, Dwarf Hall / Forge, Ranger
  Post, Wilderness Outpost, Nature's Haven, Elven Sanctuary, House of Lore; Dark Goblin Hovel,
  Slaughterhouse, Smelter, Orc Mound, Beast Lair, Fortress of Mordor, Dark Arsenal / Tower,
  Breeding Pit, Shadow Lair, Black Vault, Troll Den. The rows get `Q W E R T Y U` and
  `A S D F G H J`.
- Hero abilities `Q W E R`; a unit's Hold ground, Guard and Patrol (slots 9-11) `X C V`.
  Harvest keeps `Z`, Enter a building moves from `R` (ability 4) to `B`. Upgrade is `C` (its
  slot on the Camp and the Tower; on the Citadel and the Fortress it is in slot 9) and Eject `X`.
  The held keys `A` and `S`, Demolish and Kill keep the game's keys.
- **Shared keys.** Hero abilities and the held `A` and `S` share keys with the worker build page,
  which the game's rules forbid, so the editor marks them. In play this is harmless for the
  abilities: the input context with the build keys registers the unit orders and abilities
  first and the build keys of the player's side after them, the units' context has no build keys
  (`0x46886C`), and a later registration overwrites an earlier one on the same key
  (`0x5FB7CE`), so with workers selected `Q` builds and a hero has no build keys. With
  workers selected, `A` and `S` place a Forge and a Ranger Post (Light) or a Tower and a
  Breeding Pit (Dark) instead of being held, as `A` already does for the Dark Arsenal by default.
  A preset may carry a note, shown when it is used, that says so.

**Import and export.** Two links beside **Cheat sheet**. **Export** writes the keys in the
editor, as they are now, to a file the player picks, in the format of `Hotkeys.ini` (only the
keys that differ from the game's). **Import** reads such a file: every key goes back to the
game's, then the file's keys are set, and the note under the list says how many were read. As
with a preset, nothing reaches the game until **Save**. The file dialogs are the Windows ones
(`IFileOpenDialog`, `IFileSaveDialog`), with `*.ini` as the file type.

**Files.** `mods/the-one-patch/hotkeys.json` (the presets, a preset's `note`),
`launcher/hotkeys.c` (import, export, notes), `launcher/shell.c` (the file dialogs),
`launcher/ui.c`, `launcher/main.c`, `launcher/text.c`, `launcher/launcher.h`,
`tools/imports/kernel32.def` (`GetPrivateProfileSectionNamesW`); the mod's
`HOTKEYS.md`, `README.md`, `mod.json` and `CHANGELOG.md`; `README.md`, `docs/CHANGELOG.md`.

**Checks.** The Grid preset checked against the panel table rebuilt from the database (every
building's slots), the game's log line for the Citadel and the captures of both build pages.
In the mod manager, English and Russian: the presets list, picking each, Custom after a change
and after picking it, the note; export
then import of a changed set of keys, and an import of a file that is not a keys file. In game:
the build page and a building panel with Grid, and `Q` with workers and with a hero.

## Better health bars (The One Patch)

**Status: In progress;** released in The One Patch 0.8.0 (2026-11-29), with the checks below
still to do. Built on 2026-11-29 and checked in game the same day at 1920 × 1080, in a running
skirmish (Light against Dark) and in a new one on Хитрый Бильбо (Dark against the computer):

- Every setting at its default draws as the game: a unit's bar under its feet while the pointer
  is on it.
- Always: a new game starts with every unit's and building's bar, and `\` hides them,
  the buildings' too.
- When damaged, with `\` off: a building at about 98% keeps its bar, the full units and
  buildings show none.
- Above: units' bars just over their heads (archers, Ents, a hobbit, slaves, a goblin hero),
  buildings' over their tops (tents, a tower, a fortress, a hall, a goblin hovel).
- Player color: the orange player's bars are orange.
- Fit: a tent's bar is about 120 pixels, a fortress's 360 (the 4:3 width is 1440); without
  it, every building's is 360, where the game drew 480.
- The mod's page at 96 DPI, in English and Russian: the Health bars panel, the When to show
  list open, picks by a click and by Down, Enter written to `TheOnePatch.ini`.

Not checked yet: a hurt unit's bar on the screen (none was hurt in view in time), a poisoned
unit's and a burning building's colors, a summoned unit's second bar, a big battle with every
bar on, Reset to defaults on the page, other DPIs.

**Goal.** Health bars with a settings section of their own: when they show (when selected, as
now; when damaged; always), where (under, as now, or above), their color (by health, as now, or
the owner's), and whether a building's bar fits the building (a tent's bar is now as wide as
the Citadel's).

**How the game draws them.** Each battlefield frame the frame function resets the bar object
(`0xB74DE0`, at `0x40749D`), queues the units' bars (`0x447DFC`) and the buildings' bars
(`0x52BF48`) as quads, at most 1,000 a frame (`0x4B890F`), and draws them (`0x4B7270`). A bar
is two quads (`0x4B887A`): a black background (`0xBDC3B0`) and, 1 pixel inside it, the fill, as
long as the health.

- **Units** (the list `0xB66F88`). A unit gets a bar when the local player sees it (`0x53599B`),
  it is alive, it is not in state 10 or 11 (`+0x57C`), and, if it is hidden, only for its
  allies. While the `\` key's flag (`0xB9A618`) is off, only while the unit's bar fade (`+0xBF0`)
  is above zero: it rises while the unit is selected (`+0xBE4`) or highlighted (`+0xBE6`: under
  the pointer, `0x44818E`, or inside the drag box, `0x44881E`), falls otherwise (`0x435AE5`),
  and stops at 0.75 (1 for types with `+0x50` set). The player's own units show it only while
  highlighted. While the flag is on, every unit has one. The flag is cleared at every game
  start (`0x4B805C`), so the bars always start off.
- **Buildings** (the list `0xB67064`, each with its object at `+0xBC`). A bar only while the
  object's fade (`+0x850`) is above zero; the `\` key does not change them. The player's own
  building that is training or researching gets a second bar under it, the progress
  (`0x4B8468`).
- **Where.** A unit's box (`0x437A15`) is its half size, then its center in the world. The bar
  is centered under the bottom of the box, 3.6% of the screen's height lower (`+0x25830`). A
  building's bar is centered under its footprint on the screen (`0x4B896F`: the four bottom
  corners of its box, `0x561720`, put on the ground and projected).
- **How big.** Set every frame from the screen size (`0x4B87B6`): units 5% of the screen's
  width by 0.76% of its height (96 × 8 pixels at 1920 × 1080), buildings 25% of the width (480
  pixels), however big the building and however far the camera. On a wide screen they are a
  third wider than at 4:3, because the width is the whole screen's.
- **Color.** Health (`0x43ACD7`: `+0x50C` over the most) below the database's lower threshold
  (`0x80E5A8` `+0x68`, a percentage) is red (`0xBDC3A0`, 0.80 0.18 0.11), below the upper one
  (`+0x64`) yellow (`0xBDC3A4`, 0.85 0.82 0.08), else green (`0xBDC39C`, 0.22 0.64 0.17). A
  poisoned unit (`+0xF60`) is purple (`0xBDC3C4`, 0.77 0.25 0.99), a burning building
  (`0x440738`) orange (`0xBDC3BC`, 1 0.5 0). The player's own units with a second meter
  (`0x43AC43`; a summoned unit's time left) get a second bar under the first, white
  (`0xBDC3AC`).
- **A player's color** is at player `+0xA4` (`0x55CCE5` on `0xB505E4`, which the exported
  script function `PlayerGetTeamColor`, `0x4C96FF`, reads too). A unit's owner is at `+0x504`, a
  building's at `+0xB8`.

**What can be done.** All five asks:

1. **Only damaged ones**: yes. The patch decides which bars are drawn, so it can draw one on
   every damaged unit and building, besides the selected and highlighted ones the game already
   shows.
2. **All bars from the start**: yes, by setting the `\` key's flag when a game starts. It is
   the "Always" choice below.
3. **Above**: yes. A unit's top is the top of its box (center plus half height); a building's
   is the top of its box, projected as its footprint is. Not known yet: how closely the boxes
   fit the models (banners, spears, riders, Ents, the Balrog, towers).
4. **Player colors**: yes, from the owner's color.
5. **Scaled to the building**: yes. Its footprint on the screen gives its width there, so the
   bar can follow it, and it then also shrinks as the camera zooms out.

**Design.**

- The patch takes the two calls in the frame function (`0x4074A2` to `0x447DFC`, `0x4074A7` to
  `0x52BF48`) and queues the bars itself, with the game's own checks (the functions above) and
  its own quad function (`0x4B887A`). The group numbers (`0x44808D`) stay the game's. With every
  setting at its default it draws what the game draws (apart from the 4:3 width, below), which
  the screenshots check.
- **Settings.** The health bars get a section of their own, `[HealthBars]` in
  `TheOnePatch.ini`, and a "Health bars" panel on the mod's page:

  | Setting | On the page | Choices | Default |
  | --- | --- | --- | --- |
  | `Show` | When to show | 0 When selected, 1 When damaged, 2 Always | 0 |
  | `Place` | Where | 0 Under, 1 Above | 0 |
  | `Colors` | Color | 0 By health, 1 Player color | 0 |
  | `Scale` | Fit the bar to the building | 0 off, 1 on | 0 |

- **When** (`Show`).
  - *When selected*: the game's own rule. A bar fades in while a unit or building is selected
    or highlighted (under the pointer or in the drag box); the player's own units show it only
    while highlighted.
  - *When damaged*: as When selected, and also every damaged unit and building the player sees,
    at 0.75 opacity (1 for the types the game shows opaque). Under construction a building's
    health grows with the work, so its bar shows the progress.
  - *Always*: every unit and building the player sees. A game starts with the `\` key's flag on.
  - The `\` key still switches all bars on and off over the chosen setting (off from Always is
    When selected), and now does it for buildings too.
- **Where** (`Place`). Under is the game's place. Above: a unit's bar is centered over the top
  of its box, 0.6% of the screen's height up. A building's box is not tight (its center is on
  the ground; a tent's top is about 1 × its half height above it, a fortress's 2 ×), so its bar
  goes 1.5 × the half height up, which puts it over every building tried, a tent's a little
  high.
- **Color** (`Colors`). By health is the game's green, yellow and red. Player color fills the
  bar with its owner's color; its length still shows the health. Either way a poisoned unit
  stays purple, a burning building orange, and the second bar white.
- **Scale** (`Scale`). On, a building's bar is 60% as wide as its footprint on the screen (the
  footprint is wider than the model), at least a unit's bar and at most the game's width; units
  keep one size. Off, the game's sizes.
- Either way, while `Keep4x3` is on, the sizes come from the 4:3 width (height × 4/3), as the
  rest of the interface, so bars keep their shape on a wide screen.
- Bars whose place is off the screen are not queued, so the 1,000 quads go to the ones that
  show; the log says the first time the batch was full.
- For research and tuning: `[Debug] LogHealthBars=1` logs the boxes of the first units and
  buildings drawn; `[Debug] LiveHealthBars=1` reads `[HealthBars]` again every second while the
  game runs, with the gap, the fit and the building top as `[Debug]` numbers.
- **The mod's page.** `mod.json` gets a new option type, `choice`: a `section`, a `key`, a
  `default` and `choices`, each a `value` and a `label`. The page shows it as a dropdown, like
  the resolution, and writes the value to the `.ini` as it is picked. When to show, Where and
  Color are choices; Fit the bar to the building is a switch.

**Files.** `mods/the-one-patch/src/health_bars.c` (new), `main.c`, `one_patch.h`,
`TheOnePatch.ini` (the `[HealthBars]` section), `mod.json` (the panel and a feature), the
mod's `README.md` and `CHANGELOG.md`. For the `choice` type: `launcher/mods.c`,
`launcher/launcher.h`, `launcher/ui.c`, `launcher/main.c`, `README.md` (the `mod.json`
table) and `docs/CHANGELOG.md`.

**Checks.** In game at 1920 × 1080, in a skirmish with an ally and an enemy, and with
`WidenView` and `Keep4x3` both on and off:

- Every setting at its default: screenshots match the game without the patch (bars under the
  feet, the same colors; the same sizes with `Keep4x3` off).
- When damaged: hurt units and buildings of every player show bars and lose them when healed;
  full ones show them only while selected or under the pointer; hidden enemies show none; a
  construction site shows its progress.
- Always: a new game and a loaded one start with every bar. In each setting `\` switches all
  bars on and off, for units and buildings.
- Above: bars over infantry, riders, a troll, an Ent, the Balrog, a tent, a tower and the
  Citadel, close up and zoomed out.
- Player colors in a game of four or more players, dark colors against the black background
  included; a poisoned unit stays purple and a burning building orange; a summoned unit's
  second bar is there.
- Scale: a tent's, a tower's and the Citadel's bars, close up and zoomed out.
- A big battle with every bar on: the log says whether the batch filled; the frame rate is the
  same as the game's own `\`.
- The mod's page at 96 DPI, in English and Russian: the Health bars panel, each dropdown open,
  and `TheOnePatch.ini` after each pick and after Reset to defaults.

## Keys on the Fate powers (The One Patch)

**Status: Done** (The One Patch 0.8.0, 2026-11-29). Checked in game on 2026-11-29.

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

**Status: Done** (The One Patch 0.8.0, 2026-11-29). Checked in game on 2026-11-29 at 1920 ×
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

**Status: Done** (mod manager 0.3.0, 2026-11-29). Checked on 2026-11-29 with screenshots at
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

**Status: In progress;** released in The One Patch 0.8.0 (2026-11-29), with the checks below
still to do. Built and checked outside the game (2026-11-29): a test program mapped
`Rings.exe`, loaded the patch and drove the game's own file functions on a test file. All four
sites applied; reads, seeks, the end of the file, closing and reopening gave the file's exact
bytes; a field-at-a-time reader was turned into memory at the 32nd read, a header reader, a
block reader and a marked file were not. The game's reader went through the file 4 bytes at a
time in 3 ms instead of 615 ms. Archive entries are not tested (that needs the game's
archives).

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

**Status: In progress;** released in The One Patch 0.8.0 (2026-11-29), with the checks below
still to do. Built and checked outside the game (2026-11-29), in the same test program: both
sites applied; the lookup answers none once the unit table is freed (the unpatched code
returned a pointer into nothing), and the path check let the removal run for a waypoint ahead,
the second and the last, and kept the path for the first and for one not ahead. In game
(2026-11-29): skirmishes and a saved game play as before, and quitting to Windows from a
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

**Status: Done** (The One Patch 0.8.0, 2026-11-29). Checked in game on 2026-11-29: the ground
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

**Status: In progress;** released in The One Patch 0.8.0 (2026-11-29), with the checks below
still to do. Built and played in a skirmish (2026-11-29): orders feel immediate. The first
build crashed on every start, because it carried out a turn while the map was still loading;
the patch now takes over only when the turn timer starts the game. Still to do: the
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
keys in tooltips and on buttons, is mostly done (0.5.0 to 0.7.0). Of phase 3, grid keys are
built as the Grid preset (see "Key presets Original and Grid" above); the rest is a proposal.

The plan is [HOTKEYS.md](../mods/the-one-patch/HOTKEYS.md).
