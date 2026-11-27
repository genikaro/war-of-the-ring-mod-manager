/*
 * The window's layout and painting. Coordinates are logical pixels of a 640 x 600 window at
 * 96 DPI, scaled with S() to the monitor's DPI. ui_layout() lists the clickable items of the
 * current screen (main view, folder chooser, settings or key editor) and ui_paint() draws from the same
 * geometry, so what is drawn is what can be clicked.
 *
 * Fonts: Palatino Linotype for titles and names, Segoe UI for text, Marlett for the check
 * mark, the arrows and the window buttons (as glyphs they are drawn smooth, like text).
 */
#include "launcher.h"

#define LW 640
#define LH 600
#define ROW 76
#define LIST_TOP 243
#define LIST_BOTTOM 469

/* The key editor: a panel over the whole window below the caption buttons. */
#define HK_TOP 48
#define HK_BOTTOM (LH - 14)
#define HK_LIST_TOP (HK_TOP + 92)
#define HK_LIST_BOTTOM (HK_BOTTOM - 124)
#define HK_ROW 26
#define HK_HEAD 30
#define HK_KEY_LEFT 388
#define HK_KEY_RIGHT 528

#define HEX(h) RGB(((h) >> 16) & 0xFF, ((h) >> 8) & 0xFF, (h) & 0xFF)
#define C_BG HEX(0x0B0E12)
#define C_BG_TOP HEX(0x1A2029)
#define C_PANEL HEX(0x10151B)
#define C_OVERLAY HEX(0x0E1318)
#define C_EDGE HEX(0x3A3326)
#define C_HOVER HEX(0x171E27)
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

static HFONT f_title, f_subtitle, f_section, f_body, f_small, f_name, f_version, f_button, f_play,
    f_panel_title, f_glyph, f_check, f_status, f_arrow, f_bang, f_symbol;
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

int ui_header_height(void)
{
    return S(104);
}

void ui_show_mod(int index)
{
    int top = index * ROW, visible = LIST_BOTTOM - LIST_TOP;
    if (top < app.scroll)
        app.scroll = top;
    if (top + ROW > app.scroll + visible)
        app.scroll = top + ROW - visible;
}

void ui_show_hotkey(int row)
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
    HFONT *all[] = {&f_title, &f_subtitle, &f_section, &f_body, &f_small, &f_name, &f_version,
                    &f_button, &f_play, &f_panel_title, &f_glyph, &f_check, &f_status, &f_arrow, &f_bang, &f_symbol};
    for (unsigned i = 0; i < sizeof all / sizeof *all; i++)
        if (*all[i])
            DeleteObject(*all[i]);
    f_title = font(L"Palatino Linotype", 31, FW_SEMIBOLD, 0, 0);
    f_subtitle = font(L"Palatino Linotype", 17, FW_NORMAL, 1, 0);
    f_section = font(L"Segoe UI", 12, FW_SEMIBOLD, 0, 0);
    f_body = font(L"Segoe UI", 15, FW_NORMAL, 0, 0);
    f_small = font(L"Segoe UI", 13, FW_NORMAL, 0, 0);
    f_name = font(L"Palatino Linotype", 19, FW_SEMIBOLD, 0, 0);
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

static void focus_ring(HDC dc, RECT r, int s)
{
    if (s & ST_FOCUS)
        frame(dc, inset(r, -S(3)), C_DIM);
}

/* ---- Controls ----------------------------------------------------------------------------- */

static void button(HDC dc, const Item *it, const WCHAR *label, int primary, HFONT f)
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
    RECT r = it->rect;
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

static void link(HDC dc, const Item *it, const WCHAR *label)
{
    if (!it)
        return;
    int s = state(it);
    COLORREF ink = (s & ST_HOVER) ? C_CREAM : C_GOLD;
    text(dc, f_small, ink, label, it->rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (s & ST_HOVER) {
        int y = (it->rect.top + it->rect.bottom) / 2 + S(8);
        RECT line = {it->rect.left, y, it->rect.right, y + px()};
        fill(dc, line, ink);
    }
    focus_ring(dc, it->rect, s);
}

static void checkbox(HDC dc, RECT box, int checked, int hot, int disabled)
{
    if (checked && !disabled) {
        gradient(dc, box, HEX(0xEAD199), HEX(0xB8954F));
        frame(dc, box, hot ? C_CREAM : C_GOLD);
        text(dc, f_check, HEX(0x1A1408), L"a", box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        fill(dc, box, HEX(0x0A0D11));
        frame(dc, box, disabled ? HEX(0x3A3C40) : hot ? C_CREAM : C_GOLD_MID);
        if (checked)
            text(dc, f_check, HEX(0x55585D), L"a", box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void arrow(HDC dc, const Item *it, const WCHAR *glyph)
{
    if (!it)
        return;
    int hot = state(it) & ST_HOVER;
    gradient(dc, it->rect, hot ? HEX(0x232C36) : HEX(0x1A222B), hot ? HEX(0x161D25) : HEX(0x10161C));
    frame(dc, it->rect, hot ? C_GOLD : C_GOLD_MID);
    text(dc, f_arrow, hot ? C_CREAM : C_GOLD, glyph, it->rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* "GAME ──────────": a spaced small-caps label with a rule after it. */
static void section(HDC dc, const WCHAR *label, int top)
{
    RECT r = L(32, top, LW - 28, top + 18);
    SetTextCharacterExtra(dc, S(2));
    text(dc, f_section, C_GOLD, label, r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SetTextCharacterExtra(dc, 0);
    int w = text_width(dc, f_section, label) + lstrlenW(label) * S(2);
    int y = (r.top + r.bottom) / 2;
    RECT rule = {r.left + w + S(8), y, r.right, y + px()};
    fill(dc, rule, C_EDGE);
}

/* ---- Geometry shared by layout and painting ----------------------------------------------- */

static int chooser_rows(void)
{
    return app.choice_count ? app.choice_count : 1;
}

static void chooser_box(int *top, int *height)
{
    *height = 206 + chooser_rows() * 46 + (app.chooser_error[0] ? 40 : 0);
    *top = (LH - *height) / 2;
}

static int option_height(const ModOption *o)
{
    return o->type == OPTION_RESOLUTION ? 88 : 78;   /* a toggle, or the key editor's button */
}

static void settings_box(int *top, int *height)
{
    const Mod *mod = &app.mods[app.settings_mod];
    *height = 96 + 76;
    for (int o = 0; o < mod->option_count; o++)
        *height += option_height(&mod->options[o]);
    *top = (LH - *height) / 2;
}

static HDC measure(void)
{
    if (!measure_dc)
        measure_dc = CreateCompatibleDC(NULL);
    return measure_dc;
}

static RECT link_rect(int left, int top, const WCHAR *label)
{
    RECT r = L(left, top, left, top + 20);
    r.right = r.left + text_width(measure(), f_small, label);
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

static RECT sheet_rect(int top)
{
    RECT title = L(36, top + 12, 36, top + 42);
    title.right = title.left + text_width(measure(), f_panel_title, T(T_HK_TITLE));
    RECT r = link_rect(0, top + 17, T(T_HK_SHEET));
    int width = r.right - r.left;
    r.left = title.right + S(18);
    r.right = r.left + width;
    return r;
}

static void layout_hotkeys(void)
{
    hotkey_rows();
    app.hk_list = L(28, HK_LIST_TOP, LW - 28, HK_LIST_BOTTOM);
    add(ID_PANEL, 0, L(16, HK_TOP, LW - 16, HK_BOTTOM), 0);
    add(ID_HK_SHEET, 0, sheet_rect(HK_TOP), app.hk_count ? ITEM_FOCUSABLE : ITEM_DISABLED);
    add(ID_HK_SEARCH, 0, L(372, HK_TOP + 14, LW - 32, HK_TOP + 42), ITEM_FOCUSABLE);
    for (int r = 0; r < app.hk_row_count; r++) {
        int i = app.hk_row_key[r], top = HK_LIST_TOP + app.hk_row_top[r] - app.hk_scroll;
        if (i < 0 || top + HK_ROW <= HK_LIST_TOP || top >= HK_LIST_BOTTOM)
            continue;
        add(ID_HK_KEY, i, clip(L(28, top, LW - 36, top + HK_ROW), app.hk_list), ITEM_FOCUSABLE);
        const Hotkey *h = &app.hk[i];
        if (h->code != h->def_code || (h->code && h->mods != h->def_mods))
            add(ID_HK_RESET, i, clip(L(HK_KEY_RIGHT + 6, top + 2, HK_KEY_RIGHT + 32, top + HK_ROW - 2), app.hk_list), 0);
        if (h->code)
            add(ID_HK_CLEAR, i, clip(L(HK_KEY_RIGHT + 36, top + 2, HK_KEY_RIGHT + 62, top + HK_ROW - 2), app.hk_list), 0);
    }
    int info = HK_LIST_BOTTOM + 6;
    if (app.hk_pending >= 0) {
        add(ID_HK_SWAP, 0, L(36, info + 34, 36 + 118, info + 60), ITEM_FOCUSABLE);
        add(ID_HK_TAKE, 0, L(36 + 126, info + 34, 36 + 244, info + 60), ITEM_FOCUSABLE);
        add(ID_HK_KEEP, 0, L(36 + 252, info + 34, 36 + 400, info + 60), ITEM_FOCUSABLE);
    }
    int foot = HK_BOTTOM - 48, flags = app.hk_preset_count ? 0 : ITEM_DISABLED;
    add(ID_HK_PRESET_PREV, 0, L(36, foot, 62, foot + 34), flags);
    add(ID_HK_PRESET, 0, L(62, foot, 266, foot + 34), ITEM_FOCUSABLE | flags);
    add(ID_HK_PRESET_NEXT, 0, L(266, foot, 292, foot + 34), flags);
    add(ID_HK_APPLY, 0, L(300, foot, 390, foot + 34), ITEM_FOCUSABLE | flags);
    add(ID_CANCEL, 0, L(LW - 32 - 100 - 8 - 100, foot, LW - 32 - 100 - 8, foot + 34), ITEM_FOCUSABLE);
    add(ID_SAVE, 0, L(LW - 32 - 100, foot, LW - 32, foot + 34), ITEM_FOCUSABLE | (app.hk_count ? 0 : ITEM_DISABLED));
}

/* ---- Layout -------------------------------------------------------------------------------- */

void ui_layout(void)
{
    app.item_count = 0;
    app.scroll_max = app.mod_count * ROW - (LIST_BOTTOM - LIST_TOP);
    if (app.scroll_max < 0)
        app.scroll_max = 0;
    if (app.scroll > app.scroll_max)
        app.scroll = app.scroll_max;
    if (app.scroll < 0)
        app.scroll = 0;
    app.mod_list = L(29, LIST_TOP, LW - 29, LIST_BOTTOM);

    /* The main view's items are there under an overlay too, to be drawn, but cannot be reached. */
    int focusable = app.overlay == OVERLAY_NONE ? ITEM_FOCUSABLE : 0;
    add(ID_CHANGE, 0, L(LW - 42 - 124, 154, LW - 42, 186), focusable);
    for (int i = 0; i < app.mod_count; i++) {
        int top = LIST_TOP + i * ROW - app.scroll;
        add(ID_MOD, i, clip(L(29, top, LW - 29, top + ROW), app.mod_list),
            focusable | (app.mods[i].dll_missing ? ITEM_DISABLED : 0));
        if (app.mods[i].option_count)
            add(ID_MOD_SETTINGS, i, clip(L(LW - 42 - 100, top + 14, LW - 42, top + 40), app.mod_list), focusable);
    }
    if (app.status_log[0])
        add(ID_OPEN_LOG, 0, link_rect(32, 516, T(T_OPEN_LOG)), focusable);
    add(ID_OPEN_MODS, 0, link_rect(32, 540, T(T_OPEN_MODS)), focusable);
    add(ID_PLAY, 0, L(LW - 28 - 200, 504, LW - 28, 560), focusable | (app.game_ok ? 0 : ITEM_DISABLED));

    if (app.overlay != OVERLAY_NONE) {
        RECT all = {0, 0, S(LW), S(LH)};
        add(ID_BACKDROP, 0, all, 0);
        int top, height;
        if (app.overlay == OVERLAY_HOTKEYS) {
            layout_hotkeys();
        } else if (app.overlay == OVERLAY_CHOOSER) {
            chooser_box(&top, &height);
            int bottom = top + height;
            add(ID_PANEL, 0, L(70, top, LW - 70, bottom), 0);
            for (int i = 0; i < app.choice_count; i++)
                add(ID_INSTALL, i, L(86, top + 84 + i * 46, LW - 86, top + 84 + i * 46 + 42), ITEM_FOCUSABLE);
            add(ID_BROWSE, 0, L(94, bottom - 58, 94 + 150, bottom - 22), ITEM_FOCUSABLE);
            add(ID_CANCEL, 0, L(LW - 94 - 130, bottom - 58, LW - 94, bottom - 22), ITEM_FOCUSABLE);
        } else {
            settings_box(&top, &height);
            int bottom = top + height, y = top + 96;
            const Mod *mod = &app.mods[app.settings_mod];
            add(ID_PANEL, 0, L(50, top, LW - 50, bottom), 0);
            for (int o = 0; o < mod->option_count; o++) {
                if (mod->options[o].type == OPTION_TOGGLE) {
                    add(ID_TOGGLE, o, L(62, y, LW - 62, y + 72), ITEM_FOCUSABLE);
                } else if (mod->options[o].type == OPTION_HOTKEYS) {
                    add(ID_HK_OPEN, o, L(LW - 74 - 124, y + 8, LW - 74, y + 40), ITEM_FOCUSABLE);
                } else {
                    add(ID_PREV, o, L(LW - 74 - 270, y + 6, LW - 74 - 236, y + 40), 0);
                    add(ID_CYCLE, o, L(LW - 74 - 236, y + 6, LW - 74 - 34, y + 40), ITEM_FOCUSABLE);
                    add(ID_NEXT, o, L(LW - 74 - 34, y + 6, LW - 74, y + 40), 0);
                }
                y += option_height(&mod->options[o]);
            }
            add(ID_DEFAULTS, 0, link_rect(74, bottom - 50, T(T_DEFAULTS)), ITEM_FOCUSABLE);
            add(ID_CANCEL, 0, L(LW - 74 - 124 - 12 - 124, bottom - 58, LW - 74 - 124 - 12, bottom - 22), ITEM_FOCUSABLE);
            add(ID_SAVE, 0, L(LW - 74 - 124, bottom - 58, LW - 74, bottom - 22), ITEM_FOCUSABLE);
        }
    }

    add(ID_LANG, 0, L(22, 14, 50, 40), ITEM_FOCUSABLE);
    add(ID_LANG, 1, L(56, 14, 84, 40), ITEM_FOCUSABLE);
    add(ID_MINIMIZE, 0, L(LW - 14 - 72, 12, LW - 14 - 36, 40), 0);
    add(ID_CLOSE, 0, L(LW - 14 - 36, 12, LW - 14, 40), 0);
}

/* ---- Painting ------------------------------------------------------------------------------ */

static void paint_frame(HDC dc, int width, int height)
{
    RECT all = {0, 0, width, height}, glow = {0, 0, width, S(240)};
    fill(dc, all, C_BG);
    gradient(dc, glow, C_BG_TOP, C_BG);
    frame(dc, all, HEX(0x2B2519));
    RECT outer = inset(all, S(6)), inner = inset(all, S(10));
    frame(dc, outer, C_GOLD_MID);
    frame(dc, inner, C_GOLD_DARK);
    diamond(dc, inner.left, inner.top, S(4), C_GOLD);
    diamond(dc, inner.right - 1, inner.top, S(4), C_GOLD);
    diamond(dc, inner.left, inner.bottom - 1, S(4), C_GOLD);
    diamond(dc, inner.right - 1, inner.bottom - 1, S(4), C_GOLD);

    RECT title = L(90, 18, LW - 90, 62);
    title.left += S(5);
    SetTextCharacterExtra(dc, S(5));
    text(dc, f_title, C_GOLD, T(T_TITLE), title, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SetTextCharacterExtra(dc, 0);
    text(dc, f_subtitle, C_DIM, T(T_SUBTITLE), L(90, 60, LW - 90, 86), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    int y = S(100);
    RECT rule = {S(64), y, width - S(64), y + px()};
    fill(dc, rule, C_GOLD_DARK);
    diamond(dc, S(64), y, S(3), C_GOLD_MID);
    diamond(dc, width - S(64), y, S(3), C_GOLD_MID);
    diamond(dc, width / 2, y, S(7), C_GOLD);
    diamond(dc, width / 2, y, S(3), HEX(0x13181F));
}

static void paint_caption(HDC dc)
{
    for (int i = 0; i < LANGS; i++) {
        const Item *it = item(ID_LANG, i);
        int s = state(it);
        COLORREF ink = lang == i ? C_GOLD : (s & ST_HOVER) ? C_CREAM : C_MUTED;
        text(dc, f_section, ink, i ? L"RU" : L"EN", it->rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (lang == i) {
            RECT mark = {it->rect.left + S(7), it->rect.bottom - S(5), it->rect.right - S(7), it->rect.bottom - S(5) + px()};
            fill(dc, mark, C_GOLD_MID);
        }
        focus_ring(dc, it->rect, s);
    }
    RECT bar = L(52, 21, 53, 33);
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

static void paint_game(HDC dc)
{
    section(dc, T(T_SECTION_GAME), 112);
    RECT panel = L(28, 132, LW - 28, 208);
    fill(dc, panel, C_PANEL);
    frame(dc, panel, C_EDGE);
    int right = LW - 42 - 124 - 14;
    RECT glyph = L(38, 144, 70, 176);
    if (app.game_ok) {
        WCHAR version[160];
        text(dc, f_status, C_GOOD, L"a", glyph, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_body, C_CREAM, app.game, L(78, 146, right, 168), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        if (app.game_version[0]) {
            wsprintfW(version, T(T_VERSION_KNOWN), app.game_version);
            text(dc, f_small, C_DIM, version, L(78, 170, right, 190), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            text(dc, f_small, C_WARN, T(T_VERSION_UNKNOWN), L(78, 169, right, 204), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
        }
    } else if (app.detecting) {
        text(dc, f_body, C_DIM, T(T_LOOKING), L(78, 146, right, 190), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        text(dc, f_bang, C_WARN, L"!", glyph, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_body, C_CREAM, T(T_NOT_FOUND), L(78, 140, right, 162), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_small, C_DIM, T(T_NOT_FOUND_HINT), L(78, 163, right, 204), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    }
    button(dc, item(ID_CHANGE, 0), T(app.game_ok ? T_CHANGE : T_FIND_GAME), !app.game_ok, f_button);
}

static void mod_warning(const Mod *mod, WCHAR *out)
{
    out[0] = 0;
    if (mod->dll_missing)
        wsprintfW(out, T(T_DLL_MISSING), mod->dll_name);
    else if (app.game_ok && app.game_version[0] && mod->game_version[0] &&
             !str_same_i(mod->game_version, app.game_version))
        wsprintfW(out, T(T_MADE_FOR), mod->game_version);
}

static void paint_mods(HDC dc)
{
    section(dc, T(T_SECTION_MODS), 222);
    RECT panel = L(28, 242, LW - 28, LIST_BOTTOM + 1);
    fill(dc, panel, C_PANEL);
    frame(dc, panel, C_EDGE);
    if (!app.mod_count) {
        text(dc, f_small, C_DIM, T(T_NO_MODS), inset(panel, S(20)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    int saved = SaveDC(dc);
    IntersectClipRect(dc, app.mod_list.left, app.mod_list.top, app.mod_list.right, app.mod_list.bottom);
    for (int i = 0; i < app.mod_count; i++) {
        const Mod *mod = &app.mods[i];
        int top = LIST_TOP + i * ROW - app.scroll;
        if (top + ROW < LIST_TOP || top > LIST_BOTTOM)
            continue;
        const Item *row = item(ID_MOD, i), *settings = item(ID_MOD_SETTINGS, i);
        int s = state(row), disabled = mod->dll_missing;
        int hot = !disabled && app.hover_param == i && app.press_id == ID_NONE &&
                  (app.hover_id == ID_MOD || app.hover_id == ID_MOD_SETTINGS);
        RECT whole = L(29, top, LW - 29, top + ROW);
        if (hot || (s & ST_PRESSED))
            fill(dc, whole, C_HOVER);
        if (i < app.mod_count - 1) {
            RECT rule = L(44, top + ROW - 1, LW - 44, top + ROW);
            rule.bottom = rule.top + px();
            fill(dc, rule, C_EDGE);
        }
        checkbox(dc, L(46, top + 17, 66, top + 37), mod->enabled, hot && app.hover_id == ID_MOD, disabled);

        int name_right = settings ? LW - 42 - 100 - 12 : LW - 42;
        RECT name = L(80, top + 9, name_right, top + 35);
        COLORREF ink = disabled ? C_MUTED : mod->enabled ? C_CREAM : C_DIM;
        text(dc, f_name, ink, LOCAL(mod->name), name, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (mod->version[0]) {
            RECT version = name;
            version.left += text_width(dc, f_name, LOCAL(mod->name)) + S(10);
            version.bottom -= S(3);
            if (version.left < version.right)
                text(dc, f_version, C_MUTED, mod->version, version, DT_LEFT | DT_BOTTOM | DT_SINGLELINE);
        }

        WCHAR warning[240];
        mod_warning(mod, warning);
        text(dc, f_small, disabled ? C_MUTED : C_DIM, LOCAL(mod->description),
             L(80, top + 37, LW - 42, warning[0] ? top + 55 : top + 74), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
        if (warning[0])
            text(dc, f_small, C_WARN, warning, L(80, top + 54, LW - 42, top + 73), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        button(dc, settings, T(T_SETTINGS), 0, f_button);
        if (s & ST_FOCUS)
            frame(dc, inset(whole, S(3)), C_DIM);
    }
    RestoreDC(dc, saved);

    if (app.scroll_max > 0) {
        int track = LIST_BOTTOM - LIST_TOP, content = app.mod_count * ROW;
        int thumb = track * track / content, at = LIST_TOP + (track - thumb) * app.scroll / app.scroll_max;
        fill(dc, L(LW - 35, at + 4, LW - 32, at + thumb - 4), C_GOLD_DARK);
    }
}

static void paint_footer(HDC dc)
{
    const WCHAR *status = app.status;
    int kind = app.status_kind;
    if (!status[0] && !app.game_ok && !app.detecting && !app.launching) {
        status = T(T_NEED_GAME);
        kind = STATUS_INFO;
    }
    COLORREF ink = kind == STATUS_ERROR ? C_BAD : kind == STATUS_WARN ? C_WARN : C_DIM;
    text(dc, f_small, ink, status, L(32, 480, LW - 28 - 200 - 20, 516), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    link(dc, item(ID_OPEN_LOG, 0), T(T_OPEN_LOG));
    link(dc, item(ID_OPEN_MODS, 0), T(T_OPEN_MODS));
    button(dc, item(ID_PLAY, 0), T(app.launching ? T_STARTING : T_PLAY), 1, f_play);
}

static void paint_chooser(HDC dc)
{
    int top, height;
    chooser_box(&top, &height);
    ornate(dc, L(70, top, LW - 70, top + height), C_OVERLAY);
    text(dc, f_panel_title, C_GOLD, T(T_CHOOSE_TITLE), L(94, top + 18, LW - 94, top + 48), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    text(dc, f_small, C_DIM, T(app.chooser_hint), L(94, top + 50, LW - 94, top + 72), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    int y = top + 84;
    if (!app.choice_count)
        text(dc, f_small, C_DIM, T(app.detecting ? T_LOOKING : T_CHOOSE_NONE), L(94, y, LW - 94, y + 42),
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    for (int i = 0; i < app.choice_count; i++) {
        const Item *it = item(ID_INSTALL, i);
        int s = state(it), current = app.game_ok && str_same_i(app.choices[i], app.game);
        RECT row = it->rect;
        if (s & (ST_HOVER | ST_PRESSED))
            fill(dc, row, C_HOVER);
        frame(dc, row, (s & ST_HOVER) ? C_GOLD_MID : C_EDGE);
        if (current)
            text(dc, f_check, C_GOOD, L"a", L(94, y + i * 46 + 10, 116, y + i * 46 + 32), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        text(dc, f_body, C_CREAM, app.choices[i], L(124, y + i * 46, LW - 98, y + i * 46 + 42),
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        focus_ring(dc, row, s);
    }
    y += chooser_rows() * 46 + 6;
    if (app.chooser_error[0]) {
        text(dc, f_small, C_WARN, app.chooser_error, L(94, y, LW - 94, y + 36), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
        y += 40;
    }
    text(dc, f_small, C_MUTED, T(T_DROP_TIP), L(94, y, LW - 94, y + 36), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    button(dc, item(ID_BROWSE, 0), T(T_BROWSE), 0, f_button);
    button(dc, item(ID_CANCEL, 0), T(T_CANCEL), 0, f_button);
}

static void resolution_text(int w, int h, WCHAR *out)
{
    if (!w || !h)
        wsprintfW(out, T(T_DESKTOP_RES), app.desktop_w, app.desktop_h);
    else
        wsprintfW(out, T(T_RES_VALUE), w, h);
}

static void paint_settings(HDC dc)
{
    const Mod *mod = &app.mods[app.settings_mod];
    int top, height;
    settings_box(&top, &height);
    ornate(dc, L(50, top, LW - 50, top + height), C_OVERLAY);
    text(dc, f_panel_title, C_GOLD, LOCAL(mod->name), L(74, top + 18, LW - 74, top + 48), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    text(dc, f_small, C_DIM, T(T_SETTINGS_OF), L(74, top + 50, LW - 74, top + 70), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT rule = L(74, top + 82, LW - 74, top + 82);
    rule.bottom = rule.top + px();
    fill(dc, rule, C_EDGE);

    int y = top + 96;
    for (int o = 0; o < mod->option_count; o++) {
        const ModOption *option = &mod->options[o];
        if (option->type == OPTION_TOGGLE) {
            const Item *it = item(ID_TOGGLE, o);
            int s = state(it);
            if (s & (ST_HOVER | ST_PRESSED))
                fill(dc, it->rect, C_HOVER);
            checkbox(dc, L(76, y + 10, 96, y + 30), app.value_a[o], s & ST_HOVER, 0);
            text(dc, f_body, C_CREAM, LOCAL(option->label), L(110, y + 8, LW - 76, y + 31), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            text(dc, f_small, C_DIM, LOCAL(option->hint), L(110, y + 32, LW - 76, y + 70), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
            focus_ring(dc, it->rect, s);
        } else if (option->type == OPTION_HOTKEYS) {
            text(dc, f_body, C_CREAM, LOCAL(option->label), L(76, y + 8, LW - 74 - 140, y + 40),
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            text(dc, f_small, C_DIM, LOCAL(option->hint), L(76, y + 40, LW - 76, y + 76), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
            button(dc, item(ID_HK_OPEN, o), T(T_CHANGE_KEYS), 0, f_button);
        } else {
            WCHAR value[80];
            const Item *box = item(ID_CYCLE, o);
            int s = state(box);
            text(dc, f_body, C_CREAM, LOCAL(option->label), L(76, y + 6, LW - 74 - 280, y + 40), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            arrow(dc, item(ID_PREV, o), L"3");
            arrow(dc, item(ID_NEXT, o), L"4");
            fill(dc, box->rect, HEX(0x0A0D11));
            RECT edge_top = box->rect, edge_bottom = box->rect;
            edge_top.bottom = edge_top.top + px();
            edge_bottom.top = edge_bottom.bottom - px();
            fill(dc, edge_top, (s & (ST_HOVER | ST_FOCUS)) ? C_GOLD : C_GOLD_MID);
            fill(dc, edge_bottom, (s & (ST_HOVER | ST_FOCUS)) ? C_GOLD : C_GOLD_MID);
            resolution_text(app.value_a[o], app.value_b[o], value);
            text(dc, f_body, C_CREAM, value, box->rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            focus_ring(dc, box->rect, s);
            text(dc, f_small, C_DIM, LOCAL(option->hint), L(76, y + 48, LW - 76, y + 86), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
        }
        y += option_height(option);
    }
    link(dc, item(ID_DEFAULTS, 0), T(T_DEFAULTS));
    button(dc, item(ID_CANCEL, 0), T(T_CANCEL), 0, f_button);
    button(dc, item(ID_SAVE, 0), T(T_SAVE), 1, f_button);
}

/* ---- The key editor ------------------------------------------------------------------------ */

static int key_changed(const Hotkey *h)
{
    return h->code != h->def_code || (h->code && h->mods != h->def_mods);
}

static void paint_hotkey_row(HDC dc, int i, int top)
{
    const Hotkey *h = &app.hk[i];
    const Item *row = item(ID_HK_KEY, i), *reset = item(ID_HK_RESET, i), *clear = item(ID_HK_CLEAR, i);
    int busy = app.hk_capture == i || app.hk_pending == i;
    int hot = app.hover_param == i && (app.hover_id == ID_HK_KEY || app.hover_id == ID_HK_RESET || app.hover_id == ID_HK_CLEAR);
    RECT whole = L(28, top, LW - 36, top + HK_ROW);
    if (hot || busy)
        fill(dc, whole, C_HOVER);
    text(dc, f_body, key_changed(h) ? C_CREAM : C_DIM, LOCAL(h->label), L(40, top, HK_KEY_LEFT - 14, top + HK_ROW),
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
    ornate(dc, L(16, HK_TOP, LW - 16, HK_BOTTOM), C_OVERLAY);
    text(dc, f_panel_title, C_GOLD, T(T_HK_TITLE), L(36, HK_TOP + 12, 360, HK_TOP + 42), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    link(dc, item(ID_HK_SHEET, 0), T(T_HK_SHEET));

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
    text(dc, f_small, C_DIM, T(T_HK_HELP), L(36, HK_TOP + 48, LW - 32, HK_TOP + 84), DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL);
    RECT rule = L(36, HK_LIST_TOP - 4, LW - 36, HK_LIST_TOP - 4);
    rule.bottom = rule.top + px();
    fill(dc, rule, C_EDGE);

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
        RECT head = L(36, top + 8, LW - 44, top + HK_HEAD);
        SetTextCharacterExtra(dc, S(1));
        text(dc, f_section, C_GOLD, name, head, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SetTextCharacterExtra(dc, 0);
        int w = text_width(dc, f_section, name) + lstrlenW(name) * S(1);
        int y = (head.top + head.bottom) / 2;
        RECT line = {head.left + w + S(8), y, head.right, y + px()};
        fill(dc, line, C_EDGE);
    }
    RestoreDC(dc, saved);
    if (app.hk_scroll_max > 0) {
        int track = HK_LIST_BOTTOM - HK_LIST_TOP, content = track + app.hk_scroll_max;
        int thumb = track * track / content;
        if (thumb < 24)
            thumb = 24;
        int at = HK_LIST_TOP + (track - thumb) * app.hk_scroll / app.hk_scroll_max;
        fill(dc, L(LW - 33, at + 2, LW - 30, at + thumb - 2), C_GOLD_DARK);
    }
    RECT under = L(36, HK_LIST_BOTTOM + 2, LW - 36, HK_LIST_BOTTOM + 2);
    under.bottom = under.top + px();
    fill(dc, under, C_EDGE);

    WCHAR info[400];
    COLORREF ink;
    hotkey_info(info, &ink);
    int info_top = HK_LIST_BOTTOM + 6;
    text(dc, f_small, ink, info, L(36, info_top, LW - 32, info_top + (app.hk_pending >= 0 ? 32 : 56)),
         DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);
    button(dc, item(ID_HK_SWAP, 0), T(T_HK_SWAP), 0, f_button);
    button(dc, item(ID_HK_TAKE, 0), T(T_HK_TAKE), 0, f_button);
    button(dc, item(ID_HK_KEEP, 0), T(T_HK_KEEP), 0, f_button);

    const Item *box = item(ID_HK_PRESET, 0);
    arrow(dc, item(ID_HK_PRESET_PREV, 0), L"3");
    arrow(dc, item(ID_HK_PRESET_NEXT, 0), L"4");
    int s = state(box);
    fill(dc, box->rect, HEX(0x0A0D11));
    RECT edge_top = box->rect, edge_bottom = box->rect;
    edge_top.bottom = edge_top.top + px();
    edge_bottom.top = edge_bottom.bottom - px();
    fill(dc, edge_top, (s & (ST_HOVER | ST_FOCUS)) ? C_GOLD : C_GOLD_MID);
    fill(dc, edge_bottom, (s & (ST_HOVER | ST_FOCUS)) ? C_GOLD : C_GOLD_MID);
    if (app.hk_preset_count)
        text(dc, f_small, C_CREAM, LOCAL(app.hk_presets[app.hk_preset].name), inset(box->rect, S(6)),
             DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    focus_ring(dc, box->rect, s);
    button(dc, item(ID_HK_APPLY, 0), T(T_HK_APPLY), 0, f_button);
    button(dc, item(ID_CANCEL, 0), T(T_CANCEL), 0, f_button);
    button(dc, item(ID_SAVE, 0), T(T_SAVE), 1, f_button);
}

void ui_paint(HDC dc, DWORD *pixels, int width, int height)
{
    SetBkMode(dc, TRANSPARENT);
    paint_frame(dc, width, height);
    paint_game(dc);
    paint_mods(dc);
    paint_footer(dc);
    if (app.overlay != OVERLAY_NONE) {
        GdiFlush();
        darken(pixels, width * height);
        if (app.overlay == OVERLAY_CHOOSER)
            paint_chooser(dc);
        else if (app.overlay == OVERLAY_HOTKEYS)
            paint_hotkeys(dc);
        else
            paint_settings(dc);
    }
    paint_caption(dc);
}
