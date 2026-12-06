/*
 * The window's layout and painting. Coordinates are logical pixels of a 920 x 620 window at
 * 96 DPI, scaled with S() to the monitor's DPI. A sidebar on the left holds the title, the game,
 * the mods with a tick box each, and Play; right of it is a page: the game's, or the mod picked
 * in the sidebar, with what it does and its settings. ui_layout() lists the clickable items of
 * the current screen (the folder chooser or the key editor may be over it, and an open dropdown
 * list over everything) and ui_paint() draws from the same geometry, so what is drawn is what can
 * be clicked. A mod's page is laid out by the height of its text, in device pixels, and scrolls.
 *
 * Fonts: Palatino Linotype for titles and names, Segoe UI for text, Marlett for the check
 * mark, the arrows and the window buttons (as glyphs they are drawn smooth, like text).
 */
#include "launcher.h"

#define LW 920
#define LH 620

/* The sidebar, left of SB: the title, the game, the mods and Play. */
#define SB 268
#define NAV_ROW 48
#define LIST_TOP 190
#define LIST_BOTTOM 440
#define PLAY_TOP 548

/* The page, from PX0 to PX1. A mod's page scrolls below its header. */
#define PX0 (SB + 36)
#define PX1 (LW - 44)
#define PAGE_TOP 134
#define PAGE_BOTTOM (LH - 12)

/* The key editor: a panel over the window below the caption buttons. */
#define HK_L 110
#define HK_R (LW - 110)
#define HK_TOP 48
#define HK_BOTTOM (LH - 14)
#define HK_LIST_TOP (HK_TOP + 92)
#define HK_LIST_BOTTOM (HK_BOTTOM - 124)
#define HK_ROW 26
#define HK_HEAD 30
#define HK_KEY_LEFT (HK_R - 252)
#define HK_KEY_RIGHT (HK_R - 112)

/* The folder chooser: a box in the middle. */
#define CH_L ((LW - 580) / 2)
#define CH_R (LW - CH_L)

/* A dropdown's open list: rows of this height, DROP_ROWS of them at most. */
#define DROP_ROW 28

#define HEX(h) RGB(((h) >> 16) & 0xFF, ((h) >> 8) & 0xFF, (h) & 0xFF)
#define C_BG HEX(0x0B0E12)
#define C_BG_TOP HEX(0x1A2029)
#define C_SIDE_TOP HEX(0x13181F)
#define C_SIDE_BOTTOM HEX(0x0A0C10)
#define C_PANEL HEX(0x10151B)
#define C_OVERLAY HEX(0x0E1318)
#define C_EDGE HEX(0x3A3326)
#define C_HOVER HEX(0x171E27)
#define C_SELECT HEX(0x1D2530)
#define C_GOLD HEX(0xD8B574)
#define C_GOLD_MID HEX(0x8A7448)
#define C_GOLD_DARK HEX(0x5A4A2E)
#define C_CREAM HEX(0xFFF3CB)
#define C_DIM HEX(0xB9AD90)
#define C_MUTED HEX(0x81786A)
#define C_GOOD HEX(0x9FD37A)
#define C_BAD HEX(0xFF8A6E)
#define C_WARN HEX(0xF0C75E)

#define ST_HOVER 1
#define ST_PRESSED 2
#define ST_FOCUS 4
#define ST_DISABLED 8

#define S(v) ui_scale(v)

static HFONT f_logo, f_subtitle, f_section, f_body, f_strong, f_small, f_page, f_nav, f_version, f_button,
    f_play, f_panel_title, f_glyph, f_check, f_status, f_arrow, f_bang, f_symbol;
static HDC measure_dc;

int ui_scale(int logical)
{
    return MulDiv(logical, app.dpi ? app.dpi : 96, 96);
}

void ui_window_size(int *width, int *height)
{
    *width = S(LW);
    *height = S(LH);
}

/* The title in the sidebar and the page's header, where they have nothing to click. */
int ui_drag_area(int x, int y)
{
    return y < S(x < S(SB) ? 104 : PAGE_TOP - 8);
}

static int px(void)
{
    return app.dpi >= 192 ? app.dpi / 96 : 1;
}

static RECT L(int left, int top, int right, int bottom)
{
    RECT r = {S(left), S(top), S(right), S(bottom)};
    return r;
}

static RECT inset(RECT r, int d)
{
    r.left += d;
    r.top += d;
    r.right -= d;
    r.bottom -= d;
    return r;
}

static RECT clip(RECT r, RECT to)
{
    if (r.left < to.left) r.left = to.left;
    if (r.top < to.top) r.top = to.top;
    if (r.right > to.right) r.right = to.right;
    if (r.bottom > to.bottom) r.bottom = to.bottom;
    if (r.right <= r.left || r.bottom <= r.top)
        r.left = r.top = r.right = r.bottom = 0;
    return r;
}

/* ---- Fonts -------------------------------------------------------------------------------- */

static HFONT font(const WCHAR *face, int size, int weight, int italic, int symbol)
{
    return CreateFontW(-S(size), 0, 0, 0, weight, italic, FALSE, FALSE,
                       symbol ? SYMBOL_CHARSET : DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

void ui_fonts(void)
{
    HFONT *all[] = {&f_logo, &f_subtitle, &f_section, &f_body, &f_strong, &f_small, &f_page, &f_nav, &f_version,
                    &f_button, &f_play, &f_panel_title, &f_glyph, &f_check, &f_status, &f_arrow, &f_bang, &f_symbol};
    for (unsigned i = 0; i < sizeof all / sizeof *all; i++)
        if (*all[i])
            DeleteObject(*all[i]);
    f_logo = font(L"Palatino Linotype", 19, FW_SEMIBOLD, 0, 0);
    f_subtitle = font(L"Palatino Linotype", 16, FW_NORMAL, 1, 0);
    f_section = font(L"Segoe UI", 12, FW_SEMIBOLD, 0, 0);
    f_body = font(L"Segoe UI", 15, FW_NORMAL, 0, 0);
    f_strong = font(L"Segoe UI", 15, FW_SEMIBOLD, 0, 0);
    f_small = font(L"Segoe UI", 13, FW_NORMAL, 0, 0);
    f_page = font(L"Palatino Linotype", 30, FW_SEMIBOLD, 0, 0);
    f_nav = font(L"Palatino Linotype", 17, FW_SEMIBOLD, 0, 0);
    f_version = font(L"Segoe UI", 12, FW_NORMAL, 0, 0);
    f_button = font(L"Segoe UI", 14, FW_SEMIBOLD, 0, 0);
    f_play = font(L"Palatino Linotype", 24, FW_BOLD, 0, 0);
    f_panel_title = font(L"Palatino Linotype", 22, FW_SEMIBOLD, 0, 0);
    f_glyph = font(L"Marlett", 11, FW_NORMAL, 0, 1);
    f_check = font(L"Marlett", 21, FW_NORMAL, 0, 1);
    f_status = font(L"Marlett", 30, FW_NORMAL, 0, 1);
    f_arrow = font(L"Marlett", 15, FW_NORMAL, 0, 1);
    f_bang = font(L"Palatino Linotype", 28, FW_BOLD, 0, 0);
    f_symbol = font(L"Segoe UI Symbol", 15, FW_NORMAL, 0, 0);
}

/* ---- Drawing primitives ------------------------------------------------------------------- */

static void fill(HDC dc, RECT r, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, GetStockObject(DC_BRUSH));
}

static void frame(HDC dc, RECT r, COLORREF color)
{
    int w = px();
    RECT top = {r.left, r.top, r.right, r.top + w}, bottom = {r.left, r.bottom - w, r.right, r.bottom};
    RECT left = {r.left, r.top, r.left + w, r.bottom}, right = {r.right - w, r.top, r.right, r.bottom};
    fill(dc, top, color);
    fill(dc, bottom, color);
    fill(dc, left, color);
    fill(dc, right, color);
}

static void hline(HDC dc, int left, int y, int right, COLORREF color)
{
    RECT r = {left, y, right, y + px()};
    fill(dc, r, color);
}

static COLORREF mix(COLORREF a, COLORREF b, int t, int n)
{
    return RGB((GetRValue(a) * (n - t) + GetRValue(b) * t) / n, (GetGValue(a) * (n - t) + GetGValue(b) * t) / n,
               (GetBValue(a) * (n - t) + GetBValue(b) * t) / n);
}

static void gradient(HDC dc, RECT r, COLORREF top, COLORREF bottom)
{
    int h = r.bottom - r.top;
    for (int y = 0; y < h; y++) {
        RECT line = {r.left, r.top + y, r.right, r.top + y + 1};
        fill(dc, line, mix(top, bottom, y, h > 1 ? h - 1 : 1));
    }
}

static void text(HDC dc, HFONT f, COLORREF color, const WCHAR *s, RECT r, UINT flags)
{
    SelectObject(dc, f);
    SetTextColor(dc, color);
    DrawTextW(dc, s, -1, &r, flags | DT_NOPREFIX);
}

static int text_width(HDC dc, HFONT f, const WCHAR *s)
{
    RECT r = {0, 0, 10000, 1000};
    SelectObject(dc, f);
    DrawTextW(dc, s, -1, &r, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    return r.right;
}

static void diamond(HDC dc, int x, int y, int r, COLORREF color)
{
    POINT p[4] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}};
    SetDCBrushColor(dc, color);
    SetDCPenColor(dc, color);
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    Polygon(dc, p, 4);
}

/* A panel with a double gold rule and diamonds in its corners. */
static void ornate(HDC dc, RECT r, COLORREF background)
{
    fill(dc, r, background);
    frame(dc, r, C_GOLD_MID);
    RECT in = inset(r, S(4));
    frame(dc, in, C_GOLD_DARK);
    diamond(dc, in.left, in.top, S(3), C_GOLD);
    diamond(dc, in.right - 1, in.top, S(3), C_GOLD);
    diamond(dc, in.left, in.bottom - 1, S(3), C_GOLD);
    diamond(dc, in.right - 1, in.bottom - 1, S(3), C_GOLD);
}

/* Everything darker, under an overlay: 3/8 of each channel. */
static void darken(DWORD *pixels, int count)
{
    for (int i = 0; i < count; i++) {
        DWORD c = pixels[i];
        pixels[i] = ((c >> 2) & 0x3F3F3F) + ((c >> 3) & 0x1F1F1F);
    }
}

static HDC measure(void)
{
    if (!measure_dc)
        measure_dc = CreateCompatibleDC(NULL);
    return measure_dc;
}

/* The height of wrapped text in that width, in device pixels; 0 for no text. */
static int text_height(HFONT f, const WCHAR *s, int width)
{
    if (!s[0])
        return 0;
    RECT r = {0, 0, width, 0};
    SelectObject(measure(), f);
    DrawTextW(measure(), s, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
    return r.bottom;
}

/* ---- Items and their state ---------------------------------------------------------------- */

static void add(int id, int param, RECT r, int flags)
{
    if (app.item_count < MAX_ITEMS) {
        Item *it = &app.items[app.item_count++];
        it->id = id;
        it->param = param;
        it->flags = flags;
        it->rect = r;
    }
}

static const Item *item(int id, int param)
{
    for (int i = 0; i < app.item_count; i++)
        if (app.items[i].id == id && app.items[i].param == param)
            return &app.items[i];
    return NULL;
}

static int state(const Item *it)
{
    if (!it)
        return 0;
    if (it->flags & ITEM_DISABLED)
        return ST_DISABLED;
    int s = 0, hovered = app.hover_id == it->id && app.hover_param == it->param;
    int pressed = app.press_id == it->id && app.press_param == it->param;
    if (hovered && (app.press_id == ID_NONE || pressed))
        s |= ST_HOVER;
    if (hovered && pressed)
        s |= ST_PRESSED;
    if (app.show_focus && app.focus_id == it->id && app.focus_param == it->param)
        s |= ST_FOCUS;
    return s;
}

/* The pointer is on one of these items with that param, and no other is held down. */
static int hot_on(int id_a, int id_b, int param)
{
    return app.hover_param == param && app.press_id == ID_NONE && (app.hover_id == id_a || app.hover_id == id_b);
}

static void focus_ring(HDC dc, RECT r, int s)
{
    if (s & ST_FOCUS)
        frame(dc, inset(r, -S(3)), C_DIM);
}

/* ---- Controls ----------------------------------------------------------------------------- */

/* Controls are drawn at the rect given, which on a scrolled page may be larger than the item's
 * own, clipped one; the item gives their state. */
static void button_at(HDC dc, const Item *it, RECT r, const WCHAR *label, int primary, HFONT f)
{
    if (!it)
        return;
    int s = state(it);
    COLORREF top, bottom, edge, ink;
    if (s & ST_DISABLED) {
        top = bottom = HEX(0x14171B);
        edge = HEX(0x33363B);
        ink = HEX(0x5A5D62);
    } else if (primary) {
        top = (s & ST_PRESSED) ? HEX(0x2A200C) : (s & ST_HOVER) ? HEX(0x735A24) : HEX(0x5A461D);
        bottom = (s & ST_PRESSED) ? HEX(0x3C2E12) : (s & ST_HOVER) ? HEX(0x403013) : HEX(0x2E230D);
        edge = (s & ST_HOVER) ? C_CREAM : C_GOLD;
        ink = C_CREAM;
    } else {
        top = (s & ST_PRESSED) ? HEX(0x0D1116) : (s & ST_HOVER) ? HEX(0x232C36) : HEX(0x1A222B);
        bottom = (s & ST_PRESSED) ? HEX(0x121820) : (s & ST_HOVER) ? HEX(0x161D25) : HEX(0x10161C);
        edge = (s & ST_HOVER) ? C_GOLD : C_GOLD_MID;
        ink = (s & ST_HOVER) ? C_CREAM : C_GOLD;
    }
    gradient(dc, r, top, bottom);
    frame(dc, r, edge);
    if (primary && !(s & ST_DISABLED))
        frame(dc, inset(r, S(3)), HEX(0x7A6230));
    int extra = f == f_play ? S(4) : 0;
    SetTextCharacterExtra(dc, extra);
    RECT label_rect = r;
    label_rect.left += extra;
    text(dc, f, ink, label, label_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SetTextCharacterExtra(dc, 0);
    focus_ring(dc, r, s);
}

static void button(HDC dc, const Item *it, const WCHAR *label, int primary, HFONT f)
{
    if (it)
        button_at(dc, it, it->rect, label, primary, f);
}

static void link_at(HDC dc, const Item *it, RECT r, const WCHAR *label)
{
    if (!it)
        return;
    int s = state(it);
    COLORREF ink = (s & ST_HOVER) ? C_CREAM : C_GOLD;
    text(dc, f_small, ink, label, r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (s & ST_HOVER)
        hline(dc, r.left, (r.top + r.bottom) / 2 + S(8), r.right, ink);
    focus_ring(dc, r, s);
}

static void link(HDC dc, const Item *it, const WCHAR *label)
{
    if (it)
        link_at(dc, it, it->rect, label);
}

/* A glyph with its ink in the middle of the box. Marlett's check mark sits low and to the left
 * of its cell, so centering the cell (DT_CENTER | DT_VCENTER) leaves it off center in a box. */
static void glyph_centered(HDC dc, HFONT f, COLORREF color, WCHAR ch, RECT box)
{
    static const MAT2 identity = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    WCHAR s[2] = {ch, 0};
    GLYPHMETRICS gm;
    TEXTMETRICW tm;
    SelectObject(dc, f);
    if (GetGlyphOutlineW(dc, ch, GGO_METRICS, &gm, 0, NULL, &identity) == GDI_ERROR || !GetTextMetricsW(dc, &tm)) {
        text(dc, f, color, s, box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    /* The ink starts gmptGlyphOrigin.x right of the pen and its top is gmptGlyphOrigin.y above
     * the baseline, which is tmAscent below the top of the line. An odd pixel goes below the
     * ink: the check's top row is the faint tip of its arm. */
    int x = (box.left + box.right - (int)gm.gmBlackBoxX) / 2 - gm.gmptGlyphOrigin.x;
    int y = (box.top + box.bottom - (int)gm.gmBlackBoxY) / 2 - tm.tmAscent + gm.gmptGlyphOrigin.y;
    RECT r = {x, y, x + tm.tmMaxCharWidth * 2, y + tm.tmHeight};
    SetTextColor(dc, color);
    DrawTextW(dc, s, 1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
}

static void checkbox(HDC dc, RECT box, int checked, int hot, int disabled)
{
    if (checked && !disabled) {
        gradient(dc, box, HEX(0xEAD199), HEX(0xB8954F));
        frame(dc, box, hot ? C_CREAM : C_GOLD);
        glyph_centered(dc, f_check, HEX(0x1A1408), L'a', box);
    } else {
        fill(dc, box, HEX(0x0A0D11));
        frame(dc, box, disabled ? HEX(0x3A3C40) : hot ? C_CREAM : C_GOLD_MID);
        if (checked)
            glyph_centered(dc, f_check, HEX(0x55585D), L'a', box);
    }
}

/* An on/off switch: gold with its knob at the right when on, dark with it at the left when off. */
static void toggle_switch(HDC dc, RECT r, int on, int hot, int disabled)
{
    int pad = S(4), knob = r.bottom - r.top - 2 * pad;
    if (on && !disabled) {
        gradient(dc, r, HEX(0xEAD199), HEX(0xB8954F));
        frame(dc, r, hot ? C_CREAM : C_GOLD);
        RECT k = {r.right - pad - knob, r.top + pad, r.right - pad, r.bottom - pad};
        fill(dc, k, HEX(0x241B0B));
    } else {
        fill(dc, r, HEX(0x0A0D11));
        frame(dc, r, disabled ? HEX(0x3A3C40) : hot ? C_CREAM : C_GOLD_MID);
        RECT k = {r.left + pad, r.top + pad, r.left + pad + knob, r.bottom - pad};
        fill(dc, k, disabled ? HEX(0x3A3C40) : hot ? C_DIM : C_GOLD_MID);
    }
}

/* A dropdown's box: its value, and an arrow that points up while its list is open. */
static void dropdown_at(HDC dc, const Item *it, RECT r, const WCHAR *value, HFONT f)
{
    if (!it)
        return;
    int s = state(it), open = app.drop_id == it->id && app.drop_param == it->param;
    int hot = (s & ST_HOVER) || open;
    COLORREF edge = hot ? C_GOLD : C_GOLD_MID, ink = C_CREAM, mark = hot ? C_CREAM : C_GOLD;
    if (s & ST_DISABLED) {
        fill(dc, r, HEX(0x14171B));
        edge = HEX(0x33363B);
        ink = mark = HEX(0x5A5D62);
    } else {
        gradient(dc, r, hot ? HEX(0x232C36) : HEX(0x1A222B), hot ? HEX(0x161D25) : HEX(0x10161C));
    }
    frame(dc, r, edge);
    RECT arrow = {r.right - S(32), r.top, r.right - S(6), r.bottom};
    text(dc, f_arrow, mark, open ? L"5" : L"6", arrow, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    RECT field = {r.left + S(12), r.top, arrow.left - S(2), r.bottom};
    text(dc, f, ink, value, field, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    focus_ring(dc, r, s);
}

/* "GAME ──────────": a spaced capitals label with a rule after it, in device pixels. */
static void section_at(HDC dc, const WCHAR *name, int left, int top, int right)
{
    WCHAR label[64];
    str_copy(label, name, 64);
    CharUpperBuffW(label, lstrlenW(label));
    RECT r = {left, top, right, top + S(18)};
    SetTextCharacterExtra(dc, S(2));
    text(dc, f_section, C_GOLD, label, r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SetTextCharacterExtra(dc, 0);
    int w = text_width(dc, f_section, label) + lstrlenW(label) * S(2);
    hline(dc, r.left + w + S(8), (r.top + r.bottom) / 2, r.right, C_EDGE);
}

static void section(HDC dc, const WCHAR *label, int left, int top, int right)
{
    section_at(dc, label, S(left), S(top), S(right));
}

/* ---- Geometry shared by layout and painting ----------------------------------------------- */

static RECT link_rect(int left, int top, const WCHAR *label)
{
    RECT r = L(left, top, left, top + 20);
    r.right = r.left + text_width(measure(), f_small, label);
    return r;
}

static void mod_warning(const Mod *mod, WCHAR *out)
{
    out[0] = 0;
    if (mod->problem == MOD_DLL_MISSING)
        wsprintfW(out, T(T_DLL_MISSING), mod->dll_name);
    else if (mod->problem == MOD_UNREADABLE)
        str_copy(out, T(T_MOD_UNREADABLE), 240);
    else if (mod->problem == MOD_BAD_JSON)
        wsprintfW(out, T(T_MOD_BAD_JSON), mod->problem_line);
    else if (mod->problem == MOD_NO_DLL)
        str_copy(out, T(T_MOD_NO_DLL), 240);
    else if (app.game_ok && app.game_version[0] && mod->game_version[0] &&
             !str_same_i(mod->game_version, app.game_version))
        wsprintfW(out, T(T_MADE_FOR), mod->game_version);
}

static void show_mod(int index)
{
    int top = index * NAV_ROW, visible = LIST_BOTTOM - LIST_TOP;
    if (top < app.scroll)
        app.scroll = top;
    if (top + NAV_ROW > app.scroll + visible)
        app.scroll = top + NAV_ROW - visible;
}

/* -- The folder chooser -- */

static int chooser_rows(void)
{
    return app.choice_count ? app.choice_count : 1;
}

static void chooser_box(int *top, int *height)
{
    *height = 206 + chooser_rows() * 46 + (app.chooser_error[0] ? 40 : 0);
    *top = (LH - *height) / 2;
}

/* -- A mod's page --
 * Below its header, in device pixels from the top of the part that scrolls: the description,
 * the settings in a panel per group (each option a row: its label and hint, its control on the
 * right), the Reset link, what the mod does, and the link to its folder. */

static struct {
    int desc, desc_h;
    int head[MAX_OPTIONS];                  /* the heading of a group that starts here, or -1 */
    int last[MAX_OPTIONS];                  /* 1 when the option ends its group's panel */
    int row[MAX_OPTIONS], row_h[MAX_OPTIONS], hint_h[MAX_OPTIONS];
    int defaults;                           /* the Reset link, or -1 */
    int features;                           /* the heading, or -1 */
    int feature[MAX_FEATURES], feature_h[MAX_FEATURES];
    int folder;
    int height;
} pg;

static int control_width(const ModOption *o)
{
    if (o->type == OPTION_RESOLUTION || o->type == OPTION_CHOICE)
        return 250;
    return o->type == OPTION_HOTKEYS ? 150 : 60;
}

/* Where an option's label and hint go: the row's left part, beside its control. */
static int option_text_left(void)
{
    return S(PX0 + 20);
}

static int option_text_right(const ModOption *o)
{
    return S(PX1 - 44 - control_width(o));
}

static const WCHAR *group_name(const ModOption *o)
{
    return o->group[0][0] ? LOCAL(o->group) : T(T_SECTION_SETTINGS);
}

static int feature_left(void)
{
    return S(PX0) + S(22);
}

static void page_measure(const Mod *mod)
{
    int y = S(14), resettable = 0;
    pg.desc = y;
    pg.desc_h = text_height(f_body, LOCAL(mod->description), S(PX1) - S(PX0));
    y += pg.desc_h + S(26);
    for (int o = 0; o < mod->option_count; o++) {
        const ModOption *option = &mod->options[o];
        pg.head[o] = -1;
        if (o == 0 || !str_same_i(group_name(option), group_name(option - 1))) {
            pg.head[o] = y;
            y += S(30);
        }
        pg.hint_h[o] = text_height(f_small, LOCAL(option->hint), option_text_right(option) - option_text_left());
        int h = S(16 + 22) + (pg.hint_h[o] ? S(3) + pg.hint_h[o] : 0) + S(16);
        int least = S(option->type == OPTION_TOGGLE ? 58 : 66);
        pg.row[o] = y;
        pg.row_h[o] = h > least ? h : least;
        y += pg.row_h[o];
        pg.last[o] = o == mod->option_count - 1 || !str_same_i(group_name(option), group_name(option + 1));
        if (pg.last[o])
            y += S(24);
        if (option->type != OPTION_HOTKEYS)
            resettable = 1;
    }
    pg.defaults = -1;
    if (resettable) {
        pg.defaults = y - S(12);
        y = pg.defaults + S(20) + S(28);
    }
    pg.features = -1;
    if (mod->feature_count) {
        pg.features = y;
        y += S(32);
        for (int i = 0; i < mod->feature_count; i++) {
            pg.feature[i] = y;
            pg.feature_h[i] = text_height(f_small, LOCAL(mod->features[i].text), S(PX1) - feature_left());
            y += S(22) + (pg.feature_h[i] ? S(2) + pg.feature_h[i] : 0) + S(14);
        }
        y += S(10);
    }
    pg.folder = y;
    y += S(20) + S(20);
    pg.height = y;
}

/* A y on the page in the window, as scrolled. */
static int page_y(int y)
{
    return app.page_view.top + y - app.page_scroll;
}

static RECT option_row(int o)
{
    RECT r = {S(PX0) + px(), page_y(pg.row[o]), S(PX1) - px(), page_y(pg.row[o] + pg.row_h[o])};
    return r;
}

/* An option's control: the switch, the key editor's button, or a resolution's or a choice's
 * dropdown. */
static RECT option_control(const ModOption *option, int o)
{
    RECT row = option_row(o);
    int right = S(PX1 - 20), mid = (row.top + row.bottom) / 2;
    RECT r = {right - S(control_width(option)), mid - S(17), right, mid + S(17)};
    if (option->type == OPTION_TOGGLE) {
        r.left = right - S(44);
        r.top = mid - S(11);
        r.bottom = mid + S(11);
    }
    return r;
}

static RECT page_link(int y, const WCHAR *label)
{
    RECT r = {S(PX0), page_y(y), S(PX0) + text_width(measure(), f_small, label), page_y(y) + S(20)};
    return r;
}

/* The key editor's list: each group with a key that matches the search, its title, then its keys. */
static void hotkey_rows(void)
{
    int top = 0;
    app.hk_row_count = 0;
    for (int g = 0; g < app.hk_group_count; g++) {
        int titled = 0;
        for (int i = 0; i < app.hk_count && app.hk_row_count < MAX_HK_ROWS - 1; i++) {
            if (app.hk[i].group != g || !hk_matches(i, app.hk_search))
                continue;
            if (!titled) {
                app.hk_row_key[app.hk_row_count] = -1;
                app.hk_row_group[app.hk_row_count] = g;
                app.hk_row_top[app.hk_row_count++] = top;
                top += HK_HEAD;
                titled = 1;
            }
            app.hk_row_key[app.hk_row_count] = i;
            app.hk_row_group[app.hk_row_count] = g;
            app.hk_row_top[app.hk_row_count++] = top;
            top += HK_ROW;
        }
    }
    app.hk_scroll_max = top - (HK_LIST_BOTTOM - HK_LIST_TOP);
    if (app.hk_scroll_max < 0)
        app.hk_scroll_max = 0;
    if (app.hk_scroll > app.hk_scroll_max)
        app.hk_scroll = app.hk_scroll_max;
    if (app.hk_scroll < 0)
        app.hk_scroll = 0;
}

static void show_hotkey(int row)
{
    if (row < 0 || row >= app.hk_row_count)
        return;
    int top = app.hk_row_top[row], visible = HK_LIST_BOTTOM - HK_LIST_TOP;
    int height = app.hk_row_key[row] < 0 ? HK_HEAD : HK_ROW;
    if (top < app.hk_scroll)
        app.hk_scroll = top;
    if (top + height > app.hk_scroll + visible)
        app.hk_scroll = top + height - visible;
}

void ui_reveal(int id, int param)
{
    if (id == ID_MOD || id == ID_MOD_PAGE) {
        show_mod(param);
        return;
    }
    if (id == ID_HK_KEY) {
        for (int r = 0; r < app.hk_row_count; r++)
            if (app.hk_row_key[r] == param)
                show_hotkey(r);
        return;
    }
    if (id == ID_DROP_ITEM) {
        if (param < app.drop_scroll)
            app.drop_scroll = param;
        if (param >= app.drop_scroll + DROP_ROWS)
            app.drop_scroll = param - DROP_ROWS + 1;
        return;
    }
    if (app.page < 0 || app.overlay != OVERLAY_NONE)
        return;
    int top, bottom;
    if (id == ID_TOGGLE || id == ID_CHOICE || id == ID_HK_OPEN) {
        top = pg.head[param] >= 0 ? pg.head[param] : pg.row[param];
        bottom = pg.row[param] + pg.row_h[param];
    } else if (id == ID_DEFAULTS) {
        top = pg.defaults;
        bottom = top + S(20);
    } else if (id == ID_MOD_FOLDER) {
        top = pg.folder;
        bottom = pg.height;
    } else {
        return;
    }
    int view = app.page_view.bottom - app.page_view.top;
    if (top - S(8) < app.page_scroll)
        app.page_scroll = top - S(8);
    if (bottom + S(8) > app.page_scroll + view)
        app.page_scroll = bottom + S(8) - view;
}

/* The key editor's links right of its title, in this order. */
static const int header_links[] = {T_HK_SHEET, T_HK_IMPORT, T_HK_EXPORT};

static RECT header_link_rect(int top, int n)
{
    RECT title = L(HK_L + 20, top + 12, HK_L + 20, top + 42);
    int left = title.left + text_width(measure(), f_panel_title, T(T_HK_TITLE));
    RECT r = {0, 0, 0, 0};
    for (int i = 0; i <= n; i++) {
        r = link_rect(0, top + 17, T(header_links[i]));
        int width = r.right - r.left;
        r.left = left + S(18);
        r.right = r.left + width;
        left = r.right;
    }
    return r;
}

/* ---- Layout -------------------------------------------------------------------------------- */

static void layout_sidebar(int focusable)
{
    add(ID_NAV_GAME, 0, L(18, 110, SB - 8, 158), focusable);

    app.scroll_max = app.mod_count * NAV_ROW - (LIST_BOTTOM - LIST_TOP);
    if (app.scroll_max < 0)
        app.scroll_max = 0;
    if (app.scroll > app.scroll_max)
        app.scroll = app.scroll_max;
    if (app.scroll < 0)
        app.scroll = 0;
    app.mod_list = L(18, LIST_TOP, SB - 8, LIST_BOTTOM);
    for (int i = 0; i < app.mod_count; i++) {
        int top = LIST_TOP + i * NAV_ROW - app.scroll;
        add(ID_MOD, i, clip(L(18, top, 58, top + NAV_ROW), app.mod_list),
            focusable | (app.mods[i].problem ? ITEM_DISABLED : 0));
        add(ID_MOD_PAGE, i, clip(L(58, top, SB - 8, top + NAV_ROW), app.mod_list), focusable);
    }
    int below = LIST_TOP + (app.mod_count ? app.mod_count * NAV_ROW : 48);
    add(ID_OPEN_MODS, 0, link_rect(28, (below < LIST_BOTTOM ? below : LIST_BOTTOM) + 12, T(T_OPEN_MODS)), focusable);
}

static void layout_play(int focusable)
{
    if (app.status_log[0])
        add(ID_OPEN_LOG, 0, link_rect(28, PLAY_TOP - 32, T(T_OPEN_LOG)), focusable);
    add(ID_PLAY, 0, L(26, PLAY_TOP, SB - 16, LH - 22), focusable | (app.game_ok ? 0 : ITEM_DISABLED));
}

static void layout_mod_page(int focusable)
{
    const Mod *mod = &app.mods[app.page];
    add(ID_MOD_ENABLE, 0, L(PX1 - 200, 48, PX1, 76), focusable | (mod->problem ? ITEM_DISABLED : 0));

    page_measure(mod);
    app.page_view = L(PX0 - 8, PAGE_TOP, PX1 + 20, PAGE_BOTTOM);
    int view = app.page_view.bottom - app.page_view.top;
    app.page_scroll_max = pg.height - view;
    if (app.page_scroll_max < 0)
        app.page_scroll_max = 0;
    if (app.page_scroll > app.page_scroll_max)
        app.page_scroll = app.page_scroll_max;
    if (app.page_scroll < 0)
        app.page_scroll = 0;

    RECT v = app.page_view;
    for (int o = 0; o < mod->option_count; o++) {
        const ModOption *option = &mod->options[o];
        if (option->type == OPTION_TOGGLE) {
            add(ID_TOGGLE, o, clip(option_row(o), v), focusable);
        } else if (option->type == OPTION_HOTKEYS) {
            add(ID_HK_OPEN, o, clip(option_control(option, o), v), focusable);
        } else {
            add(ID_CHOICE, o, clip(option_control(option, o), v), focusable);
        }
    }
    if (pg.defaults >= 0)
        add(ID_DEFAULTS, 0, clip(page_link(pg.defaults, T(T_DEFAULTS)), v), focusable);
    add(ID_MOD_FOLDER, 0, clip(page_link(pg.folder, T(T_OPEN_MOD_FOLDER)), v), focusable);
}

static void layout_hotkeys(void)
{
    hotkey_rows();
    app.hk_list = L(HK_L + 12, HK_LIST_TOP, HK_R - 12, HK_LIST_BOTTOM);
    add(ID_PANEL, 0, L(HK_L, HK_TOP, HK_R, HK_BOTTOM), 0);
    int ready = app.hk_count ? ITEM_FOCUSABLE : ITEM_DISABLED;
    add(ID_HK_SHEET, 0, header_link_rect(HK_TOP, 0), ready);
    add(ID_HK_IMPORT, 0, header_link_rect(HK_TOP, 1), ready);
    add(ID_HK_EXPORT, 0, header_link_rect(HK_TOP, 2), ready);
    add(ID_HK_SEARCH, 0, L(HK_R - 268, HK_TOP + 14, HK_R - 16, HK_TOP + 42), ITEM_FOCUSABLE);
    for (int r = 0; r < app.hk_row_count; r++) {
        int i = app.hk_row_key[r], top = HK_LIST_TOP + app.hk_row_top[r] - app.hk_scroll;
        if (i < 0 || top + HK_ROW <= HK_LIST_TOP || top >= HK_LIST_BOTTOM)
            continue;
        add(ID_HK_KEY, i, clip(L(HK_L + 12, top, HK_R - 20, top + HK_ROW), app.hk_list), ITEM_FOCUSABLE);
        const Hotkey *h = &app.hk[i];
        if (h->code != h->def_code || (h->code && h->mods != h->def_mods))
            add(ID_HK_RESET, i, clip(L(HK_KEY_RIGHT + 6, top + 2, HK_KEY_RIGHT + 32, top + HK_ROW - 2), app.hk_list), 0);
        if (h->code)
            add(ID_HK_CLEAR, i, clip(L(HK_KEY_RIGHT + 36, top + 2, HK_KEY_RIGHT + 62, top + HK_ROW - 2), app.hk_list), 0);
    }
    int info = HK_LIST_BOTTOM + 6, x = HK_L + 20;
    if (app.hk_pending >= 0) {
        add(ID_HK_SWAP, 0, L(x, info + 34, x + 118, info + 60), ITEM_FOCUSABLE);
        add(ID_HK_TAKE, 0, L(x + 126, info + 34, x + 244, info + 60), ITEM_FOCUSABLE);
        add(ID_HK_KEEP, 0, L(x + 252, info + 34, x + 400, info + 60), ITEM_FOCUSABLE);
    }
    int foot = HK_BOTTOM - 48, flags = app.hk_preset_count ? 0 : ITEM_DISABLED;
    add(ID_HK_PRESET, 0, L(x, foot, x + 256, foot + 34), ITEM_FOCUSABLE | flags);
    add(ID_CANCEL, 0, L(HK_R - 16 - 100 - 8 - 100, foot, HK_R - 16 - 100 - 8, foot + 34), ITEM_FOCUSABLE);
    add(ID_SAVE, 0, L(HK_R - 16 - 100, foot, HK_R - 16, foot + 34), ITEM_FOCUSABLE | (app.hk_count ? 0 : ITEM_DISABLED));
}

/* The open dropdown list: under its box, or above it when there is no room below. Over the
 * rest of the window lies an item that closes it. */
static void layout_drop(void)
{
    const Item *box = app.drop_id != ID_NONE ? item(app.drop_id, app.drop_param) : NULL;
    if (!box || (box->flags & ITEM_DISABLED) || app.drop_count <= 0) {
        app.drop_id = ID_NONE;
        return;
    }
    int rows = app.drop_count < DROP_ROWS ? app.drop_count : DROP_ROWS, pad = S(4), row = S(DROP_ROW);
    int height = rows * row + 2 * pad;
    RECT r = {box->rect.left, box->rect.bottom + S(2), box->rect.right, box->rect.bottom + S(2) + height};
    if (r.bottom > S(LH - 14)) {
        r.bottom = box->rect.top - S(2);
        r.top = r.bottom - height;
    }
    app.drop_list = r;
    if (app.drop_scroll > app.drop_count - rows)
        app.drop_scroll = app.drop_count - rows;
    if (app.drop_scroll < 0)
        app.drop_scroll = 0;

    RECT all = {0, 0, S(LW), S(LH)};
    add(ID_DROP_BACK, 0, all, 0);
    add(ID_PANEL, 0, r, 0);
    int right = r.right - pad - (app.drop_count > rows ? S(8) : 0);
    for (int i = 0; i < rows; i++) {
        RECT line = {r.left + pad, r.top + pad + i * row, right, r.top + pad + (i + 1) * row};
        add(ID_DROP_ITEM, app.drop_scroll + i, line, 0);
    }
}

void ui_layout(void)
{
    app.item_count = 0;
    if (app.page >= app.mod_count)
        app.page = PAGE_GAME;

    /* The window's own items are there under an overlay too, to be drawn, but cannot be reached. */
    int focusable = app.overlay == OVERLAY_NONE ? ITEM_FOCUSABLE : 0;
    layout_sidebar(focusable);
    if (app.page >= 0)
        layout_mod_page(focusable);
    else
        add(ID_CHANGE, 0, L(PX1 - 16 - 132, 190, PX1 - 16, 222), focusable);
    layout_play(focusable);

    if (app.overlay != OVERLAY_NONE) {
        RECT all = {0, 0, S(LW), S(LH)};
        add(ID_BACKDROP, 0, all, 0);
        if (app.overlay == OVERLAY_HOTKEYS) {
            layout_hotkeys();
        } else {
            int top, height;
            chooser_box(&top, &height);
            int bottom = top + height;
            add(ID_PANEL, 0, L(CH_L, top, CH_R, bottom), 0);
            for (int i = 0; i < app.choice_count; i++)
                add(ID_INSTALL, i, L(CH_L + 16, top + 84 + i * 46, CH_R - 16, top + 84 + i * 46 + 42), ITEM_FOCUSABLE);
            add(ID_BROWSE, 0, L(CH_L + 24, bottom - 58, CH_L + 24 + 150, bottom - 22), ITEM_FOCUSABLE);
            add(ID_CANCEL, 0, L(CH_R - 24 - 130, bottom - 58, CH_R - 24, bottom - 22), ITEM_FOCUSABLE);
        }
    }

    add(ID_LANG, 0, L(LW - 168, 14, LW - 140, 40), ITEM_FOCUSABLE);
    add(ID_LANG, 1, L(LW - 134, 14, LW - 106, 40), ITEM_FOCUSABLE);
    add(ID_MINIMIZE, 0, L(LW - 14 - 72, 12, LW - 14 - 36, 40), 0);
    add(ID_CLOSE, 0, L(LW - 14 - 36, 12, LW - 14, 40), 0);
    layout_drop();
}

/* ---- Painting ------------------------------------------------------------------------------ */

static void paint_frame(HDC dc, int width, int height)
{
    RECT all = {0, 0, width, height}, glow = {0, 0, width, S(240)};
    fill(dc, all, C_BG);
    gradient(dc, glow, C_BG_TOP, C_BG);
    RECT side = {S(10), S(10), S(SB), height - S(10)};
    gradient(dc, side, C_SIDE_TOP, C_SIDE_BOTTOM);
    RECT rule = {S(SB), S(10), S(SB) + px(), height - S(10)};
    fill(dc, rule, C_GOLD_DARK);
    diamond(dc, S(SB), S(LH / 2), S(4), C_GOLD_MID);

    frame(dc, all, HEX(0x2B2519));
    RECT outer = inset(all, S(6)), inner = inset(all, S(10));
    frame(dc, outer, C_GOLD_MID);
    frame(dc, inner, C_GOLD_DARK);
    diamond(dc, inner.left, inner.top, S(4), C_GOLD);
    diamond(dc, inner.right - 1, inner.top, S(4), C_GOLD);
    diamond(dc, inner.left, inner.bottom - 1, S(4), C_GOLD);
    diamond(dc, inner.right - 1, inner.bottom - 1, S(4), C_GOLD);
    diamond(dc, S(SB), inner.top, S(3), C_GOLD_MID);
    diamond(dc, S(SB), inner.bottom - 1, S(3), C_GOLD_MID);
}

static void paint_caption(HDC dc)
{
    for (int i = 0; i < LANGS; i++) {
        const Item *it = item(ID_LANG, i);
        int s = state(it);
        COLORREF ink = lang == i ? C_GOLD : (s & ST_HOVER) ? C_CREAM : C_MUTED;
        text(dc, f_section, ink, i ? L"RU" : L"EN", it->rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (lang == i)
            hline(dc, it->rect.left + S(7), it->rect.bottom - S(5), it->rect.right - S(7), C_GOLD_MID);
        focus_ring(dc, it->rect, s);
    }
    RECT bar = L(LW - 138, 21, LW - 137, 33);
    fill(dc, bar, C_GOLD_DARK);

    const Item *minimize = item(ID_MINIMIZE, 0), *close = item(ID_CLOSE, 0);
    int ms = state(minimize), cs = state(close);
    if (ms & ST_HOVER)
        fill(dc, minimize->rect, HEX(0x232C36));
    if (cs & ST_HOVER)
        fill(dc, close->rect, HEX(0x7A2E24));
    text(dc, f_glyph, (ms & ST_HOVER) ? C_CREAM : C_DIM, L"0", minimize->rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    text(dc, f_glyph, (cs & ST_HOVER) ? C_CREAM : C_DIM, L"r", close->rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* -- The sidebar -- */

/* A row of the sidebar: lit under the pointer, marked with a gold bar when its page is shown. */
static void nav_row(HDC dc, RECT r, int selected, int hot)
{
    if (selected) {
        fill(dc, r, C_SELECT);
        RECT bar = {r.left, r.top, r.left + S(3), r.bottom};
        fill(dc, bar, C_GOLD);
    } else if (hot) {
        fill(dc, r, C_HOVER);
    }
}

static void paint_sidebar(HDC dc)
{
    /* The title is letter-spaced, which DrawText leaves out when it centers a line, so it is
     * placed by its spaced width over the same middle as the subtitle and the ornament. */
    const WCHAR *name = T(T_TITLE);
    int mid = S((10 + SB) / 2), spacing = S(2), y = S(94);
    int width = text_width(dc, f_logo, name) + spacing * (lstrlenW(name) - 1);
    RECT title = {mid - width / 2, S(26), S(SB), S(56)};
    SetTextCharacterExtra(dc, spacing);
    text(dc, f_logo, C_GOLD, name, title, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SetTextCharacterExtra(dc, 0);
    text(dc, f_subtitle, C_DIM, T(T_SUBTITLE), L(10, 56, SB, 80), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    hline(dc, S(44), y, S(SB - 34), C_GOLD_DARK);
    diamond(dc, S(44), y, S(3), C_GOLD_MID);
    diamond(dc, S(SB - 34), y, S(3), C_GOLD_MID);
    diamond(dc, mid, y, S(6), C_GOLD);
    diamond(dc, mid, y, S(2), HEX(0x13181F));

    /* The game. */
    const Item *game = item(ID_NAV_GAME, 0);
    int gs = state(game);
    nav_row(dc, game->rect, app.page == PAGE_GAME, gs & (ST_HOVER | ST_PRESSED));
    RECT glyph = L(26, 118, 52, 150);
    if (app.game_ok)
        text(dc, f_check, C_GOOD, L"a", glyph, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    else if (!app.detecting)
        text(dc, f_nav, C_WARN, L"!", glyph, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    text(dc, f_nav, C_CREAM, T(T_GAME_PAGE), L(60, 115, SB - 16, 136), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    WCHAR line[160];
    COLORREF ink = C_MUTED;
    if (app.game_ok && app.game_version[0]) {
        wsprintfW(line, T(T_VERSION_KNOWN), app.game_version);
    } else if (app.game_ok) {
        str_copy(line, T(T_VERSION_UNKNOWN), 160);
        ink = C_WARN;
    } else {
        str_copy(line, T(app.detecting ? T_LOOKING : T_NOT_FOUND), 160);
        ink = app.detecting ? C_MUTED : C_WARN;
    }
    text(dc, f_small, ink, line, L(60, 136, SB - 16, 153), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    focus_ring(dc, inset(game->rect, S(3)), gs);

    /* The mods. */
    section(dc, T(T_SECTION_MODS), 28, 168, SB - 18);
    if (!app.mod_count)
        text(dc, f_small, C_DIM, T(T_NO_MODS), L(28, LIST_TOP + 4, SB - 18, LIST_TOP + 44), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    int saved = SaveDC(dc);
    IntersectClipRect(dc, app.mod_list.left, app.mod_list.top, app.mod_list.right, app.mod_list.bottom);
    for (int i = 0; i < app.mod_count; i++) {
        const Mod *mod = &app.mods[i];
        int top = LIST_TOP + i * NAV_ROW - app.scroll;
        if (top + NAV_ROW < LIST_TOP || top > LIST_BOTTOM)
            continue;
        const Item *tick = item(ID_MOD, i), *open = item(ID_MOD_PAGE, i);
        int disabled = mod->problem, hot = hot_on(ID_MOD, ID_MOD_PAGE, i);
        RECT row = L(18, top, SB - 8, top + NAV_ROW);
        nav_row(dc, row, app.page == i, hot || (state(open) & ST_PRESSED));
        checkbox(dc, L(28, top + 14, 48, top + 34), mod->enabled, hot && app.hover_id == ID_MOD, disabled);
        COLORREF name_ink = disabled ? C_MUTED : mod->enabled ? C_CREAM : C_DIM;
        text(dc, f_nav, name_ink, LOCAL(mod->name), L(60, top + 6, SB - 16, top + 27),
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        WCHAR warning[240];
        mod_warning(mod, warning);
        text(dc, f_small, warning[0] ? C_WARN : C_MUTED, warning[0] ? warning : mod->version,
             L(60, top + 27, SB - 16, top + 44), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (state(tick) & ST_FOCUS)
            frame(dc, L(25, top + 11, 51, top + 37), C_DIM);
        if (state(open) & ST_FOCUS)
            frame(dc, inset(row, S(2)), C_DIM);
    }
    RestoreDC(dc, saved);
    if (app.scroll_max > 0) {
        int track = LIST_BOTTOM - LIST_TOP, content = app.mod_count * NAV_ROW;
        int thumb = track * track / content, at = LIST_TOP + (track - thumb) * app.scroll / app.scroll_max;
        fill(dc, L(SB - 6, at + 4, SB - 3, at + thumb - 4), C_GOLD_DARK);
    }
    link(dc, item(ID_OPEN_MODS, 0), T(T_OPEN_MODS));

    /* What happened, and Play. */
    const WCHAR *status = app.status;
    int kind = app.status_kind;
    if (!status[0] && !app.game_ok && !app.detecting && !app.launching) {
        status = T(T_NEED_GAME);
        kind = STATUS_INFO;
    }
    if (status[0]) {
        int width = S(SB - 18) - S(28), bottom = S(PLAY_TOP - 12 - (app.status_log[0] ? 26 : 0));
        int h = text_height(f_small, status, width);
        RECT r = {S(28), bottom - h, S(28) + width, bottom};
        text(dc, f_small, kind == STATUS_ERROR ? C_BAD : kind == STATUS_WARN ? C_WARN : C_DIM, status, r,
             DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    }
    link(dc, item(ID_OPEN_LOG, 0), T(T_OPEN_LOG));
    button(dc, item(ID_PLAY, 0), T(app.launching ? T_STARTING : T_PLAY), 1, f_play);
}

/* -- The pages -- */

static void page_header(HDC dc, const WCHAR *title, int title_right, const WCHAR *line, const WCHAR *warning)
{
    text(dc, f_page, C_GOLD, title, L(PX0, 40, title_right, 84), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (line && line[0])
        text(dc, f_small, C_MUTED, line, L(PX0, 84, PX1, 104), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (warning && warning[0])
        text(dc, f_small, C_WARN, warning, L(PX0, 104, PX1, 122), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    hline(dc, S(PX0), S(PAGE_TOP - 6), S(PX1), C_EDGE);
}

static void paint_game_page(HDC dc)
{
    page_header(dc, T(T_GAME_PAGE), PX1, NULL, NULL);

    section(dc, T(T_SECTION_FOLDER), PX0, 150, PX1);
    RECT panel = L(PX0, 170, PX1, 242);
    fill(dc, panel, C_PANEL);
    frame(dc, panel, C_EDGE);
    int right = PX1 - 16 - 132 - 16;
    RECT glyph = L(PX0 + 12, 190, PX0 + 44, 222);
    if (app.game_ok) {
        WCHAR version[160];
        text(dc, f_status, C_GOOD, L"a", glyph, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_body, C_CREAM, app.game, L(PX0 + 56, 184, right, 206), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        if (app.game_version[0]) {
            wsprintfW(version, T(T_VERSION_KNOWN), app.game_version);
            text(dc, f_small, C_DIM, version, L(PX0 + 56, 207, right, 226), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            text(dc, f_small, C_WARN, T(T_VERSION_UNKNOWN), L(PX0 + 56, 206, right, 240), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
        }
    } else if (app.detecting) {
        text(dc, f_body, C_DIM, T(T_LOOKING), L(PX0 + 56, 184, right, 228), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        text(dc, f_bang, C_WARN, L"!", glyph, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_body, C_CREAM, T(T_NOT_FOUND), L(PX0 + 56, 178, right, 200), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_small, C_DIM, T(T_NOT_FOUND_HINT), L(PX0 + 56, 201, right, 240), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    }
    button(dc, item(ID_CHANGE, 0), T(app.game_ok ? T_CHANGE : T_FIND_GAME), !app.game_ok, f_button);

    section(dc, T(T_SECTION_STARTS), PX0, 272, PX1);
    int y = 300, any = 0;
    for (int m = 0; m < app.mod_count && y < 500; m++) {
        const Mod *mod = &app.mods[m];
        if (!mod->enabled || mod->problem)
            continue;
        diamond(dc, S(PX0 + 5), S(y + 11), S(4), C_GOLD_MID);
        RECT name = L(PX0 + 22, y, PX1, y + 22);
        text(dc, f_strong, C_CREAM, LOCAL(mod->name), name, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        name.left += text_width(dc, f_strong, LOCAL(mod->name)) + S(10);
        if (name.left < name.right)
            text(dc, f_small, C_MUTED, mod->version, name, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        y += 30;
        any = 1;
    }
    if (!any) {
        text(dc, f_small, C_DIM, T(T_STARTS_NONE), L(PX0, y, PX1, y + 22), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += 30;
    }
    text(dc, f_small, C_MUTED, T(T_GAME_HINT), L(PX0, y + 14, PX1, y + 54), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
}

static void resolution_text(int w, int h, WCHAR *out)
{
    if (!w || !h)
        wsprintfW(out, T(T_DESKTOP_RES), app.desktop_w, app.desktop_h);
    else
        wsprintfW(out, T(T_RES_VALUE), w, h);
}

/* What a dropdown shows for an entry: a resolution, or a choice's label. */
static void entry_text(const ModOption *option, int value_a, int value_b, WCHAR *out)
{
    if (option->type == OPTION_CHOICE) {
        int i = option_choice(option, value_a);
        str_copy(out, i < 0 ? L"" : LOCAL(option->choice_label[i]), 80);
    } else {
        resolution_text(value_a, value_b, out);
    }
}

static void paint_option(HDC dc, const Mod *mod, int o)
{
    const ModOption *option = &mod->options[o];
    RECT row = option_row(o);
    int left = option_text_left(), right = option_text_right(option), mid = (row.top + row.bottom) / 2;
    RECT label = {left, row.top + S(16), right, row.top + S(16 + 22)};
    if (!pg.hint_h[o]) {
        label.top = mid - S(11);
        label.bottom = mid + S(11);
    }
    RECT hint = {left, label.bottom + S(3), right, label.bottom + S(3) + pg.hint_h[o]};

    if (option->type == OPTION_TOGGLE) {
        const Item *it = item(ID_TOGGLE, o);
        int s = state(it), on = app.value_a[o];
        if (s & (ST_HOVER | ST_PRESSED)) {
            RECT lit = {row.left, row.top + px(), row.right, row.bottom - (pg.last[o] ? px() : 0)};
            fill(dc, lit, C_HOVER);
        }
        toggle_switch(dc, option_control(option, o), on, s & ST_HOVER, 0);
        if (s & ST_FOCUS)
            frame(dc, inset(row, S(3)), C_DIM);
    } else if (option->type == OPTION_HOTKEYS) {
        button_at(dc, item(ID_HK_OPEN, o), option_control(option, o), T(T_CHANGE_KEYS), 0, f_button);
    } else {
        WCHAR value[80];
        entry_text(option, app.value_a[o], app.value_b[o], value);
        dropdown_at(dc, item(ID_CHOICE, o), option_control(option, o), value, f_body);
    }
    text(dc, f_body, C_CREAM, LOCAL(option->label), label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (pg.hint_h[o])
        text(dc, f_small, C_DIM, LOCAL(option->hint), hint, DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
}

static void paint_mod_page(HDC dc)
{
    const Mod *mod = &app.mods[app.page];
    WCHAR line[160], part[80], warning[240];
    line[0] = 0;
    if (mod->version[0])
        wsprintfW(line, T(T_MOD_VERSION), mod->version);
    if (mod->game_version[0]) {
        wsprintfW(part, T(T_MOD_GAME), mod->game_version);
        if (line[0])
            str_append(line, L"  \x00B7  ", 160);
        str_append(line, part, 160);
    }
    mod_warning(mod, warning);
    page_header(dc, LOCAL(mod->name), PX1 - 210, line, warning);

    const Item *use = item(ID_MOD_ENABLE, 0);
    int s = state(use), on = mod->enabled && !mod->problem;
    RECT sw = L(PX1 - 44, 51, PX1, 73);
    text(dc, f_small, on ? C_CREAM : C_DIM, T(T_USE_MOD), L(PX1 - 200, 48, PX1 - 56, 76), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    toggle_switch(dc, sw, mod->enabled, s & ST_HOVER, mod->problem);
    focus_ring(dc, use->rect, s);

    RECT v = app.page_view;
    int saved = SaveDC(dc);
    IntersectClipRect(dc, v.left, v.top, v.right, v.bottom);
    RECT desc = {S(PX0), page_y(pg.desc), S(PX1), page_y(pg.desc) + pg.desc_h};
    text(dc, f_body, C_DIM, LOCAL(mod->description), desc, DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);

    for (int o = 0; o < mod->option_count; o++) {
        if (pg.head[o] >= 0) {
            section_at(dc, group_name(&mod->options[o]), S(PX0), page_y(pg.head[o]), S(PX1));
            int last = o;
            while (!pg.last[last])
                last++;
            RECT panel = {S(PX0), page_y(pg.row[o]), S(PX1), page_y(pg.row[last] + pg.row_h[last])};
            fill(dc, panel, C_PANEL);
            frame(dc, panel, C_EDGE);
        } else {
            hline(dc, S(PX0 + 20), page_y(pg.row[o]), S(PX1 - 20), C_EDGE);
        }
        paint_option(dc, mod, o);
    }
    if (pg.defaults >= 0)
        link_at(dc, item(ID_DEFAULTS, 0), page_link(pg.defaults, T(T_DEFAULTS)), T(T_DEFAULTS));

    if (pg.features >= 0) {
        section_at(dc, T(T_SECTION_FEATURES), S(PX0), page_y(pg.features), S(PX1));
        for (int i = 0; i < mod->feature_count; i++) {
            const ModFeature *f = &mod->features[i];
            int top = page_y(pg.feature[i]);
            diamond(dc, S(PX0) + S(5), top + S(11), S(4), C_GOLD_MID);
            RECT title = {feature_left(), top, S(PX1), top + S(22)};
            text(dc, f_strong, C_CREAM, LOCAL(f->title), title, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            RECT body = {feature_left(), top + S(24), S(PX1), top + S(24) + pg.feature_h[i]};
            text(dc, f_small, C_DIM, LOCAL(f->text), body, DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
        }
    }
    link_at(dc, item(ID_MOD_FOLDER, 0), page_link(pg.folder, T(T_OPEN_MOD_FOLDER)), T(T_OPEN_MOD_FOLDER));
    RestoreDC(dc, saved);

    if (app.page_scroll_max > 0) {
        int track = v.bottom - v.top, content = track + app.page_scroll_max;
        int thumb = track * track / content;
        if (thumb < S(24))
            thumb = S(24);
        int at = v.top + (track - thumb) * app.page_scroll / app.page_scroll_max;
        RECT bar = {S(PX1 + 12), at + S(4), S(PX1 + 15), at + thumb - S(4)};
        fill(dc, bar, C_GOLD_DARK);
    }
}

/* -- The folder chooser -- */

static void paint_chooser(HDC dc)
{
    int top, height;
    chooser_box(&top, &height);
    ornate(dc, L(CH_L, top, CH_R, top + height), C_OVERLAY);
    text(dc, f_panel_title, C_GOLD, T(T_CHOOSE_TITLE), L(CH_L + 24, top + 18, CH_R - 24, top + 48), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    text(dc, f_small, C_DIM, T(app.chooser_hint), L(CH_L + 24, top + 50, CH_R - 24, top + 72), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    int y = top + 84;
    if (!app.choice_count)
        text(dc, f_small, C_DIM, T(app.detecting ? T_LOOKING : T_CHOOSE_NONE), L(CH_L + 24, y, CH_R - 24, y + 42),
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    for (int i = 0; i < app.choice_count; i++) {
        const Item *it = item(ID_INSTALL, i);
        int s = state(it), current = app.game_ok && str_same_i(app.choices[i], app.game);
        RECT row = it->rect;
        if (s & (ST_HOVER | ST_PRESSED))
            fill(dc, row, C_HOVER);
        frame(dc, row, (s & ST_HOVER) ? C_GOLD_MID : C_EDGE);
        if (current)
            text(dc, f_check, C_GOOD, L"a", L(CH_L + 24, y + i * 46 + 10, CH_L + 46, y + i * 46 + 32), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_body, C_CREAM, app.choices[i], L(CH_L + 54, y + i * 46, CH_R - 28, y + i * 46 + 42),
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        focus_ring(dc, row, s);
    }
    y += chooser_rows() * 46 + 6;
    if (app.chooser_error[0]) {
        text(dc, f_small, C_WARN, app.chooser_error, L(CH_L + 24, y, CH_R - 24, y + 36), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
        y += 40;
    }
    text(dc, f_small, C_MUTED, T(T_DROP_TIP), L(CH_L + 24, y, CH_R - 24, y + 36), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    button(dc, item(ID_BROWSE, 0), T(T_BROWSE), 0, f_button);
    button(dc, item(ID_CANCEL, 0), T(T_CANCEL), 0, f_button);
}

/* ---- The key editor ------------------------------------------------------------------------ */

static int key_changed(const Hotkey *h)
{
    return h->code != h->def_code || (h->code && h->mods != h->def_mods);
}

/* An entry of the preset list: a preset, or after them Custom, the player's own keys. */
static const WCHAR *preset_name(int n)
{
    return n < app.hk_preset_count ? LOCAL(app.hk_presets[n].name) : T(T_HK_CUSTOM);
}

static void paint_hotkey_row(HDC dc, int i, int top)
{
    const Hotkey *h = &app.hk[i];
    const Item *row = item(ID_HK_KEY, i), *reset = item(ID_HK_RESET, i), *clear = item(ID_HK_CLEAR, i);
    int busy = app.hk_capture == i || app.hk_pending == i;
    int hot = app.hover_param == i && (app.hover_id == ID_HK_KEY || app.hover_id == ID_HK_RESET || app.hover_id == ID_HK_CLEAR);
    RECT whole = L(HK_L + 12, top, HK_R - 20, top + HK_ROW);
    if (hot || busy)
        fill(dc, whole, C_HOVER);
    text(dc, f_body, key_changed(h) ? C_CREAM : C_DIM, LOCAL(h->label), L(HK_L + 24, top, HK_KEY_LEFT - 14, top + HK_ROW),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (key_changed(h))
        diamond(dc, S(HK_KEY_LEFT - 7), S(top + HK_ROW / 2), S(3), C_GOLD);

    RECT box = L(HK_KEY_LEFT, top + 3, HK_KEY_RIGHT, top + HK_ROW - 3);
    fill(dc, box, HEX(0x0A0D11));
    frame(dc, box, busy ? C_CREAM : hot ? C_GOLD : C_GOLD_DARK);
    WCHAR key[64];
    COLORREF ink;
    if (app.hk_capture == i) {
        str_copy(key, L"\x2026", 64);
        ink = C_CREAM;
    } else {
        hk_key_text(h->code, h->mods, key, 64);
        ink = !h->code ? C_MUTED : hk_clashes(i) >= 0 ? C_WARN : key_changed(h) ? C_CREAM : C_DIM;
    }
    text(dc, f_small, ink, key, box, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (reset)
        text(dc, f_symbol, (state(reset) & ST_HOVER) ? C_CREAM : C_GOLD_MID, L"\x21BA", reset->rect,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (clear)
        text(dc, f_glyph, (state(clear) & ST_HOVER) ? C_CREAM : C_GOLD_MID, L"r", clear->rect,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (row && (state(row) & ST_FOCUS))
        frame(dc, inset(whole, S(1)), C_DIM);
}

/* What the lines under the list say: the decision waiting, the key being set, the row under the
 * pointer, or the editor's note. */
static void hotkey_info(WCHAR *out, COLORREF *ink)
{
    out[0] = 0;
    *ink = C_DIM;
    if (app.hk_pending >= 0) {
        WCHAR key[64];
        const Hotkey *other = &app.hk[app.hk_other];
        hk_key_text(app.hk_pending_code, app.hk_pending_mods, key, 64);
        wsprintfW(out, T(T_HK_TAKEN), key, LOCAL(other->label), LOCAL(app.hk_group[other->group]));
        *ink = C_WARN;
        return;
    }
    if (app.hk_capture >= 0) {
        wsprintfW(out, T(T_HK_PRESS), LOCAL(app.hk[app.hk_capture].label));
        *ink = C_CREAM;
        return;
    }
    int i = app.hover_param;
    if ((app.hover_id == ID_HK_KEY || app.hover_id == ID_HK_RESET || app.hover_id == ID_HK_CLEAR) &&
        i >= 0 && i < app.hk_count) {
        const Hotkey *h = &app.hk[i];
        if (app.hover_id == ID_HK_RESET) {
            WCHAR key[64];
            hk_key_text(h->def_code, h->def_mods, key, 64);
            wsprintfW(out, T(T_HK_RESET_KEY), key);
            return;
        }
        if (app.hover_id == ID_HK_CLEAR) {
            str_copy(out, T(T_HK_CLEAR_KEY), 400);
            return;
        }
        int clash = hk_clashes(i);
        if (clash >= 0) {
            WCHAR warning[300];
            wsprintfW(warning, T(T_HK_CLASH), LOCAL(app.hk[clash].label), LOCAL(app.hk_group[app.hk[clash].group]));
            str_copy(out, LOCAL(h->hint), 400);
            if (out[0])
                str_append(out, L" ", 400);
            str_append(out, warning, 400);
            *ink = C_WARN;
            return;
        }
        str_copy(out, LOCAL(h->hint), 400);
        if (out[0])
            return;
    }
    if (!app.hk_row_count && app.hk_count) {
        str_copy(out, T(T_HK_NO_MATCH), 400);
        return;
    }
    str_copy(out, app.hk_note, 400);
    *ink = app.hk_note_kind == STATUS_WARN ? C_WARN : app.hk_note_kind == STATUS_ERROR ? C_BAD : C_DIM;
}

static void paint_hotkeys(HDC dc)
{
    ornate(dc, L(HK_L, HK_TOP, HK_R, HK_BOTTOM), C_OVERLAY);
    text(dc, f_panel_title, C_GOLD, T(T_HK_TITLE), L(HK_L + 20, HK_TOP + 12, HK_R - 280, HK_TOP + 42), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    link(dc, item(ID_HK_SHEET, 0), T(T_HK_SHEET));
    link(dc, item(ID_HK_IMPORT, 0), T(T_HK_IMPORT));
    link(dc, item(ID_HK_EXPORT, 0), T(T_HK_EXPORT));

    const Item *search = item(ID_HK_SEARCH, 0);
    int focused = app.focus_id == ID_HK_SEARCH;
    fill(dc, search->rect, HEX(0x0A0D11));
    frame(dc, search->rect, focused ? C_GOLD : (state(search) & ST_HOVER) ? C_GOLD_MID : C_GOLD_DARK);
    RECT field = search->rect;
    field.left += S(10);
    field.right -= S(10);
    if (app.hk_search[0])
        text(dc, f_small, C_CREAM, app.hk_search, field, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    else
        text(dc, f_small, C_MUTED, T(T_HK_SEARCH), field, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (focused && app.hk_capture < 0) {
        int x = field.left + (app.hk_search[0] ? text_width(dc, f_small, app.hk_search) + S(1) : 0);
        RECT caret = {x, field.top + S(7), x + px(), field.bottom - S(7)};
        fill(dc, clip(caret, field), C_CREAM);
    }
    text(dc, f_small, C_DIM, T(T_HK_HELP), L(HK_L + 20, HK_TOP + 48, HK_R - 16, HK_TOP + 84), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    hline(dc, S(HK_L + 20), S(HK_LIST_TOP - 4), S(HK_R - 20), C_EDGE);

    int saved = SaveDC(dc);
    IntersectClipRect(dc, app.hk_list.left, app.hk_list.top, app.hk_list.right, app.hk_list.bottom);
    for (int r = 0; r < app.hk_row_count; r++) {
        int top = HK_LIST_TOP + app.hk_row_top[r] - app.hk_scroll;
        if (top + HK_HEAD <= HK_LIST_TOP || top >= HK_LIST_BOTTOM)
            continue;
        if (app.hk_row_key[r] >= 0) {
            paint_hotkey_row(dc, app.hk_row_key[r], top);
            continue;
        }
        const WCHAR *name = LOCAL(app.hk_group[app.hk_row_group[r]]);
        RECT head = L(HK_L + 20, top + 8, HK_R - 28, top + HK_HEAD);
        SetTextCharacterExtra(dc, S(1));
        text(dc, f_section, C_GOLD, name, head, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SetTextCharacterExtra(dc, 0);
        int w = text_width(dc, f_section, name) + lstrlenW(name) * S(1);
        hline(dc, head.left + w + S(8), (head.top + head.bottom) / 2, head.right, C_EDGE);
    }
    RestoreDC(dc, saved);
    if (app.hk_scroll_max > 0) {
        int track = HK_LIST_BOTTOM - HK_LIST_TOP, content = track + app.hk_scroll_max;
        int thumb = track * track / content;
        if (thumb < 24)
            thumb = 24;
        int at = HK_LIST_TOP + (track - thumb) * app.hk_scroll / app.hk_scroll_max;
        fill(dc, L(HK_R - 17, at + 2, HK_R - 14, at + thumb - 2), C_GOLD_DARK);
    }
    hline(dc, S(HK_L + 20), S(HK_LIST_BOTTOM + 2), S(HK_R - 20), C_EDGE);

    WCHAR info[400];
    COLORREF ink;
    hotkey_info(info, &ink);
    int info_top = HK_LIST_BOTTOM + 6;
    text(dc, f_small, ink, info, L(HK_L + 20, info_top, HK_R - 16, info_top + (app.hk_pending >= 0 ? 32 : 56)),
         DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);
    button(dc, item(ID_HK_SWAP, 0), T(T_HK_SWAP), 0, f_button);
    button(dc, item(ID_HK_TAKE, 0), T(T_HK_TAKE), 0, f_button);
    button(dc, item(ID_HK_KEEP, 0), T(T_HK_KEEP), 0, f_button);

    const Item *preset = item(ID_HK_PRESET, 0);
    dropdown_at(dc, preset, preset->rect, app.hk_preset_count ? preset_name(hk_current_preset()) : L"", f_small);
    button(dc, item(ID_CANCEL, 0), T(T_CANCEL), 0, f_button);
    button(dc, item(ID_SAVE, 0), T(T_SAVE), 1, f_button);
}

/* ---- The open dropdown list ---------------------------------------------------------------- */

/* The option whose list is open (ID_CHOICE). */
static const ModOption *drop_option(void)
{
    return &app.mods[app.page].options[app.drop_param];
}

int ui_drop_current(void)
{
    if (app.drop_id == ID_HK_PRESET)
        return hk_current_preset();
    if (drop_option()->type == OPTION_CHOICE) {
        int i = option_choice(drop_option(), app.value_a[app.drop_param]);
        return i < 0 ? 0 : i;
    }
    for (int i = 0; i < app.mode_count; i++)
        if (app.mode_w[i] == app.value_a[app.drop_param] && app.mode_h[i] == app.value_b[app.drop_param])
            return i;
    return 0;
}

/* A row is lit when highlighted; the current entry has the gold bar, as in the sidebar. */
static void paint_drop(HDC dc)
{
    if (app.drop_id == ID_NONE)
        return;
    RECT r = app.drop_list;
    HFONT f = app.drop_id == ID_CHOICE ? f_body : f_small;
    int current = ui_drop_current();
    fill(dc, r, C_OVERLAY);
    frame(dc, r, C_GOLD_MID);
    for (int i = 0; i < app.item_count; i++) {
        const Item *it = &app.items[i];
        if (it->id != ID_DROP_ITEM)
            continue;
        int n = it->param, lit = n == app.drop_hot;
        RECT row = it->rect;
        if (lit)
            fill(dc, row, C_SELECT);
        if (n == current) {
            RECT bar = {row.left, row.top, row.left + S(3), row.bottom};
            fill(dc, bar, C_GOLD);
        }
        WCHAR value[96];
        if (app.drop_id == ID_CHOICE && drop_option()->type == OPTION_CHOICE)
            str_copy(value, LOCAL(drop_option()->choice_label[n]), 96);
        else if (app.drop_id == ID_CHOICE)
            resolution_text(app.mode_w[n], app.mode_h[n], value);
        else
            str_copy(value, preset_name(n), 96);
        RECT field = {row.left + S(12), row.top, row.right - S(8), row.bottom};
        text(dc, f, lit || n == current ? C_CREAM : C_DIM, value, field, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    if (app.drop_count > DROP_ROWS) {
        int track = r.bottom - r.top - S(12), thumb = track * DROP_ROWS / app.drop_count;
        int at = r.top + S(6) + (track - thumb) * app.drop_scroll / (app.drop_count - DROP_ROWS);
        RECT bar = {r.right - S(9), at, r.right - S(6), at + thumb};
        fill(dc, bar, C_GOLD_DARK);
    }
}

void ui_paint(HDC dc, DWORD *pixels, int width, int height)
{
    SetBkMode(dc, TRANSPARENT);
    paint_frame(dc, width, height);
    paint_sidebar(dc);
    if (app.page >= 0)
        paint_mod_page(dc);
    else
        paint_game_page(dc);
    if (app.overlay != OVERLAY_NONE) {
        GdiFlush();
        darken(pixels, width * height);
        if (app.overlay == OVERLAY_CHOOSER)
            paint_chooser(dc);
        else
            paint_hotkeys(dc);
    }
    paint_caption(dc);
    paint_drop(dc);
}
