/*
 * The interface keeps its 4:3 shape.
 *
 * Every menu, dialog and HUD control in Rings.exe is laid out in normalized screen
 * coordinates (0..1, designed for 1024x768). A control stores its normalized rectangle at
 * +0x74 (x, y, w, h) and the pixel rectangle derived from it at +0x84 (x, y) and +0x90
 * (w, h); the pixel rectangle is screen width x normalized x, screen height x normalized y,
 * so on a wide screen everything is stretched sideways. The four functions that derive it
 * ask GET_RENDER_SIZE (0x5A6453) for the screen size.
 *
 * The patch lays the interface out in a 4:3 "interface width" (height x 4/3) centered on the
 * screen: controls, text, word wrap, the minimap's overlays and the pointer all use it, so the
 * interface is undistorted and clicks land on what is drawn. The 3D world fills the screen.
 * Two exceptions: plain or black controls spanning the screen's width (the dimming behind in-game
 * menus) still cover the whole screen, and the hero portraits and the messages panel keep to the
 * screen's edges, as they do at 4:3.
 *
 * [Interface] HudScale draws the console smaller, and the tooltips that sit on it, about the
 * bottom center of the 4:3 area: their widgets' tracked rectangles are scaled, their texts' sizes
 * while the texts are laid out, and the point a screen's hit test checks is mapped back. Quads,
 * texts, the minimap's overlays, the 3D portrait and the cooldown sweeps follow the rectangles.
 */
#include "one_patch.h"

#define GET_RENDER_SIZE 0x5A6453   /* ecx = &width, eax = &height */
#define BUILD_QUAD      0x5DD183   /* eax = control: writes its 4 screen vertices from +0x84..+0x94 */

/* The five control layout functions (0x5DCBC4 recompute, 0x5DCC34 set position, 0x5DCCAE set
 * size, 0x5DCD12 set width, 0x5DCD50 set height) end by calling BUILD_QUAD; just before it,
 * op_place_control redoes the pixel x and width from the normalized rectangle. */
static const DWORD quad_sites[] = { 0x5DCC2D, 0x5DCC8C, 0x5DCD09, 0x5DCD47, 0x5DCD88 };
#define CONTROL_NX 0x74
#define CONTROL_NY 0x78
#define CONTROL_NW 0x7C
#define CONTROL_NH 0x80
#define CONTROL_PX 0x84   /* the five functions set x = width * nx, y = height * ny, w, h alike */
#define CONTROL_PY 0x88
#define CONTROL_PW 0x90
#define CONTROL_PH 0x94
/* The main menu's 3D scene is drawn in a viewport as wide as the screen and this many screen
 * heights tall (1.0402, read at 0x556C08 by the menu camera's viewport set-up, 0x556BB8), its
 * projection centered on it. */
#define MENU_VIEW_HEIGHT 0x70CF10
#define CONTROL_ART_STATE 0x9C   /* the control's art set, 0 when it has none */
#define CONTROL_COLOR     0xF4   /* ARGB, copied into the vertices */
/* How far from the screen's edges a black quad may stop and still span its width: the game's
 * layouts put the dimming behind the in-game Load menu, and the Save menu's once it has moved,
 * at x -0.00187 with width 1, 2 pixels short of the right edge at 1024 wide. */
#define SPAN_SLACK 0.01f

/* OPEN_SCREEN (ecx = screen, Screens table index on the stack) loads the screen's layout and
 * creates its widgets before it returns. */
#define OPEN_SCREEN        0x5C8D2F
#define OPEN_SCREEN_RESUME 0x5C8D35   /* after push esi; push edi; mov edi,[esp+0xC] */
static const BYTE open_screen_code[6] = {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C};
/* Every screen's destructor ends in SCREEN_DESTRUCT (ecx = screen), the base screen's: it sets
 * the base vtable (0x726BD0) and frees the widgets, and keeps the Screens index at +0x1C. */
#define SCREEN_DESTRUCT        0x5C8B34
#define SCREEN_DESTRUCT_RESUME 0x5C8B3E   /* after push esi; push edi; mov edi,ecx; lea eax,[edi+0x2C0] */
static const BYTE screen_destruct_code[10] = {0x56, 0x57, 0x8B, 0xF9, 0x8D, 0x87, 0xC0, 0x02, 0x00, 0x00};
/* Every widget (button, image, text, list...) starts in WIDGET_CONSTRUCT (esi = widget), which
 * sets its normalized rectangle: x +0x50, y +0x54, w +0x64, h +0x68. Quads, texts, clones and
 * the pointer's hit test all follow that rectangle. */
#define WIDGET_CONSTRUCT        0x5CE8B9
#define WIDGET_CONSTRUCT_RESUME 0x5CE8C0   /* after push 8; pop edx; push edx; lea eax,[esi+0x14] */
static const BYTE widget_construct_code[7] = {0x6A, 0x08, 0x5A, 0x52, 0x8D, 0x46, 0x14};
#define WIDGET_NX 0x50
/* In the widget update (0x5CE9FF, ebx = widget): WIDGET_TRACK (ecx = layout track, time and
 * &rect on the stack, ret 8) evaluates the position, then the widget's SetRect/SetPos takes it. */
#define WIDGET_TRACK      0x5DBE63
#define WIDGET_TRACK_SITE 0x5CEA3D

/* WIDGET_SIZE (ecx = layout track, time on the stack, ret 4) writes the width to [edi] and the
 * height to [esi]; called in the widget update right after the position. */
#define WIDGET_SIZE      0x5DBF25
#define WIDGET_SIZE_SITE 0x5CEA84
/* A 3D model shown in the interface (cutscene speakers, 0x5C9399) gets its viewport from
 * MODEL_RECT (eax = model widget, esi = &rect left, top, right, bottom in pixels), which is
 * the render target's width times the widget's normalized x: the stretched mapping. */
#define MODEL_RECT      0x5EF291
#define MODEL_RECT_SITE 0x5C9B0F
/* Every screen's hit test (vtable +0x13C, ret 8). */
#define SCREEN_HIT_TEST        0x5CA0FB
#define SCREEN_HIT_TEST_RESUME 0x5CA100   /* after push ebp; mov ebp,esp; push ecx; push ecx */
static const BYTE screen_hit_test_code[5] = {0x55, 0x8B, 0xEC, 0x51, 0x51};

/* Screens whose widgets belong at the screen's edges rather than in the 4:3 area. */
#define SIDE_FIT 2   /* full-width widgets span the screen, the others stay in the 4:3 area */
static int screen_side(int screen)
{
    switch (screen) {
    case 0x0C: return 1;          /* SCREEN_GAME_CONSOLE_HERO_PORTRAITS: right edge */
    case 0x3C: return -1;         /* SCREEN_GAME_CONSOLE_MESSAGES: left edge */
    case 0x39: return SIDE_FIT;   /* SCREEN_CINEMATIC_BARS: the bars span the screen */
    }
    return 0;
}
/* Text: a line's left edge is screen width x its normalized anchor (+0x2C), minus the line's
 * width for right or centered alignment; then each glyph is placed by GLYPH_POSITION. */
#define GLYPH_POSITION  0x5D0E97   /* eax = glyph, [esp+4] = x, [esp+8] = y (pixels) */
static const DWORD text_layout_sites[] = {
    0x5D28AB,   /* 0x5D2880 lay out a text line */
    /* Text measuring: pixel widths <-> normalized widths, used for word wrap and the caret. */
    0x5D2201,   /* 0x5D2189 width of a string, normalized */
    0x5D202C,   /* 0x5D200E width of a glyph run, normalized */
    0x5D234B,   /* 0x5D230F character at a normalized width */
    0x5D24C5,   /* 0x5D2489 character at a normalized width */
    0x5D0B35,   /* 0x5D0AE9 line break for a normalized width */
    0x5D1C8A,   /* 0x5D1C2B build a text: its normalized width (+0x20) is pixels / width */
};
static const DWORD glyph_sites[] = {
    0x5D2A19,   /* in 0x5D2880 */
};
/* A text box (0x5D183F) shows only glyphs inside its pixel box: left = width x +0x48,
 * right = width x +0x50. Each edge is computed by 8 bytes that become a call to a stub. */
#define TEXT_BOX_SIZE   0x5D1862
#define TEXT_BOX_LEFT   0x5D18A3   /* fld st(1); fmul [esi+0x48]; fstp [ebp-0x68] */
#define TEXT_BOX_RIGHT  0x5D18B3   /* fld st(1); fmul [esi+0x50]; fstp [ebp-0x60] */
static const BYTE text_box_left_code[8] = {0xD9, 0xC1, 0xD8, 0x4E, 0x48, 0xD9, 0x5D, 0x98};
static const BYTE text_box_right_code[8] = {0xD9, 0xC1, 0xD8, 0x4E, 0x50, 0xD9, 0x5D, 0xA0};
/* Calls to GET_RENDER_SIZE in the interface's mouse handlers (pixel x is their first argument). */
static const DWORD mouse_sites[] = {
    0x5C5480, 0x5C552B, 0x5C55D6, 0x5C5681, 0x5C572C,
    0x5C57D7, 0x5C5882, 0x5C592D, 0x5C59D8, 0x5C5A83,
};

/* The game's own pointer helpers: pixel -> normalized for "is the pointer over the HUD" and
 * minimap clicks. Their GET_RENDER_SIZE calls, and where each keeps the pixel x. */
#define POINTER_AT_ARG_C   0x46C91D   /* 0x46C90A: x at [ebp+0xC] */
#define POINTER_AT_ARG_10  0x46C752   /* 0x46C73F: x at [ebp+0x10] */
#define POINTER_FIELD      0x46C700   /* 0x46C6ED: x in the mouse state at [esi+8] ... */
#define POINTER_FIELD_LOAD 0x46C707   /* ... loaded by fild [esi+8]; mov eax,[ebp-4] */
#define POINTER_ICON       0x496D65   /* 0x496D3A: the icon that follows the pointer, x at [ebp-4] */
#define POINTER_CURSOR     0x5DA7A2   /* 0x5DA78F: places the mouse cursor, x at [ebp+0xC] */
/* GET_SCREEN_SIZE (ecx = &width, edx = &height): the messages panel (0x47161A) keeps
 * 1 / width as the size of a pixel, to scroll its lines by whole pixels. */
#define GET_SCREEN_SIZE    0x41246E
#define MESSAGES_PIXEL     0x47220C
/* A cutscene speaker's 3D head (0x555CE1, from the cinematic screen) gets its viewport from
 * its frame widget's normalized rectangle times the screen size: the stretched mapping. It
 * gets the interface width, and its x the interface offset. */
#define SPEAKER_SIZE       0x555CF3
#define SPEAKER_X          0x555D4F   /* mov [ebp-0x2C],eax (viewport x); fld [ebp-0xC] */
static const BYTE speaker_x_code[6] = {0x89, 0x45, 0xD4, 0xD9, 0x45, 0xF4};
static const BYTE pointer_field_code[6] = {0xDB, 0x46, 0x08, 0x8B, 0x45, 0xFC};

/* Minimap overlays (unit dots, alerts, the camera frame) are laid out by the game in
 * stretched screen pixels (screen width x the minimap's normalized rectangle). Their draw
 * calls are remapped into the interface area: x' = offset + x * scale, w' = w * scale. */
#define SET_QUAD     0x4B7C86   /* eax = sprite; x, y, w, h (float pixels) on the stack */
#define SET_LINE     0x4B70D7   /* eax = line; x1, y1, x2, y2 */
#define LOCK_VERTICES 0x5ABAF2  /* in 0x499D8D, edi = the camera frame's 4 vertices (stride 0x14) */
static const DWORD minimap_quad_sites[] = {
    0x498C9C,                                         /* 0x498A83 */
    0x498FFC, 0x49925C, 0x4994C4, 0x4996FF,           /* 0x498DBD alerts */
    0x49AC64,                                         /* 0x49AA49 */
};
#define MINIMAP_LINE_SITE  0x499D4D   /* 0x499A76 */
#define MINIMAP_FRAME_SITE 0x499FBC   /* 0x499D8D camera frame */

/* Ability cooldowns: 0x4BBBD1 (from the HUD render) builds the clock sweep over each recharging
 * button, 10 vertices {x, y, z, rhw, color, u, v} per button, from its normalized rectangle times
 * the screen size (GET_SCREEN_SIZE at 0x4BBC13): the stretched mapping, so the sweep was drawn a
 * third wider and off to the side of its button. Just before the vertex buffer is unlocked, every
 * vertex's x is moved into the interface area. */
#define UNLOCK_VERTICES      0x5ABB52   /* esi = vertex buffer */
#define COOLDOWN_UNLOCK_SITE 0x4BC143   /* in 0x4BBBD1, at its ebp: */
#define COOLDOWN_OWNER       8          /*   [ebp+8] the sweeps' owner; +0x68 the list of sweeps */
#define COOLDOWN_LIST        0x68       /*   (first node, its element at +8) */
#define COOLDOWN_BUFFER      0x64       /*   [ebp-0x64] the vertex buffer: +8 stride, +0xC vertices it holds */
#define COOLDOWN_VERTICES    0x60       /*   [ebp-0x60] the locked vertices */
#define COOLDOWN_COUNT       0x54       /*   [ebp-0x54] vertices used, 10 per sweep (set only if any) */
#define COOLDOWN_STRIDE      7          /* floats per vertex */

DWORD op_get_render_size = GET_RENDER_SIZE, op_build_quad = BUILD_QUAD, op_glyph_position = GLYPH_POSITION,
      op_set_quad = SET_QUAD, op_set_line = SET_LINE, op_lock_vertices = LOCK_VERTICES;
int op_interface_offset;          /* pixels left of the 4:3 interface area */
float op_interface_offset_f;
float op_interface_scale = 1.0f;  /* interface width / screen width */

void __cdecl op_interface_size(int *width, int *height)
{
    int w = *width, h = *height;
    if (op_config.interface_4x3 && h > 0 && w * 3 > h * 4) {
        int interface_width = (h * 4 + 1) / 3;
        op_interface_offset = (w - interface_width) / 2;
        op_interface_scale = (float)interface_width / (float)w;
        *width = interface_width;
    } else {
        op_interface_offset = 0;
        op_interface_scale = 1.0f;
    }
    op_interface_offset_f = (float)op_interface_offset;
}

/* The screen size as the game knows it (GET_RENDER_SIZE without any narrowing). */
void op_screen_size(int *width, int *height)
{
    int *w = width, *h = height;
    __asm__ volatile("call *%[fn]" : "+c"(w), "+a"(h) : [fn] "m"(op_get_render_size) : "edx", "memory", "cc");
}

#define F(object, offset) (*(float *)((BYTE *)(object) + (offset)))

int op_loading_screen = -1;   /* Screens table index being loaded, or -1 */

/* Widgets created by a screen that belongs at an edge, with that side (+1 right, -1 left).
 * Every widget passes WIDGET_CONSTRUCT, so a pointer reused by another widget is dropped; and a
 * screen's widgets are dropped when it opens again, since the game frees its screens with their
 * widgets (a new game makes new ones), or the list would fill up after a few games. */
static struct { BYTE *widget; int screen; int side; int spans; } edge_widgets[512];
static int edge_widget_count;

/* HudScale: the console (GameConsole.lsr: its panel is x 0, y 0.724, w 1, h 0.276) and the
 * tooltips (GameTooltips.lsr: a panel at each side, 0.724 tall, ending where the console starts).
 * The console's widgets above HUD_TOP, a few texts at the top right, are not part of the panel
 * and stay. The widgets each screen creates are listed again every time it opens. */
#define SCREEN_GAME_CONSOLE 0x05
#define SCREEN_GAME_TOOLTIPS 0x0A
#define HUD_TOP 0.5f
static float hud_scale = 1.0f;
static struct { BYTE *widget; BYTE screen; BYTE scaled; } hud_widgets[1024];
static int hud_count;
/* Text labels (type 2, vtable 0x7269B0) and buttons (type 1, 0x727130) lay their text out in
 * TEXT_LAYOUT (ecx = widget, vtable +0xEC), from the text's size, a fraction of the screen's
 * height, and its margins, fractions of the screen. A change of the widget's size lays it out
 * again (0x5B6A94). */
#define TEXT_LAYOUT        0x5B6EC1
#define TEXT_LAYOUT_RESUME 0x5B6ECC   /* after push ebp; lea ebp,[esp-0x78]; sub esp,0x130 */
static const BYTE text_layout_code[11] = {0x55, 0x8D, 0x6C, 0x24, 0x88, 0x81, 0xEC, 0x30, 0x01, 0x00, 0x00};
#define TEXT_SIZE     0x190
#define TEXT_MARGIN_X 0x194
#define TEXT_MARGIN_Y 0x198
/* Each of the nine kinds of tooltip (0x4AC179 and the others) fits its panel to its text, in the
 * widgets' current coordinates: the height is the description's bottom + TOOLTIP_MARGIN - the
 * panel's top, at least TOOLTIP_MIN, and 0x4AD8F5 moves the tooltip's widgets so its top is that
 * height above TOOLTIP_BOTTOM, where the console starts; the rest of the panel is behind the
 * console. These constants are shared with other code, so the tooltips' loads of them are pointed
 * at the patch's own copies, which follow HudScale (fld/fadd dword ptr [address], 6 bytes). */
#define TOOLTIP_BOTTOM 0x70C6FC   /* 0.7239583 */
#define TOOLTIP_MIN    0x72A6F0   /* 0.2 */
#define TOOLTIP_MARGIN 0x72A598   /* 0.01 */
static const DWORD tooltip_bottom_sites[] = {
    0x4AC27F, 0x4AC50B, 0x4AC605, 0x4AC999, 0x4ACD42, 0x4AD0D2, 0x4AD16A, 0x4AD4F7, 0x4AD8DD,
};
static const DWORD tooltip_min_sites[] = {
    0x4AC268, 0x4AC279, 0x4AC4D3, 0x4AC5EE, 0x4AC5FF, 0x4AC982, 0x4AC993, 0x4ACD2B, 0x4ACD3C,
    0x4AD0BB, 0x4AD0CC, 0x4AD153, 0x4AD164, 0x4AD4E0, 0x4AD4F1, 0x4AD8C6, 0x4AD8D7,
};
static const DWORD tooltip_margin_sites[] = {   /* the bottom margin, and a gap between rows at 0x4ACC83 */
    0x4AC25F, 0x4AC4C7, 0x4AC5E5, 0x4AC979, 0x4ACC83, 0x4ACD22, 0x4AD0B2, 0x4AD4D7, 0x4AD8BD,
};
static float tooltip_bottom = 0.7239583f, tooltip_min = 0.2f, tooltip_margin = 0.01f;

static int is_hud_screen(int screen)
{
    return screen == SCREEN_GAME_CONSOLE || screen == SCREEN_GAME_TOOLTIPS;
}

static int find_hud_widget(BYTE *widget)
{
    for (int i = 0; i < hud_count; i++)
        if (hud_widgets[i].widget == widget)
            return i;
    return -1;
}

static void set_hud_scale(int percent)
{
    if (percent < 50)
        percent = 50;
    if (percent > 100)
        percent = 100;
    hud_scale = (float)percent / 100.0f;
    /* The game's own values; a Rings.exe without them has none of the tooltip sites either. */
    if (!op_readable(TOOLTIP_BOTTOM, 4) || !op_readable(TOOLTIP_MIN, 4) || !op_readable(TOOLTIP_MARGIN, 4))
        return;
    tooltip_bottom = 1.0f + (*(float *)TOOLTIP_BOTTOM - 1.0f) * hud_scale;
    tooltip_min = *(float *)TOOLTIP_MIN * hud_scale;
    tooltip_margin = *(float *)TOOLTIP_MARGIN * hud_scale;
}

/* [Debug] LiveHudScale: HudScale again, at most once a second. The widgets take it at their next
 * update; a text is laid out again when its widget's size changes. */
static void read_live_hud_scale(void)
{
    static DWORD next_read;
    DWORD now = GetTickCount();
    if ((int)(now - next_read) < 0)
        return;
    next_read = now + 1000;
    int percent = op_ini_int("Interface", "HudScale", op_config.hud_scale);
    if (percent != op_config.hud_scale) {
        op_config.hud_scale = percent;
        set_hud_scale(percent);
        op_log("interface: the console at %d%% (LiveHudScale)", (int)(hud_scale * 100.0f + 0.5f));
    }
}

/* The main menu's band of mountains: the full-width picture of SCREEN_MENU_BG_EFFECTS
 * (menu_bgeffects.lsr: x 0, w 1, centered at y 0.4977, h 0.5042) in front of its 3D scene. The
 * scene fills the screen with the game's horizontal field of view, so the band has to be
 * stretched across the screen as the game draws it, and grow as much up and down (the scene is its
 * 4:3 picture made bigger), or the scene's volcanoes float above its mountains and the mountains
 * end in straight lines at the 4:3 area's edges. The quads the screen
 * places while it opens are the band's (in pieces, none full width: at x -0.001 and 0.497, still
 * 0 wide then); they are remembered, whatever their width, and while the current map is the
 * menu's scene each is mapped to the whole screen as the game maps it. (Widening the widget does
 * not stretch them: a picture's quads take their size from the picture.) */
#define SCREEN_MENU_BG_EFFECTS 0x18
static BYTE *backdrop_controls[16];
static int backdrop_count;

static int find_edge_widget(BYTE *widget)
{
    for (int i = 0; i < edge_widget_count; i++)
        if (edge_widgets[i].widget == widget)
            return i;
    return -1;
}

/* Half the spare width, in normalized interface units; 0 when the screen is not wider than
 * 4:3 or the interface is stretched. */
static float spare_half(void)
{
    if (!op_config.interface_4x3)
        return 0.0f;
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (h <= 0 || w * 3 <= h * 4)
        return 0.0f;
    float interface_width = (float)h * 4.0f / 3.0f;
    return ((float)w - interface_width) * 0.5f / interface_width;
}

void __cdecl op_widget_constructed(BYTE *widget)
{
    int side = screen_side(op_loading_screen);
    for (int i = 0; i < edge_widget_count; i++)
        if (edge_widgets[i].widget == widget) {
            edge_widgets[i] = edge_widgets[--edge_widget_count];
            break;
        }
    if (side && edge_widget_count < (int)(sizeof edge_widgets / sizeof *edge_widgets)) {
        edge_widgets[edge_widget_count].widget = widget;
        edge_widgets[edge_widget_count].screen = op_loading_screen;
        edge_widgets[edge_widget_count].side = side;
        edge_widgets[edge_widget_count].spans = 0;
        edge_widget_count++;
    }
    int h = find_hud_widget(widget);
    if (h >= 0)
        hud_widgets[h] = hud_widgets[--hud_count];
    if (is_hud_screen(op_loading_screen) && hud_count < (int)(sizeof hud_widgets / sizeof *hud_widgets)) {
        hud_widgets[hud_count].widget = widget;
        hud_widgets[hud_count].screen = (BYTE)op_loading_screen;
        hud_widgets[hud_count].scaled = 0;
        hud_count++;
    }
}

void __cdecl op_screen_loaded(int screen)
{
    int side = screen_side(screen);
    if (side && op_config.interface_4x3) {
        int count = 0;
        for (int i = 0; i < edge_widget_count; i++)
            count += edge_widgets[i].screen == screen;
        op_log("interface: screen %d kept at %s (%d widgets; %d of all screens)", screen,
               side == SIDE_FIT ? "both edges" : side > 0 ? "the right edge" : "the left edge", count,
               edge_widget_count);
    }
}

/* A widget's position is re-read from its layout's animation track (WIDGET_TRACK, into a
 * rectangle x, y, z, scale) every time it updates. For widgets of an edge screen, x moves by
 * half the spare width, so the widget keeps its distance from the screen's edge instead of
 * from the 4:3 area's; its quads, texts and hit test all follow. */
void __cdecl op_widget_tracked(BYTE *widget, float *rect)
{
    if (op_config.live_hud_scale)
        read_live_hud_scale();
    int h = find_hud_widget(widget);
    if (h >= 0) {
        /* HudScale: towards the bottom center of the 4:3 area. */
        int scaled = hud_scale < 1.0f && (hud_widgets[h].screen == SCREEN_GAME_TOOLTIPS || rect[1] >= HUD_TOP);
        hud_widgets[h].scaled = (BYTE)scaled;
        if (scaled) {
            rect[0] = 0.5f + (rect[0] - 0.5f) * hud_scale;
            rect[1] = 1.0f + (rect[1] - 1.0f) * hud_scale;
        }
        return;
    }
    int i = find_edge_widget(widget);
    float shift = i < 0 ? 0.0f : spare_half();
    if (shift == 0.0f)
        return;
    int side = edge_widgets[i].side;
    if (side == SIDE_FIT) {
        /* A widget starting at the left edge spans the screen (its width grows in
         * op_widget_sized); the others stay in the 4:3 area. (The speakers' 3D heads are
         * drawn only while their frame is on the 4:3 area's own coordinates.) */
        edge_widgets[i].spans = rect[0] <= 0.001f;
        if (!edge_widgets[i].spans)
            return;
        side = -1;
    }
    rect[0] += (float)side * shift;
}

/* The size the widget update just read from the layout (see op_widget_tracked). */
void __cdecl op_widget_sized(BYTE *widget, float *width, float *height)
{
    int h = find_hud_widget(widget);
    if (h >= 0) {
        if (hud_widgets[h].scaled) {
            *width *= hud_scale;
            *height *= hud_scale;
        }
        return;
    }
    int i = find_edge_widget(widget);
    if (i >= 0 && edge_widgets[i].spans)
        *width += 2.0f * spare_half();
}

/* TEXT_LAYOUT for a scaled widget: its text's size and margins scaled while it runs. */
static struct { BYTE *widget; float size, margin_x, margin_y; } text_saved[4];
static int text_depth;

void __cdecl op_text_layout_begin(BYTE *widget)
{
    int depth = text_depth++;
    if (depth >= (int)(sizeof text_saved / sizeof *text_saved))
        return;
    text_saved[depth].widget = NULL;
    int h = find_hud_widget(widget);
    if (h < 0 || !hud_widgets[h].scaled)
        return;
    text_saved[depth].widget = widget;
    text_saved[depth].size = F(widget, TEXT_SIZE);
    text_saved[depth].margin_x = F(widget, TEXT_MARGIN_X);
    text_saved[depth].margin_y = F(widget, TEXT_MARGIN_Y);
    F(widget, TEXT_SIZE) *= hud_scale;
    F(widget, TEXT_MARGIN_X) *= hud_scale;
    F(widget, TEXT_MARGIN_Y) *= hud_scale;
}

void __cdecl op_text_layout_end(void)
{
    int depth = --text_depth;
    if (depth >= (int)(sizeof text_saved / sizeof *text_saved) || !text_saved[depth].widget)
        return;
    BYTE *widget = text_saved[depth].widget;
    F(widget, TEXT_SIZE) = text_saved[depth].size;
    F(widget, TEXT_MARGIN_X) = text_saved[depth].margin_x;
    F(widget, TEXT_MARGIN_Y) = text_saved[depth].margin_y;
}

/* MODEL_RECT's pixel rectangle, remapped from the stretched layout into the interface area,
 * when the model is drawn on the screen itself. */
void __cdecl op_model_rect(BYTE *model, int *rect)
{
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (!op_config.interface_4x3 || h <= 0 || w * 3 <= h * 4)
        return;
    /* The render target, found as MODEL_RECT finds it. */
    DWORD target = *(DWORD *)(model + 0x598);
    target = target ? *(DWORD *)(target + 8) : 0;
    target = target ? *(DWORD *)(target + 4) : 0;
    target = target ? *(DWORD *)(target + 8) : 0;
    if (op_config.log_screens) {
        static int logged;
        if (logged++ < 20)
            op_log("model %08x target %dx%d rect %d,%d,%d,%d", (DWORD)model, target ? *(int *)(target + 8) : -1,
                   target ? *(int *)(target + 12) : -1, rect[0], rect[1], rect[2], rect[3]);
    }
    if (!target || *(int *)(target + 8) != w)
        return;
    float interface_width = (float)h * 4.0f / 3.0f;
    float offset = ((float)w - interface_width) * 0.5f, scale = interface_width / (float)w;
    rect[0] = (int)(offset + (float)rect[0] * scale + 0.5f);
    rect[2] = (int)(offset + (float)rect[2] * scale + 0.5f);
}

/* [Debug] LogScreens: small quads that move, with the code addresses on the stack. */
static void trace_moving_quad(BYTE *control)
{
    static struct { BYTE *quad; float nx; } last[256];
    static int count, traced;
    float nx = F(control, CONTROL_NX);
    if (traced >= 60 || F(control, CONTROL_NW) >= 0.1f)
        return;
    int i = 0;
    while (i < count && last[i].quad != control)
        i++;
    if (i == count) {
        if (count == 256)
            return;
        last[count].quad = control;
        last[count++].nx = nx;
        return;
    }
    if (last[i].nx == nx)
        return;
    last[i].nx = nx;
    traced++;
    DWORD *stack = (DWORD *)&control;
    char line[400];
    int n = wsprintfA(line, "moving quad %08x nx=%d ny=%d nw=%d from", (DWORD)control, (int)(nx * 1000),
                      (int)(F(control, 0x78) * 1000), (int)(F(control, CONTROL_NW) * 1000));
    for (int k = 0, found = 0; k < 200 && found < 8; k++)
        if (stack[k] >= 0x401000 && stack[k] < 0x6F8000) {
            n += wsprintfA(line + n, " %06x", stack[k]);
            found++;
        }
    op_log("%s", line);
}

static int backdrop_index(BYTE *control)
{
    for (int i = 0; i < backdrop_count; i++)
        if (backdrop_controls[i] == control)
            return i;
    return -1;
}

/* The quads placed while screen 24 opens are the band's (a new opening starts the list again);
 * one placed while another screen opens has had its memory reused. Returns 1 for a band quad to
 * map across the screen. */
static int note_backdrop(BYTE *control)
{
    static int opening;
    int i = backdrop_index(control);
    if (op_loading_screen == SCREEN_MENU_BG_EFFECTS) {
        if (!opening) {
            opening = 1;
            backdrop_count = 0;
            i = -1;
        }
        if (i < 0 && backdrop_count < (int)(sizeof backdrop_controls / sizeof *backdrop_controls)) {
            backdrop_controls[backdrop_count++] = control;
            if (op_config.log_screens)
                op_log("interface: band quad %08x (x %d, w %d thousandths) placed as screen 24 opens", (DWORD)control,
                       (int)(F(control, CONTROL_NX) * 1000), (int)(F(control, CONTROL_NW) * 1000));
        }
        return 1;
    }
    opening = 0;
    if (i >= 0 && op_loading_screen >= 0) {
        backdrop_controls[i] = backdrop_controls[--backdrop_count];
        return 0;
    }
    if (i < 0 || !op_is_menu_scene())
        return 0;
    static int logged;
    if (!logged && F(control, CONTROL_NW) > 0.0f) {
        logged = 1;
        op_log("interface: the main menu's band of mountains spans the screen (%d quads)", backdrop_count);
    }
    return 1;
}

void __cdecl op_place_control(BYTE *control)
{
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (op_config.log_screens)
        trace_moving_quad(control);
    if (!op_config.interface_4x3 || h <= 0 || w * 3 <= h * 4)
        return;
    float interface_width = (float)h * 4.0f / 3.0f;
    float offset = ((float)w - interface_width) * 0.5f;
    float nx = F(control, CONTROL_NX), nw = F(control, CONTROL_NW);
    int full_width = nx <= 0.001f && nx + nw >= 0.999f;
    int band = note_backdrop(control);
    int nearly_full_width = nx <= SPAN_SLACK && nx + nw >= 1.0f - SPAN_SLACK;
    int no_art = *(DWORD *)(control + CONTROL_ART_STATE) == 0;
    DWORD color = *(DWORD *)(control + CONTROL_COLOR);
    int black = (color & 0xF0F0F0) == 0;   /* red, green and blue each at most 0x0F */
    if ((full_width && no_art) || (nearly_full_width && black) || band) {
        /* A plain quad across the whole width, or a black one across nearly all of it (the
         * dimming behind in-game menus, black at 57-60%, with or without art): cover the whole
         * screen, as the game draws it. Nothing in a black quad can look stretched. And the
         * pieces of the main menu's band of mountains, to stay on the 3D scene behind them. */
        F(control, CONTROL_PX) = nx * (float)w;
        F(control, CONTROL_PW) = nw * (float)w;
        if (band) {
            /* The 3D scene keeps its horizontal field of view, so on a wide screen it is its 4:3
             * picture made bigger by w / (4:3 width) about the middle of its viewport, and the
             * band has to grow by as much up and down too, or the scene's volcanoes float above
             * its mountains. */
            float grow = (float)w / interface_width;
            float middle = *(float *)MENU_VIEW_HEIGHT * 0.5f;
            F(control, CONTROL_PY) = (middle + (F(control, CONTROL_NY) - middle) * grow) * (float)h;
            F(control, CONTROL_PH) = F(control, CONTROL_NH) * grow * (float)h;
        }
    } else {
        F(control, CONTROL_PX) = offset + nx * interface_width;
        F(control, CONTROL_PW) = nw * interface_width;
    }
}

/* Each screen's instance, by Screens table index, as OPEN_SCREEN saw it, and a count that goes
 * up each time the screen opens or is freed: each time its widgets are new or gone. */
static DWORD *screen_instances[0x60];
static unsigned screen_generations[0x60];
#define SCREEN_COUNT ((int)(sizeof screen_instances / sizeof *screen_instances))
#define SCREEN_VISIBLE 0x31   /* byte: the screen is shown */
#define SCREEN_MENU_LOADING_SCREEN 0x00

#define SCREEN_INDEX 0x1C     /* the Screens table index OPEN_SCREEN stored */

/* The game frees screens (starting a new game frees the console). SCREEN_DESTRUCT forgets a
 * freed screen; should that site be skipped, a remembered instance still counts only while its
 * memory is there and holds that screen. (A freed screen passes that test until its memory is
 * reused, and a new one can get the old one's address: see op_screen_generation.) */
static BYTE *live_screen(int screen)
{
    DWORD *instance = screen_instances[screen];
    MEMORY_BASIC_INFORMATION memory;
    if (!instance || !VirtualQuery(instance, &memory, sizeof memory) || memory.State != MEM_COMMIT ||
        (memory.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
        (BYTE *)instance + 0x40 > (BYTE *)memory.BaseAddress + memory.RegionSize)
        return NULL;
    if (instance[0] < 0x6F8000 || instance[0] >= 0x750000 || (int)instance[SCREEN_INDEX / 4] != screen)
        return NULL;
    return (BYTE *)instance;
}

BYTE *op_live_screen(int screen)
{
    return screen >= 0 && screen < SCREEN_COUNT ? live_screen(screen) : NULL;
}

unsigned op_screen_generation(int screen)
{
    return screen >= 0 && screen < SCREEN_COUNT ? screen_generations[screen] : 0;
}

/* SCREEN_DESTRUCT: the screen and its widgets are being freed. */
void __cdecl op_screen_freed(DWORD *instance)
{
    for (int screen = 0; screen < SCREEN_COUNT; screen++)
        if (screen_instances[screen] == instance) {
            screen_instances[screen] = NULL;
            screen_generations[screen]++;
            if (op_config.log_screens)
                op_log("screen %d freed: instance %08x", screen, (DWORD)instance);
        }
}

static int screen_visible(int screen)
{
    BYTE *instance = live_screen(screen);
    return instance && instance[SCREEN_VISIBLE];
}

/* The 3D view should widen: on the battlefield, while the in-game console is shown. Not in
 * the main menu's scene or in cutscenes, which were framed for 4:3. (The loading screen's
 * visible flag stays set behind the main menu, so it cannot tell the two apart.) */
int op_view_widens(void)
{
    return screen_visible(SCREEN_GAME_CONSOLE);
}

/* SCREEN_HIT_TEST (ecx = screen, normalized point x, y on the stack) checks the point against
 * hit rectangles made when the screen opened, which stay where the layout put them. For a
 * screen kept at an edge, the point moves back by the same shift its widgets moved by; for the
 * console and the tooltips, by the HudScale their widgets were scaled by. */
void __cdecl op_hit_point(DWORD *instance, float *x)
{
    for (int screen = 0; screen < SCREEN_COUNT; screen++)
        if (screen_instances[screen] == instance && (int)instance[SCREEN_INDEX / 4] == screen) {
            int side = screen_side(screen);
            if (side == 1 || side == -1)
                *x -= (float)side * spare_half();
            if (is_hud_screen(screen) && hud_scale < 1.0f) {
                float *y = x + 1;
                if (screen == SCREEN_GAME_CONSOLE && *y < HUD_TOP)
                    return;   /* the texts at the top right, not scaled */
                float layout_x = 0.5f + (*x - 0.5f) / hud_scale, layout_y = 1.0f + (*y - 1.0f) / hud_scale;
                if (screen == SCREEN_GAME_CONSOLE && layout_y < HUD_TOP)
                    layout_x = layout_y = -10.0f;   /* above the panel: nothing of the console */
                *x = layout_x;
                *y = layout_y;
            }
            return;
        }
}

void __cdecl op_note_screen(int screen, DWORD *instance)
{
    for (int other = 0; other < SCREEN_COUNT; other++)   /* a freed screen's memory, reused */
        if (other != screen && screen_instances[other] == instance) {
            screen_instances[other] = NULL;
            screen_generations[other]++;
        }
    /* Opening first frees the widgets of the screen's last opening (0x5C8BF5). */
    if (screen >= 0 && screen < SCREEN_COUNT) {
        screen_instances[screen] = instance;
        screen_generations[screen]++;
    }
    /* The widgets of the screen's last opening are gone. */
    if (screen_side(screen))
        for (int i = edge_widget_count - 1; i >= 0; i--)
            if (edge_widgets[i].screen == screen)
                edge_widgets[i] = edge_widgets[--edge_widget_count];
    if (is_hud_screen(screen))
        for (int i = hud_count - 1; i >= 0; i--)
            if (hud_widgets[i].screen == screen)
                hud_widgets[i] = hud_widgets[--hud_count];
    if (op_config.log_screens) {
        DWORD *vtable = (DWORD *)instance[0];
        op_log("screen %d opening: instance %08x vtable %08x +4c=%06x +74=%06x +13c=%06x", screen,
               (DWORD)instance, (DWORD)vtable, vtable[0x4C / 4], vtable[0x74 / 4], vtable[0x13C / 4]);
    }
}

DWORD op_open_screen_resume = OPEN_SCREEN_RESUME, op_widget_construct_resume = WIDGET_CONSTRUCT_RESUME,
      op_screen_destruct_resume = SCREEN_DESTRUCT_RESUME;
extern void op_open_screen_stub(void), op_screen_destruct_stub(void), op_widget_construct_stub(void),
    op_widget_track_stub(void),
    op_widget_size_stub(void), op_model_rect_stub(void), op_hit_test_stub(void);
DWORD op_hit_test_resume = SCREEN_HIT_TEST_RESUME;
DWORD op_widget_track = WIDGET_TRACK, op_track_return, op_widget_size = WIDGET_SIZE, op_size_return,
      op_model_rect_fn = MODEL_RECT, op_model_return, op_text_layout_resume = TEXT_LAYOUT_RESUME;
float *op_track_rect, *op_size_width, *op_size_height;
extern void op_text_layout_stub(void);
extern void op_layout_size_stub(void), op_mouse_size_stub(void), op_control_quad_stub(void),
    op_glyph_stub(void), op_text_box_left_stub(void), op_text_box_right_stub(void),
    op_pointer_arg_c_stub(void), op_pointer_arg_10_stub(void), op_pointer_field_stub(void),
    op_pointer_icon_stub(void), op_screen_size_ui_stub(void), op_speaker_x_stub(void),
    op_quad_remap_stub(void), op_line_remap_stub(void), op_frame_remap_stub(void),
    op_cooldown_remap_stub(void);
DWORD op_get_screen_size = GET_SCREEN_SIZE, op_unlock_vertices = UNLOCK_VERTICES;

/* frame = 0x4BBBD1's ebp, just before it unlocks the cooldown sweeps' vertices. */
void __cdecl op_cooldown_vertices(BYTE *frame)
{
    /* With no sweep the game skips straight to the unlock and leaves the count unset. */
    BYTE *owner = *(BYTE **)(frame + COOLDOWN_OWNER);
    BYTE *first = owner ? *(BYTE **)(owner + COOLDOWN_LIST) : NULL;
    if (!first || !*(void **)(first + 8))
        return;
    BYTE *buffer = *(BYTE **)(frame - COOLDOWN_BUFFER);
    float *vertex = *(float **)(frame - COOLDOWN_VERTICES);
    int count = *(int *)(frame - COOLDOWN_COUNT);
    if (!buffer || *(DWORD *)(buffer + 8) != COOLDOWN_STRIDE * 4)
        return;
    int capacity = (int)*(DWORD *)(buffer + 0xC);
    if (count > capacity)
        count = capacity;
    int w = 0, h = 0, *pw = &w, *ph = &h;
    __asm__ volatile("call *%[fn]" : "+c"(pw), "+d"(ph) : [fn] "m"(op_get_screen_size) : "eax", "memory", "cc");
    if (!vertex || count <= 0 || h <= 0 || w * 3 <= h * 4)
        return;
    int interface_width = (h * 4 + 1) / 3;
    float scale = (float)interface_width / (float)w, offset = (float)((w - interface_width) / 2);
    /* The game puts each x half a pixel left of a whole pixel; keep it so. */
    for (int i = 0; i < count; i++, vertex += COOLDOWN_STRIDE)
        vertex[0] = offset + (vertex[0] + 0.5f) * scale - 0.5f;
}

/* x = offset + x * scale, for a float at the given memory operand. */
#define REMAP_X(mem) \
    "    fld dword ptr " mem "\n" \
    "    fmul dword ptr [_op_interface_scale]\n" \
    "    fadd dword ptr [_op_interface_offset_f]\n" \
    "    fstp dword ptr " mem "\n"
/* GET_RENDER_SIZE narrowed to the interface, then the pixel x at mem moved left. */
#define POINTER_STUB(name, mem) \
    ".globl _" name "\n" \
    "_" name ":\n" \
    "    push eax\n" \
    "    push ecx\n" \
    "    call dword ptr [_op_get_render_size]\n" \
    "    call _op_interface_size\n" \
    "    add esp, 8\n" \
    "    mov eax, dword ptr [_op_interface_offset]\n" \
    "    sub dword ptr " mem ", eax\n" \
    "    ret\n"

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    POINTER_STUB("op_pointer_arg_c_stub", "[ebp+0xC]")
    POINTER_STUB("op_pointer_arg_10_stub", "[ebp+0x10]")
    POINTER_STUB("op_pointer_icon_stub", "[ebp-4]")
    /* Replaces "mov [ebp-0x2C],eax; fld [ebp-0xC]" in 0x555CE1: the head's viewport x. */
    ".globl _op_speaker_x_stub\n"
    "_op_speaker_x_stub:\n"
    "    add eax, dword ptr [_op_interface_offset]\n"
    "    mov dword ptr [ebp-0x2C], eax\n"
    "    fld dword ptr [ebp-0xC]\n"
    "    ret\n"
    /* GET_SCREEN_SIZE narrowed to the interface. */
    ".globl _op_screen_size_ui_stub\n"
    "_op_screen_size_ui_stub:\n"
    "    push ecx\n"
    "    push edx\n"
    "    call dword ptr [_op_get_screen_size]\n"
    "    pop edx\n"
    "    pop ecx\n"
    "    push edx\n"
    "    push ecx\n"
    "    call _op_interface_size\n"
    "    add esp, 8\n"
    "    ret\n"
    /* Replaces "fild [esi+8]; mov eax,[ebp-4]" in 0x46C6ED. */
    ".globl _op_pointer_field_stub\n"
    "_op_pointer_field_stub:\n"
    "    fild dword ptr [esi+8]\n"
    "    fisub dword ptr [_op_interface_offset]\n"
    "    mov eax, dword ptr [ebp-4]\n"
    "    ret\n"
    ".globl _op_quad_remap_stub\n"
    "_op_quad_remap_stub:\n"
    REMAP_X("[esp+4]")
    "    fld dword ptr [esp+12]\n"
    "    fmul dword ptr [_op_interface_scale]\n"
    "    fstp dword ptr [esp+12]\n"
    "    jmp dword ptr [_op_set_quad]\n"
    ".globl _op_line_remap_stub\n"
    "_op_line_remap_stub:\n"
    REMAP_X("[esp+4]")
    REMAP_X("[esp+12]")
    "    jmp dword ptr [_op_set_line]\n"
    ".globl _op_frame_remap_stub\n"
    "_op_frame_remap_stub:\n"
    REMAP_X("[edi]")
    REMAP_X("[edi+0x14]")
    REMAP_X("[edi+0x28]")
    REMAP_X("[edi+0x3C]")
    "    jmp dword ptr [_op_lock_vertices]\n"
    /* Replaces "call UNLOCK_VERTICES" in 0x4BBBD1 (esi = buffer): the sweeps' x first. */
    ".globl _op_cooldown_remap_stub\n"
    "_op_cooldown_remap_stub:\n"
    "    pushad\n"
    "    push ebp\n"
    "    call _op_cooldown_vertices\n"
    "    add esp, 4\n"
    "    popad\n"
    "    jmp dword ptr [_op_unlock_vertices]\n"
    ".att_syntax prefix\n");

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* GET_RENDER_SIZE, then narrow the width to the interface's. */
    ".globl _op_layout_size_stub\n"
    "_op_layout_size_stub:\n"
    "    push eax\n"
    "    push ecx\n"
    "    call dword ptr [_op_get_render_size]\n"
    "    call _op_interface_size\n"
    "    add esp, 8\n"
    "    ret\n"
    /* The same inside a mouse handler, which also moves its pixel x (at [ebp+8]) left. */
    ".globl _op_mouse_size_stub\n"
    "_op_mouse_size_stub:\n"
    "    push eax\n"
    "    push ecx\n"
    "    call dword ptr [_op_get_render_size]\n"
    "    call _op_interface_size\n"
    "    add esp, 8\n"
    "    mov eax, dword ptr [_op_interface_offset]\n"
    "    sub dword ptr [ebp+8], eax\n"
    "    ret\n"
    /* OPEN_SCREEN with op_loading_screen set to its index for the duration (nesting kept). */
    ".globl _op_open_screen_stub\n"
    "_op_open_screen_stub:\n"
    "    push dword ptr [_op_loading_screen]\n"
    "    mov eax, dword ptr [esp+8]\n"
    "    mov dword ptr [_op_loading_screen], eax\n"
    "    push ecx\n"
    "    push ecx\n"
    "    push eax\n"
    "    call _op_note_screen\n"
    "    pop eax\n"
    "    pop ecx\n"
    "    pop ecx\n"
    "    push eax\n"
    "    call 1f\n"                                  /* thiscall, pops its argument */
    "    push eax\n"
    "    push dword ptr [_op_loading_screen]\n"
    "    call _op_screen_loaded\n"
    "    add esp, 4\n"
    "    pop eax\n"
    "    pop dword ptr [_op_loading_screen]\n"
    "    ret 4\n"
    "1:  push esi\n"                                  /* the replaced instructions */
    "    push edi\n"
    "    mov edi, dword ptr [esp+0xC]\n"
    "    jmp dword ptr [_op_open_screen_resume]\n"
    /* SCREEN_DESTRUCT (ecx = screen): the screen forgotten, then the game's destructor. */
    ".globl _op_screen_destruct_stub\n"
    "_op_screen_destruct_stub:\n"
    "    pushad\n"
    "    push ecx\n"
    "    call _op_screen_freed\n"
    "    add esp, 4\n"
    "    popad\n"
    "    push esi\n"                                  /* the replaced instructions */
    "    push edi\n"
    "    mov edi, ecx\n"
    "    lea eax, [edi+0x2C0]\n"
    "    jmp dword ptr [_op_screen_destruct_resume]\n"
    /* WIDGET_TRACK, then the edge shift. eax = &rect at the call site; not reentrant, which is
     * fine: it runs on the game's thread and does not call back into widget updates. */
    ".globl _op_widget_track_stub\n"
    "_op_widget_track_stub:\n"
    "    pop dword ptr [_op_track_return]\n"
    "    mov dword ptr [_op_track_rect], eax\n"
    "    call dword ptr [_op_widget_track]\n"
    "    push eax\n"
    "    push dword ptr [_op_track_rect]\n"
    "    push ebx\n"
    "    call _op_widget_tracked\n"
    "    add esp, 8\n"
    "    pop eax\n"
    "    jmp dword ptr [_op_track_return]\n"
    /* SCREEN_HIT_TEST: adjust the point's x (at [esp+4]) for edge screens, then go on. */
    ".globl _op_hit_test_stub\n"
    "_op_hit_test_stub:\n"
    "    pushad\n"
    "    lea eax, [esp+36]\n"                          /* x, past the 8 saved registers and the return */
    "    push eax\n"
    "    push ecx\n"
    "    call _op_hit_point\n"
    "    add esp, 8\n"
    "    popad\n"
    "    push ebp\n"                                   /* the replaced instructions */
    "    mov ebp, esp\n"
    "    push ecx\n"
    "    push ecx\n"
    "    jmp dword ptr [_op_hit_test_resume]\n"
    /* WIDGET_SIZE, then the size of spanning and scaled widgets. edi = &width, esi = &height. */
    ".globl _op_widget_size_stub\n"
    "_op_widget_size_stub:\n"
    "    pop dword ptr [_op_size_return]\n"
    "    mov dword ptr [_op_size_width], edi\n"
    "    mov dword ptr [_op_size_height], esi\n"
    "    call dword ptr [_op_widget_size]\n"
    "    push eax\n"
    "    push dword ptr [_op_size_height]\n"
    "    push dword ptr [_op_size_width]\n"
    "    push ebx\n"
    "    call _op_widget_sized\n"
    "    add esp, 12\n"
    "    pop eax\n"
    "    jmp dword ptr [_op_size_return]\n"
    /* TEXT_LAYOUT (thiscall, no arguments) between op_text_layout_begin and _end. */
    ".globl _op_text_layout_stub\n"
    "_op_text_layout_stub:\n"
    "    push ecx\n"
    "    push ecx\n"
    "    call _op_text_layout_begin\n"
    "    add esp, 4\n"
    "    mov ecx, dword ptr [esp]\n"
    "    call 2f\n"
    "    push eax\n"
    "    call _op_text_layout_end\n"
    "    pop eax\n"
    "    add esp, 4\n"
    "    ret\n"
    "2:  push ebp\n"                                  /* the replaced instructions */
    "    lea ebp, [esp-0x78]\n"
    "    sub esp, 0x130\n"
    "    jmp dword ptr [_op_text_layout_resume]\n"
    /* MODEL_RECT (eax = model, esi = &rect), then the remap. */
    ".globl _op_model_rect_stub\n"
    "_op_model_rect_stub:\n"
    "    pop dword ptr [_op_model_return]\n"
    "    push eax\n"
    "    call dword ptr [_op_model_rect_fn]\n"
    "    pop eax\n"
    "    pushad\n"
    "    push esi\n"
    "    push eax\n"
    "    call _op_model_rect\n"
    "    add esp, 8\n"
    "    popad\n"
    "    jmp dword ptr [_op_model_return]\n"
    /* WIDGET_CONSTRUCT: note the widget (esi), then run the replaced instructions. */
    ".globl _op_widget_construct_stub\n"
    "_op_widget_construct_stub:\n"
    "    pushad\n"
    "    push esi\n"
    "    call _op_widget_constructed\n"
    "    add esp, 4\n"
    "    popad\n"
    "    push 8\n"
    "    pop edx\n"
    "    push edx\n"
    "    lea eax, [esi+0x14]\n"
    "    jmp dword ptr [_op_widget_construct_resume]\n"
    /* Place the control (eax), then build its vertices. */
    ".globl _op_control_quad_stub\n"
    "_op_control_quad_stub:\n"
    "    push eax\n"
    "    call _op_place_control\n"
    "    pop eax\n"
    "    jmp dword ptr [_op_build_quad]\n"
    /* Move a glyph right, then place it. */
    ".globl _op_glyph_stub\n"
    "_op_glyph_stub:\n"
    "    fld dword ptr [esp+4]\n"
    "    fadd dword ptr [_op_interface_offset_f]\n"
    "    fstp dword ptr [esp+4]\n"
    "    jmp dword ptr [_op_glyph_position]\n"
    /* Text box edges, called from inside 0x5D183F: st(1) = interface width, ebp = its frame. */
    ".globl _op_text_box_left_stub\n"
    "_op_text_box_left_stub:\n"
    "    fld st(1)\n"
    "    fmul dword ptr [esi+0x48]\n"
    "    fadd dword ptr [_op_interface_offset_f]\n"
    "    fstp dword ptr [ebp-0x68]\n"
    "    ret\n"
    ".globl _op_text_box_right_stub\n"
    "_op_text_box_right_stub:\n"
    "    fld st(1)\n"
    "    fmul dword ptr [esi+0x50]\n"
    "    fadd dword ptr [_op_interface_offset_f]\n"
    "    fstp dword ptr [ebp-0x60]\n"
    "    ret\n"
    ".att_syntax prefix\n");

/* Replaces an 8-byte instruction run with a call to stub and three NOPs. */
static int patch_run_with_call(DWORD addr, const BYTE expect[8], const void *stub, const char *what)
{
    BYTE code[8] = {0xE8, 0, 0, 0, 0, 0x90, 0x90, 0x90};
    *(DWORD *)(code + 1) = (DWORD)stub - (addr + 5);
    return op_patch_bytes(addr, expect, code, 8, what);
}

/* The same for a 6-byte run. */
static int patch_run_with_call6(DWORD addr, const BYTE expect[6], const void *stub, const char *what)
{
    BYTE code[6] = {0xE8, 0, 0, 0, 0, 0x90};
    *(DWORD *)(code + 1) = (DWORD)stub - (addr + 5);
    return op_patch_bytes(addr, expect, code, 6, what);
}

/* Points the float an instruction "op dword ptr [from]" (two opcode bytes, 6 in all) reads at to. */
static int patch_float_operand(DWORD addr, BYTE op0, BYTE op1, DWORD from, const float *to, const char *what)
{
    BYTE expect[6] = {op0, op1}, code[6] = {op0, op1};
    *(DWORD *)(expect + 2) = from;
    *(DWORD *)(code + 2) = (DWORD)to;
    return op_patch_bytes(addr, expect, code, 6, what);
}

static int screens_tracked;

int op_screens_tracked(void)
{
    return screens_tracked;
}

/* The screen opening and freeing hooks, both or neither: opening alone would remember screens
 * that the patch never hears are freed, and the key letters would write to a freed console. So
 * both sites are checked first, and the freeing is hooked first: alone, it forgets nothing. */
static int track_screens(void)
{
    if (!op_code_is(OPEN_SCREEN, open_screen_code, sizeof open_screen_code) ||
        !op_code_is(SCREEN_DESTRUCT, screen_destruct_code, sizeof screen_destruct_code)) {
        op_log("  skipped the screen opening and freeing hooks at %08x, %08x: the code there is not "
               "the expected one", OPEN_SCREEN, SCREEN_DESTRUCT);
        return 0;
    }
    screens_tracked = op_patch_jump(SCREEN_DESTRUCT, screen_destruct_code, sizeof screen_destruct_code,
                                    op_screen_destruct_stub, "screen freeing") &&
                      op_patch_jump(OPEN_SCREEN, open_screen_code, sizeof open_screen_code,
                                    op_open_screen_stub, "screen opening");
    if (!screens_tracked)
        op_log("  screens are not tracked: no key letters on the buttons, no wider view");
    return screens_tracked;
}

void op_interface_install(void)
{
    if (!op_config.interface_4x3) {
        /* The key letters and Hor+ (op_view_widens) still need each screen's instance, and to
         * know when it is freed. */
        if (op_config.keys_on_buttons || op_config.widen_view)
            track_screens();
        op_log("interface: stretched to the screen (Keep4x3=0)");
        return;
    }
    int patched = 0, total = 0;
    for (unsigned i = 0; i < sizeof quad_sites / sizeof *quad_sites; i++, total++)
        patched += op_patch_call(quad_sites[i], BUILD_QUAD, op_control_quad_stub, "control placement");
    patched += 2 * track_screens();
    patched += op_patch_jump(WIDGET_CONSTRUCT, widget_construct_code, sizeof widget_construct_code,
                             op_widget_construct_stub, "widget creation");
    patched += op_patch_call(WIDGET_TRACK_SITE, WIDGET_TRACK, op_widget_track_stub, "widget position");
    patched += op_patch_call(WIDGET_SIZE_SITE, WIDGET_SIZE, op_widget_size_stub, "widget size");
    patched += op_patch_call(MODEL_RECT_SITE, MODEL_RECT, op_model_rect_stub, "3D model viewport");
    patched += op_patch_jump(SCREEN_HIT_TEST, screen_hit_test_code, sizeof screen_hit_test_code,
                             op_hit_test_stub, "screen hit test");
    total += 5;
    total += 2;
    for (unsigned i = 0; i < sizeof text_layout_sites / sizeof *text_layout_sites; i++, total++)
        patched += op_patch_call(text_layout_sites[i], GET_RENDER_SIZE, op_layout_size_stub, "text layout");
    for (unsigned i = 0; i < sizeof glyph_sites / sizeof *glyph_sites; i++, total++)
        patched += op_patch_call(glyph_sites[i], GLYPH_POSITION, op_glyph_stub, "glyph position");
    patched += op_patch_call(TEXT_BOX_SIZE, GET_RENDER_SIZE, op_layout_size_stub, "text box");
    patched += patch_run_with_call(TEXT_BOX_LEFT, text_box_left_code, op_text_box_left_stub, "text box left");
    patched += patch_run_with_call(TEXT_BOX_RIGHT, text_box_right_code, op_text_box_right_stub, "text box right");
    total += 3;
    for (unsigned i = 0; i < sizeof mouse_sites / sizeof *mouse_sites; i++, total++)
        patched += op_patch_call(mouse_sites[i], GET_RENDER_SIZE, op_mouse_size_stub, "mouse handler");

    patched += op_patch_call(POINTER_AT_ARG_C, GET_RENDER_SIZE, op_pointer_arg_c_stub, "pointer over HUD");
    patched += op_patch_call(POINTER_AT_ARG_10, GET_RENDER_SIZE, op_pointer_arg_10_stub, "pointer position");
    patched += op_patch_call(POINTER_FIELD, GET_RENDER_SIZE, op_layout_size_stub, "pointer state size");
    patched += patch_run_with_call6(POINTER_FIELD_LOAD, pointer_field_code, op_pointer_field_stub, "pointer state x");
    patched += op_patch_call(POINTER_ICON, GET_RENDER_SIZE, op_pointer_icon_stub, "pointer icon");
    patched += op_patch_call(POINTER_CURSOR, GET_RENDER_SIZE, op_pointer_arg_c_stub, "mouse cursor");
    patched += op_patch_call(MESSAGES_PIXEL, GET_SCREEN_SIZE, op_screen_size_ui_stub, "messages pixel size");
    patched += op_patch_call(SPEAKER_SIZE, GET_SCREEN_SIZE, op_screen_size_ui_stub, "speaker head size");
    patched += patch_run_with_call6(SPEAKER_X, speaker_x_code, op_speaker_x_stub, "speaker head x");
    total += 2;
    total += 7;

    for (unsigned i = 0; i < sizeof minimap_quad_sites / sizeof *minimap_quad_sites; i++, total++)
        patched += op_patch_call(minimap_quad_sites[i], SET_QUAD, op_quad_remap_stub, "minimap marker");
    patched += op_patch_call(MINIMAP_LINE_SITE, SET_LINE, op_line_remap_stub, "minimap line");
    patched += op_patch_call(MINIMAP_FRAME_SITE, LOCK_VERTICES, op_frame_remap_stub, "minimap camera frame");
    patched += op_patch_call(COOLDOWN_UNLOCK_SITE, UNLOCK_VERTICES, op_cooldown_remap_stub, "ability cooldowns");
    total += 3;
    set_hud_scale(op_config.hud_scale);
    patched += op_patch_jump(TEXT_LAYOUT, text_layout_code, sizeof text_layout_code, op_text_layout_stub,
                             "text layout size");
    total++;
    for (unsigned i = 0; i < sizeof tooltip_bottom_sites / sizeof *tooltip_bottom_sites; i++, total++)
        patched += patch_float_operand(tooltip_bottom_sites[i], 0xD9, 0x05, TOOLTIP_BOTTOM, &tooltip_bottom,
                                       "tooltip bottom");
    for (unsigned i = 0; i < sizeof tooltip_min_sites / sizeof *tooltip_min_sites; i++, total++)
        patched += patch_float_operand(tooltip_min_sites[i], 0xD9, 0x05, TOOLTIP_MIN, &tooltip_min,
                                       "tooltip least height");
    for (unsigned i = 0; i < sizeof tooltip_margin_sites / sizeof *tooltip_margin_sites; i++, total++)
        patched += patch_float_operand(tooltip_margin_sites[i], 0xD8, 0x05, TOOLTIP_MARGIN, &tooltip_margin,
                                       "tooltip margin");
    op_log("interface: 4:3, %d of %d sites patched", patched, total);
    if (hud_scale < 1.0f || op_config.live_hud_scale)
        op_log("interface: the console and the tooltips at %d%%%s", (int)(hud_scale * 100.0f + 0.5f),
               op_config.live_hud_scale ? " (LiveHudScale)" : "");
}
