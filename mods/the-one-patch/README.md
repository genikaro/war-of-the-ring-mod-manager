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

**Menus and the HUD keep their 4:3 shape.** The interface is laid out in normalized
coordinates for a 4:3 screen and was stretched to the width of a wide screen. With the patch it
is drawn at its true proportions in a 4:3 area centered on the screen: menus get dark bars at
the sides, and in game the console sits in the middle of the bottom edge while the world fills
the whole screen. Clicks, the mouse cursor, text, word wrap and the minimap's markers follow
the same layout.

## Settings

The mod manager's **Settings** button edits these; they live in `TheOnePatch.ini`, next to the
DLL:

| Key | Default | Meaning |
| --- | --- | --- |
| `[Display] Width`, `Height` | `0` | Render resolution in pixels; `0` uses the desktop's. |
| `[Interface] Keep4x3` | `1` | `1` keeps menus and the HUD 4:3 and centered; `0` stretches them as the game does. |

`TheOnePatch.log` is written next to the DLL on every start: the settings, the resolution and
how many patch sites were applied.

## Checked

On Windows 11 at 1920×1080 with the Russian `Rings.exe` 1.01.0011 (SHA-256 `7d9e30a7…b435a`,
itself a community widescreen-patched executable): the main menu, the single player menu, the
skirmish setup screen and a skirmish match (selection, unit portraits, command card, tooltips,
minimap markers and clicks, cursor).

## Known issues and next steps

- **Long labels overflow their buttons**, e.g. the Russian "Кампания Света". The buttons now have
  their designed 4:3 width; the text is as long as at a true 4:3 resolution.
- **The 3D view keeps the horizontal field of view** of 4:3, so a wide screen shows the same width
  of the battlefield and less of it vertically. Widening the view instead (Hor+) is the next step.
- **Not checked yet:** the in-game menu (Esc), save/load, campaign briefings and cinematics, the
  loading screen, victory/defeat screens, chat, and screens of the other faction's console.
  Anything still drawn the stretched way will show up there first.
- The in-game resolution list now has one entry, the configured size.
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

**Interface** (`src/interface.c`). `GET_RENDER_SIZE` (`0x5A6453`, `ecx` = &width, `eax` =
&height) answers the screen size to everything. The patched call sites get the 4:3 interface
width instead (height × 4/3), and positions are moved right by half the spare width:

| Where | What it does |
| --- | --- |
| `0x5DCBC4`, `0x5DCC34`, `0x5DCCAE`, `0x5DCD12` | A control's pixel rectangle (`+0x84`…`+0x94`) from its normalized one (`+0x74`…`+0x80`); `0x5DD183` turns it into four screen-space vertices |
| `0x5D2880`, `0x5D0E97` | Lays out a text line: left edge = width × anchor (`+0x2C`), aligned; then places each glyph |
| `0x5D183F` | A text box's clip rectangle |
| `0x5D2189`, `0x5D200E`, `0x5D230F`, `0x5D2489`, `0x5D0AE9` | Text measuring for word wrap and the caret |
| `0x5C546D` … `0x5C5A70` (10) | Interface mouse handlers: pointer pixel → normalized |
| `0x46C6ED`, `0x46C73F`, `0x46C90A` | The game's pointer helpers: "is the pointer over the HUD", minimap clicks |
| `0x496D3A`, `0x5DA78F` | The icon that follows the pointer, and the cursor |
| `0x4B7C86`, `0x4B70D7` calls in `0x498A83`, `0x498DBD`, `0x49AA49`, `0x499A76`; the vertices in `0x499D8D` | Minimap markers, alerts and the camera frame, remapped from stretched pixels into the interface area |

Left to the game's own math, which is right for a full screen: the 3D world and what is drawn
in it (selection circles, the selection box). Health bars and full-screen fades have not been
looked at yet.
