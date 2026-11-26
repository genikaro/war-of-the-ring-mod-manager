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
 * Two exceptions: plain-color controls covering the whole screen (the dimming behind in-game
 * menus) still cover it, and the hero portraits and the messages panel keep to the screen's
 * edges, as they do at 4:3.
 */
#include "one_patch.h"

#define GET_RENDER_SIZE 0x5A6453   /* ecx = &width, eax = &height */
#define BUILD_QUAD      0x5DD183   /* eax = control: writes its 4 screen vertices from +0x84..+0x94 */

/* The five control layout functions (0x5DCBC4 recompute, 0x5DCC34 set position, 0x5DCCAE set
 * size, 0x5DCD12 set width, 0x5DCD50 set height) end by calling BUILD_QUAD; just before it,
 * op_place_control redoes the pixel x and width from the normalized rectangle. */
static const DWORD quad_sites[] = { 0x5DCC2D, 0x5DCC8C, 0x5DCD09, 0x5DCD47, 0x5DCD88 };
#define CONTROL_NX 0x74
#define CONTROL_NW 0x7C
#define CONTROL_PX 0x84
#define CONTROL_PW 0x90
#define CONTROL_ART_STATE 0x9C   /* the control's art, 0 when it has none */
#define CONTROL_COLOR     0xF4   /* ARGB, copied into the vertices */

/* OPEN_SCREEN (ecx = screen, Screens table index on the stack) loads the screen's layout and
 * creates its widgets before it returns. */
#define OPEN_SCREEN        0x5C8D2F
#define OPEN_SCREEN_RESUME 0x5C8D35   /* after push esi; push edi; mov edi,[esp+0xC] */
static const BYTE open_screen_code[6] = {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C};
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

/* Screens whose controls belong at a screen edge rather than in the 4:3 area. */
static int screen_side(int screen)
{
    switch (screen) {
    case 0x0C: return 1;    /* SCREEN_GAME_CONSOLE_HERO_PORTRAITS: right edge */
    case 0x3C: return -1;   /* SCREEN_GAME_CONSOLE_MESSAGES: left edge */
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
 * Every widget passes WIDGET_CONSTRUCT, so a pointer reused by another widget is dropped. */
static struct { BYTE *widget; int side; } edge_widgets[512];
static int edge_widget_count;

static int widget_side(BYTE *widget)
{
    for (int i = 0; i < edge_widget_count; i++)
        if (edge_widgets[i].widget == widget)
            return edge_widgets[i].side;
    return 0;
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
        edge_widgets[edge_widget_count].side = side;
        edge_widget_count++;
    }
}

void __cdecl op_screen_loaded(int screen)
{
    int side = screen_side(screen);
    if (side && op_config.interface_4x3)
        op_log("interface: screen %d kept at the %s edge (%d widgets so far)", screen,
               side > 0 ? "right" : "left", edge_widget_count);
}

/* A widget's position is re-read from its layout's animation track (WIDGET_TRACK, into a
 * rectangle x, y, z, scale) every time it updates. For widgets of an edge screen, x moves by
 * half the spare width, so the widget keeps its distance from the screen's edge instead of
 * from the 4:3 area's; its quads, texts and hit test all follow. */
void __cdecl op_widget_tracked(BYTE *widget, float *rect)
{
    int side = widget_side(widget);
    if (!side || !op_config.interface_4x3)
        return;
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (h <= 0 || w * 3 <= h * 4)
        return;
    float interface_width = (float)h * 4.0f / 3.0f;
    rect[0] += (float)side * ((float)w - interface_width) * 0.5f / interface_width;
}

void __cdecl op_place_control(BYTE *control)
{
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (!op_config.interface_4x3 || h <= 0 || w * 3 <= h * 4)
        return;
    float interface_width = (float)h * 4.0f / 3.0f;
    float offset = ((float)w - interface_width) * 0.5f;
    float nx = F(control, CONTROL_NX), nw = F(control, CONTROL_NW);
    int full_width = nx <= 0.001f && nx + nw >= 0.999f;
    int no_art = *(DWORD *)(control + CONTROL_ART_STATE) == 0;
    if (full_width && no_art) {
        /* A plain color across the whole screen (the dimming behind in-game menus): cover
         * the whole screen, as the game draws it. */
        F(control, CONTROL_PX) = nx * (float)w;
        F(control, CONTROL_PW) = nw * (float)w;
    } else {
        F(control, CONTROL_PX) = offset + nx * interface_width;
        F(control, CONTROL_PW) = nw * interface_width;
    }
}

void __cdecl op_note_screen(int screen)
{
    if (op_config.log_screens)
        op_log("screen %d opening", screen);
}

DWORD op_open_screen_resume = OPEN_SCREEN_RESUME, op_widget_construct_resume = WIDGET_CONSTRUCT_RESUME;
extern void op_open_screen_stub(void), op_widget_construct_stub(void), op_widget_track_stub(void);
DWORD op_widget_track = WIDGET_TRACK, op_track_return;
float *op_track_rect;
extern void op_layout_size_stub(void), op_mouse_size_stub(void), op_control_quad_stub(void),
    op_glyph_stub(void), op_text_box_left_stub(void), op_text_box_right_stub(void),
    op_pointer_arg_c_stub(void), op_pointer_arg_10_stub(void), op_pointer_field_stub(void),
    op_pointer_icon_stub(void), op_screen_size_ui_stub(void),
    op_quad_remap_stub(void), op_line_remap_stub(void), op_frame_remap_stub(void);
DWORD op_get_screen_size = GET_SCREEN_SIZE;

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
    "    push eax\n"
    "    call _op_note_screen\n"
    "    pop eax\n"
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

void op_interface_install(void)
{
    if (!op_config.interface_4x3) {
        op_log("interface: stretched to the screen (Keep4x3=0)");
        return;
    }
    int patched = 0, total = 0;
    for (unsigned i = 0; i < sizeof quad_sites / sizeof *quad_sites; i++, total++)
        patched += op_patch_call(quad_sites[i], BUILD_QUAD, op_control_quad_stub, "control placement");
    patched += op_patch_jump(OPEN_SCREEN, open_screen_code, sizeof open_screen_code, op_open_screen_stub,
                             "screen opening");
    patched += op_patch_jump(WIDGET_CONSTRUCT, widget_construct_code, sizeof widget_construct_code,
                             op_widget_construct_stub, "widget creation");
    patched += op_patch_call(WIDGET_TRACK_SITE, WIDGET_TRACK, op_widget_track_stub, "widget position");
    total++;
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
    total += 7;

    for (unsigned i = 0; i < sizeof minimap_quad_sites / sizeof *minimap_quad_sites; i++, total++)
        patched += op_patch_call(minimap_quad_sites[i], SET_QUAD, op_quad_remap_stub, "minimap marker");
    patched += op_patch_call(MINIMAP_LINE_SITE, SET_LINE, op_line_remap_stub, "minimap line");
    patched += op_patch_call(MINIMAP_FRAME_SITE, LOCK_VERTICES, op_frame_remap_stub, "minimap camera frame");
    total += 2;
    op_log("interface: 4:3, %d of %d sites patched", patched, total);
}
