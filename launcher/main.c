/*
 * ModManager.exe: the window, its input, and what each control does.
 *
 * On start the launcher reads ModManager.ini (game folder, which mods are ticked, language),
 * scans mods\ and, in the background, looks for the game (game.c), so the chooser can offer
 * every copy it found. A hidden --no-detect argument skips that search, for testing.
 */
#include "launcher.h"
#include <objbase.h>
#include <shellapi.h>

App app;

#define WM_APP_DETECTED (WM_APP + 1)
#define WM_APP_LAUNCHED (WM_APP + 2)

static HDC back_dc;
static HBITMAP back_bitmap;
static DWORD *back_pixels;
static int back_width, back_height, tracking_mouse;
static int return_focus_id, return_focus_param;

static WCHAR detected[MAX_INSTALLS][MAX_PATH];
static int detected_count;

static const WCHAR *launch_dlls[MAX_MODS];
static int launch_mods[MAX_MODS], launch_count;
static WotrError launch_error;

/* ---- ModManager.ini ------------------------------------------------------------------------ */

/* Starts the file as UTF-16, so the *ProfileStringW functions keep any path as it is. 0 when
 * the value was not written (save_failed says so). */
static int ini_write(const WCHAR *section, const WCHAR *key, const WCHAR *value)
{
    if (!path_is_file(app.ini)) {
        HANDLE file = CreateFileW(app.ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            static const BYTE bom[2] = {0xFF, 0xFE};
            DWORD written;
            WriteFile(file, bom, 2, &written, NULL);
            CloseHandle(file);
        }
    }
    return WritePrivateProfileStringW(section, key, value, app.ini) != 0;
}

/* ---- State changes ------------------------------------------------------------------------- */

static void redraw(void)
{
    ui_layout();
    InvalidateRect(app.window, NULL, FALSE);
}

static void set_status(int kind, const WCHAR *text)
{
    str_copy(app.status, text, 400);
    app.status_kind = kind;
    app.status_log[0] = 0;
}

/* A setting could not be written to file (a read-only folder, such as one under Program Files
 * for a manager that runs as the user): the change is not kept, and the player is told. */
static void save_failed(const WCHAR *file)
{
    WCHAR text[400];
    wsprintfW(text, T(T_ERR_SAVE), file);
    set_status(STATUS_ERROR, text);
}

static void open_overlay(int overlay)
{
    app.drop_id = ID_NONE;
    if (app.overlay == OVERLAY_NONE) {
        return_focus_id = app.focus_id;
        return_focus_param = app.focus_param;
    }
    app.overlay = overlay;
    app.focus_id = ID_NONE;
    app.press_id = ID_NONE;
}

static void close_overlay(void)
{
    app.drop_id = ID_NONE;
    app.overlay = OVERLAY_NONE;
    app.focus_id = return_focus_id;
    app.focus_param = return_focus_param;
    app.press_id = ID_NONE;
}

static void use_game(const WCHAR *folder)
{
    str_copy(app.game, folder, MAX_PATH);
    app.game_ok = game_check(folder) == GAME_OK;
    app.game_version[0] = 0;
    if (app.game_ok)
        game_identify(folder, app.game_version, 24);
    app.status[0] = 0;
    app.status_log[0] = 0;
    if (!ini_write(L"Game", L"Folder", app.game))
        save_failed(app.ini);       /* the folder is used now, and asked for again next time */
}

/* The chooser lists the current folder first, then the others in list. */
static void open_chooser(WCHAR (*list)[MAX_PATH], int count, int hint, int with_current)
{
    app.choice_count = 0;
    if (with_current && app.game_ok)
        str_copy(app.choices[app.choice_count++], app.game, MAX_PATH);
    for (int i = 0; i < count && app.choice_count < MAX_INSTALLS; i++)
        if (!(with_current && app.game_ok && str_same_i(list[i], app.game)))
            str_copy(app.choices[app.choice_count++], list[i], MAX_PATH);
    app.chooser_hint = hint;
    app.chooser_error[0] = 0;
    open_overlay(OVERLAY_CHOOSER);
}

/* A folder or file the player picked or dropped. */
static void picked(const WCHAR *path)
{
    WCHAR list[MAX_INSTALLS][MAX_PATH];
    int reason, count = game_find_from(path, list, MAX_INSTALLS, &reason);
    if (count == 1) {
        use_game(list[0]);
        if (app.overlay == OVERLAY_CHOOSER)
            close_overlay();
    } else if (count > 1) {
        open_chooser(list, count, T_CHOOSE_SEVERAL, 0);
    } else {
        const WCHAR *message = T(reason == GAME_NO_DATA ? T_PICKED_NO_DATA : T_PICKED_NO_GAME);
        if (app.overlay == OVERLAY_CHOOSER)
            str_copy(app.chooser_error, message, 256);
        else
            set_status(STATUS_WARN, message);
    }
}

static void browse(void)
{
    WCHAR path[MAX_PATH];
    if (shell_pick_folder(app.window, T(T_PICK_TITLE), app.game_ok ? app.game : NULL, path))
        picked(path);
}

static DWORD WINAPI detect_thread(void *unused)
{
    (void)unused;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    detected_count = game_detect(detected, MAX_INSTALLS);
    PostMessageW(app.window, WM_APP_DETECTED, 0, 0);
    return 0;
}

static void detection_done(void)
{
    app.detecting = 0;
    app.found_count = detected_count;
    for (int i = 0; i < detected_count; i++)
        str_copy(app.found[i], detected[i], MAX_PATH);
    if (app.overlay == OVERLAY_CHOOSER && app.chooser_hint == T_CHOOSE_HINT) {
        open_chooser(app.found, app.found_count, T_CHOOSE_HINT, 1);
    } else if (!app.game_ok && app.overlay == OVERLAY_NONE) {
        if (app.found_count == 1)
            use_game(app.found[0]);
        else if (app.found_count > 1)
            open_chooser(app.found, app.found_count, T_CHOOSE_HINT, 0);
    }
}

/* ---- A mod's page and its settings --------------------------------------------------------- */

static void add_mode(int w, int h)
{
    for (int i = 0; i < app.mode_count; i++)
        if (app.mode_w[i] == w && app.mode_h[i] == h)
            return;
    if (app.mode_count < MAX_MODES) {
        app.mode_w[app.mode_count] = w;
        app.mode_h[app.mode_count] = h;
        app.mode_count++;
    }
}

/* Desktop first, then the primary monitor's modes from the largest. */
static void list_modes(void)
{
    DEVMODEW mode = {0};
    mode.dmSize = sizeof mode;
    app.mode_count = 0;
    app.desktop_w = GetSystemMetrics(SM_CXSCREEN);
    app.desktop_h = GetSystemMetrics(SM_CYSCREEN);
    if (EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &mode)) {
        app.desktop_w = mode.dmPelsWidth;
        app.desktop_h = mode.dmPelsHeight;
    }
    add_mode(0, 0);
    /* The desktop's own size is already the first entry. */
    for (DWORD i = 0; EnumDisplaySettingsW(NULL, i, &mode); i++)
        if (mode.dmPelsWidth >= 800 && mode.dmPelsHeight >= 600 && mode.dmBitsPerPel >= 32 &&
            !((int)mode.dmPelsWidth == app.desktop_w && (int)mode.dmPelsHeight == app.desktop_h))
            add_mode(mode.dmPelsWidth, mode.dmPelsHeight);
    for (int i = 2; i < app.mode_count; i++)
        for (int j = i; j > 1; j--) {
            int a = app.mode_w[j - 1] * 10000 + app.mode_h[j - 1], b = app.mode_w[j] * 10000 + app.mode_h[j];
            if (a >= b)
                break;
            int w = app.mode_w[j], h = app.mode_h[j];
            app.mode_w[j] = app.mode_w[j - 1];
            app.mode_h[j] = app.mode_h[j - 1];
            app.mode_w[j - 1] = w;
            app.mode_h[j - 1] = h;
        }
}

/* An option of the open page as its .ini has it. */
static void load_option(int o)
{
    const Mod *mod = &app.mods[app.page];
    option_read(mod, &mod->options[o], &app.value_a[o], &app.value_b[o]);
    if (mod->options[o].type == OPTION_RESOLUTION) {
        if (!app.value_a[o] || !app.value_b[o])
            app.value_a[o] = app.value_b[o] = 0;
        add_mode(app.value_a[o], app.value_b[o]);
    }
}

static void open_page(int m)
{
    const Mod *mod = &app.mods[m];
    if (app.page != m)
        app.page_scroll = 0;
    app.page = m;
    list_modes();
    for (int o = 0; o < mod->option_count; o++)
        load_option(o);
}

/* Each change is written to the mod's .ini at once. When it cannot be, the option shows what
 * the file still holds. */
static void save_option(int o)
{
    const Mod *mod = &app.mods[app.page];
    if (option_write(mod, &mod->options[o], app.value_a[o], app.value_b[o]))
        return;
    load_option(o);
    save_failed(mod->ini);
}

static void toggle_mod(int m)
{
    app.mods[m].enabled = !app.mods[m].enabled;
    if (!ini_write(L"Mods", app.mods[m].id, app.mods[m].enabled ? L"1" : L"0")) {
        app.mods[m].enabled = !app.mods[m].enabled;
        save_failed(app.ini);
    }
}

static void settings_defaults(void)
{
    const Mod *mod = &app.mods[app.page];
    for (int o = 0; o < mod->option_count; o++) {
        const ModOption *option = &mod->options[o];
        app.value_a[o] = option->type == OPTION_TOGGLE   ? option->fallback != 0
                         : option->type == OPTION_CHOICE ? option->fallback
                                                         : 0;
        app.value_b[o] = 0;
        save_option(o);
    }
}

/* ---- Dropdown lists: a resolution, a choice and the key editor's preset -------------------- */

/* The list opens with the current entry highlighted, in the middle of the rows shown. */
static void hotkeys_preset(int entry);

/* The key editor's presets, then Custom when the keys are the player's own or were. */
static int preset_entries(void)
{
    int custom = app.hk_has_custom || hk_current_preset() == app.hk_preset_count;
    return app.hk_preset_count + custom;
}

static void open_drop(int id, int param)
{
    app.drop_id = id;
    app.drop_param = param;
    const ModOption *option = id == ID_CHOICE ? &app.mods[app.page].options[param] : NULL;
    app.drop_count = !option                          ? preset_entries()
                     : option->type == OPTION_CHOICE ? option->choice_count
                                                     : app.mode_count;
    app.drop_hot = ui_drop_current();
    app.drop_scroll = app.drop_hot - DROP_ROWS / 2;
}

static void drop_pick(int i)
{
    if (i < 0 || i >= app.drop_count)
        return;
    if (app.drop_id == ID_CHOICE) {
        const ModOption *option = &app.mods[app.page].options[app.drop_param];
        if (option->type == OPTION_CHOICE) {
            app.value_a[app.drop_param] = option->choice_value[i];
        } else {
            app.value_a[app.drop_param] = app.mode_w[i];
            app.value_b[app.drop_param] = app.mode_h[i];
        }
        save_option(app.drop_param);
    } else if (app.drop_id == ID_HK_PRESET) {
        hotkeys_preset(i);
    }
    app.drop_id = ID_NONE;
}

/* The keys while a list is open: they move its highlight, pick, or close it. */
static void drop_key(WPARAM key)
{
    int hot = app.drop_hot;
    switch (key) {
    case VK_UP:
        hot--;
        break;
    case VK_DOWN:
        hot++;
        break;
    case VK_PRIOR:
        hot -= DROP_ROWS - 1;
        break;
    case VK_NEXT:
        hot += DROP_ROWS - 1;
        break;
    case VK_HOME:
        hot = 0;
        break;
    case VK_END:
        hot = app.drop_count - 1;
        break;
    case VK_RETURN:
    case VK_SPACE:
        drop_pick(app.drop_hot);
        app.show_focus = 1;
        redraw();
        return;
    case VK_ESCAPE:
    case VK_TAB:
        app.drop_id = ID_NONE;
        app.show_focus = 1;
        redraw();
        return;
    default:
        return;
    }
    if (hot >= app.drop_count)
        hot = app.drop_count - 1;
    if (hot < 0)
        hot = 0;
    app.drop_hot = hot;
    ui_reveal(ID_DROP_ITEM, hot);
    redraw();
}

/* ---- The key editor ------------------------------------------------------------------------ */

/* The note under the list says what the last preset, import or export did; once a key is
 * changed by hand that is no longer so, and the note goes (key_edited). */
static int action_note;

static void open_hotkeys(int o)
{
    const Mod *mod = &app.mods[app.page];
    app.hk_option = o;
    action_note = 0;
    hk_open(mod, &mod->options[o]);
    open_overlay(OVERLAY_HOTKEYS);
    app.focus_id = ID_HK_SEARCH;
    app.focus_param = 0;
}

static void close_hotkeys(void)
{
    app.hk_capture = app.hk_pending = -1;
    close_overlay();
    app.focus_id = ID_HK_OPEN;
    app.focus_param = app.hk_option;
}

static void hotkeys_save(void)
{
    if (hk_save()) {
        close_hotkeys();
        return;
    }
    wsprintfW(app.hk_note, T(T_HK_SAVE_FAILED), app.hk_ini);
    app.hk_note_kind = STATUS_ERROR;
}

/* A pick in the preset list takes effect at once. Leaving the player's own keys keeps them, so
 * the list's Custom entry brings them back. */
static void hotkeys_preset(int entry)
{
    int now = hk_current_preset();
    if (entry == now)
        return;
    if (now == app.hk_preset_count)
        hk_keep_custom();
    app.hk_capture = app.hk_pending = -1;
    action_note = 1;
    if (entry >= app.hk_preset_count) {
        hk_restore_custom();
        str_copy(app.hk_note, T(T_HK_CUSTOM_BACK), 320);
        app.hk_note_kind = STATUS_INFO;
        return;
    }
    const HkPreset *preset = &app.hk_presets[entry];
    hk_apply_preset(entry);
    wsprintfW(app.hk_note, T(T_HK_PRESET_DONE), LOCAL(preset->name));
    if (LOCAL(preset->note)[0]) {
        str_append(app.hk_note, L" ", 320);
        str_append(app.hk_note, LOCAL(preset->note), 320);
    }
    app.hk_note_kind = STATUS_INFO;
}

static void key_edited(void)
{
    if (action_note)
        app.hk_note[0] = 0;
    action_note = 0;
}

/* A file's name without its folder, short enough for the note under the list. */
static void file_name(const WCHAR *path, WCHAR *out, int cap)
{
    const WCHAR *name = path;
    for (const WCHAR *c = path; *c; c++)
        if (*c == '\\' || *c == '/')
            name = c + 1;
    str_copy(out, name, cap);
}

/* Import and export go through the Windows file dialogs; like a preset, an import reaches the
 * game only when the keys are saved. */
static void hotkeys_import(void)
{
    WCHAR path[MAX_PATH], name[96];
    app.hk_capture = app.hk_pending = -1;
    if (!shell_pick_file(app.window, 0, T(T_HK_FILE_TYPE), L"ini", NULL, path))
        return;
    file_name(path, name, 96);
    action_note = 1;
    int set = hk_import(path);
    if (set < 0) {
        wsprintfW(app.hk_note, T(T_HK_IMPORT_FAILED), name);
        app.hk_note_kind = STATUS_WARN;
        return;
    }
    wsprintfW(app.hk_note, T(T_HK_IMPORTED), name, set);
    app.hk_note_kind = STATUS_INFO;
}

static void hotkeys_export(void)
{
    WCHAR path[MAX_PATH], name[96];
    app.hk_capture = app.hk_pending = -1;
    if (!shell_pick_file(app.window, 1, T(T_HK_FILE_TYPE), L"ini", L"Hotkeys.ini", path))
        return;
    action_note = 1;
    if (!hk_export(path)) {
        wsprintfW(app.hk_note, T(T_HK_EXPORT_FAILED), path);
        app.hk_note_kind = STATUS_ERROR;
        return;
    }
    file_name(path, name, 96);
    wsprintfW(app.hk_note, T(T_HK_EXPORTED), name);
    app.hk_note_kind = STATUS_INFO;
}

/* A key was pressed for the key being set: take it, or ask when another key is in the way. */
static void hotkey_pressed(int code, unsigned mods)
{
    int i = app.hk_capture;
    app.hk_capture = -1;
    if (app.hk[i].code == code && app.hk[i].mods == mods)
        return;
    int other = hk_conflict(i, code, mods);
    if (other >= 0) {
        app.hk_pending = i;
        app.hk_pending_code = code;
        app.hk_pending_mods = mods;
        app.hk_other = other;
        app.focus_id = ID_HK_SWAP;
        app.focus_param = 0;
        return;
    }
    app.hk[i].code = code;
    app.hk[i].mods = mods;
    key_edited();
}

/* ID_HK_SWAP, ID_HK_TAKE or ID_HK_KEEP: what to do with the key in the way. */
static void hotkey_decide(int how)
{
    Hotkey *h = &app.hk[app.hk_pending], *other = &app.hk[app.hk_other];
    if (how == ID_HK_SWAP) {
        other->code = h->code;
        other->mods = h->mods;
    } else if (how == ID_HK_TAKE) {
        other->code = 0;
        other->mods = 0;
    }
    h->code = app.hk_pending_code;
    h->mods = app.hk_pending_mods;
    app.focus_id = ID_HK_KEY;
    app.focus_param = app.hk_pending;
    app.hk_pending = -1;
    key_edited();
}

/* WM_KEYDOWN / WM_SYSKEYDOWN while a key is being set. */
static void hotkey_capture(WPARAM vk, LPARAM lparam)
{
    if (vk == VK_ESCAPE) {
        app.hk_capture = -1;
        return;
    }
    if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN)
        return;     /* a modifier on its own: wait for the key it goes with */
    int code = hk_scan_code(vk, lparam);
    if (!code)
        return;
    int alt = GetKeyState(VK_MENU) < 0 || (lparam & (1 << 29));    /* the message's own Alt flag */
    unsigned mods = (GetKeyState(VK_CONTROL) < 0 ? 3 : 0) | (GetKeyState(VK_SHIFT) < 0 ? 12 : 0) | (alt ? 48 : 0);
    hotkey_pressed(code, mods);
}

static void hotkeys_scroll(int pixels)
{
    app.hk_scroll += pixels;
    redraw();
}

/* ---- Play ---------------------------------------------------------------------------------- */

static DWORD WINAPI launch_thread(void *unused)
{
    (void)unused;
    wotr_launch(app.game, launch_dlls, launch_count, NULL, &launch_error);
    PostMessageW(app.window, WM_APP_LAUNCHED, 0, 0);
    return 0;
}

static void play(void)
{
    if (!app.game_ok || app.launching)
        return;
    if (game_check(app.game) != GAME_OK) {
        app.game_ok = 0;
        set_status(STATUS_ERROR, T(T_ERR_NO_GAME));
        return;
    }
    if (game_running()) {
        set_status(STATUS_WARN, T(T_RUNNING));
        return;
    }
    launch_count = 0;
    for (int m = 0; m < app.mod_count; m++)
        if (app.mods[m].enabled && !app.mods[m].problem) {
            launch_dlls[launch_count] = app.mods[m].dll;
            launch_mods[launch_count++] = m;
        }
    app.status[0] = 0;
    app.status_log[0] = 0;
    app.launching = 1;
    HANDLE thread = CreateThread(NULL, 0, launch_thread, NULL, 0, NULL);
    if (thread)
        CloseHandle(thread);
    else
        app.launching = 0;
}

static void launch_done(void)
{
    app.launching = 0;
    if (launch_error.result == WOTR_OK || app.close_after_launch) {
        DestroyWindow(app.window);
        return;
    }
    WCHAR text[400];
    const Mod *mod = launch_error.mod >= 0 ? &app.mods[launch_mods[launch_error.mod]] : NULL;
    switch (launch_error.result) {
    case WOTR_NO_GAME:
        str_copy(text, T(T_ERR_NO_GAME), 400);
        break;
    case WOTR_START_FAILED:
        wsprintfW(text, T(T_ERR_START), launch_error.code);
        break;
    case WOTR_MOD_FAILED:
    case WOTR_MOD_MISSING:
    case WOTR_MOD_TIMEOUT:
        if (mod) {
            wsprintfW(text, T(launch_error.result == WOTR_MOD_TIMEOUT ? T_ERR_MOD_TIMEOUT : T_ERR_MOD),
                      LOCAL(mod->name));
            break;
        }
        /* fall through */
    default:
        wsprintfW(text, T(T_ERR_PREPARE), launch_error.code);
        break;
    }
    set_status(STATUS_ERROR, text);
    if (mod && (launch_error.result == WOTR_MOD_FAILED || launch_error.result == WOTR_MOD_TIMEOUT) &&
        path_is_file(mod->log))
        str_copy(app.status_log, mod->log, MAX_PATH);
}

/* ---- What the controls do ------------------------------------------------------------------ */

static const Item *find_item(int id, int param)
{
    for (int i = 0; i < app.item_count; i++)
        if (app.items[i].id == id && app.items[i].param == param)
            return &app.items[i];
    return NULL;
}

static void activate(int id, int param)
{
    const Item *it = find_item(id, param);
    if (!it || (it->flags & ITEM_DISABLED))
        return;
    if (app.launching && id != ID_MINIMIZE && id != ID_CLOSE)
        return;
    switch (id) {
    case ID_LANG:
        lang = param;
        if (!ini_write(L"Interface", L"Language", lang ? L"ru" : L"en"))
            save_failed(app.ini);   /* the language changes for now all the same */
        SetWindowTextW(app.window, T(T_WINDOW_TITLE));
        break;
    case ID_MINIMIZE:
        ShowWindow(app.window, SW_MINIMIZE);
        return;
    case ID_CLOSE:
        PostMessageW(app.window, WM_CLOSE, 0, 0);
        return;
    case ID_CHANGE:
        if (!app.game_ok && !app.detecting && !app.found_count)
            browse();
        else
            open_chooser(app.found, app.found_count, T_CHOOSE_HINT, 1);
        break;
    case ID_NAV_GAME:
        app.page = PAGE_GAME;
        break;
    case ID_MOD:
        toggle_mod(param);
        break;
    case ID_MOD_ENABLE:
        toggle_mod(app.page);
        break;
    case ID_MOD_PAGE:
        open_page(param);
        break;
    case ID_MOD_FOLDER:
        shell_open(app.mods[app.page].dir);
        break;
    case ID_OPEN_MODS:
        CreateDirectoryW(app.mods_dir, NULL);
        shell_open(app.mods_dir);
        break;
    case ID_OPEN_LOG:
        shell_open(app.status_log);
        break;
    case ID_PLAY:
        play();
        break;
    case ID_INSTALL:
        use_game(app.choices[param]);
        close_overlay();
        break;
    case ID_BROWSE:
        browse();
        break;
    case ID_CANCEL:
    case ID_BACKDROP:
        if (app.overlay == OVERLAY_HOTKEYS)
            close_hotkeys();
        else
            close_overlay();
        break;
    case ID_TOGGLE:
        app.value_a[param] = !app.value_a[param];
        save_option(param);
        break;
    case ID_CHOICE:
    case ID_HK_PRESET:
        open_drop(id, param);
        break;
    case ID_DROP_ITEM:
        drop_pick(param);
        break;
    case ID_DROP_BACK:
        app.drop_id = ID_NONE;
        break;
    case ID_DEFAULTS:
        settings_defaults();
        break;
    case ID_SAVE:
        hotkeys_save();
        break;
    case ID_HK_OPEN:
        open_hotkeys(param);
        break;
    case ID_HK_SEARCH:
        break;
    case ID_HK_SHEET:
        hk_cheat_sheet();
        break;
    case ID_HK_IMPORT:
        hotkeys_import();
        break;
    case ID_HK_EXPORT:
        hotkeys_export();
        break;
    case ID_HK_KEY:
        app.hk_capture = param;
        app.hk_pending = -1;
        break;
    case ID_HK_RESET:
        app.hk[param].code = app.hk[param].def_code;
        app.hk[param].mods = app.hk[param].def_mods;
        key_edited();
        break;
    case ID_HK_CLEAR:
        app.hk[param].code = 0;
        app.hk[param].mods = 0;
        key_edited();
        break;
    case ID_HK_SWAP:
    case ID_HK_TAKE:
    case ID_HK_KEEP:
        if (app.hk_pending >= 0)
            hotkey_decide(id);
        break;
    }
    redraw();
}

/* ---- Mouse and keyboard -------------------------------------------------------------------- */

static const Item *hit(int x, int y)
{
    POINT p = {x, y};
    for (int i = app.item_count - 1; i >= 0; i--) {
        const RECT *r = &app.items[i].rect;
        if (p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom)
            return &app.items[i];
    }
    return NULL;
}

static int clickable(const Item *it)
{
    return it && it->id != ID_PANEL && it->id != ID_BACKDROP && it->id != ID_DROP_BACK && !(it->flags & ITEM_DISABLED);
}

/* In an open list the pointer moves the highlight, which the keys move too. */
static void set_hover(const Item *it)
{
    int id = it ? it->id : ID_NONE, param = it ? it->param : 0;
    if (id != app.hover_id || param != app.hover_param) {
        app.hover_id = id;
        app.hover_param = param;
        if (id == ID_DROP_ITEM)
            app.drop_hot = param;
        InvalidateRect(app.window, NULL, FALSE);
    }
}

static void move_focus(int step)
{
    int order[MAX_ITEMS], count = 0, at = -1;
    for (int i = 0; i < app.item_count; i++)
        if ((app.items[i].flags & ITEM_FOCUSABLE) && !(app.items[i].flags & ITEM_DISABLED)) {
            if (app.items[i].id == app.focus_id && app.items[i].param == app.focus_param)
                at = count;
            order[count++] = i;
        }
    if (!count)
        return;
    at = at < 0 ? (step > 0 ? 0 : count - 1) : (at + step + count) % count;
    const Item *it = &app.items[order[at]];
    app.focus_id = it->id;
    app.focus_param = it->param;
    app.show_focus = 1;
    ui_reveal(it->id, it->param);
    redraw();
}

/* Keys for the search box and the key editor; 1 when the key was used. */
static int hotkeys_key(WPARAM key)
{
    int searching = app.focus_id == ID_HK_SEARCH;
    switch (key) {
    case VK_ESCAPE:
        if (app.hk_pending >= 0) {
            app.focus_id = ID_HK_KEY;
            app.focus_param = app.hk_pending;
            app.hk_pending = -1;
        } else if (searching && app.hk_search[0]) {
            app.hk_search[0] = 0;
        } else {
            close_hotkeys();
        }
        redraw();
        return 1;
    case VK_BACK:
        if (!searching)
            return 0;
        if (app.hk_search[0]) {
            app.hk_search[lstrlenW(app.hk_search) - 1] = 0;
            app.hk_scroll = 0;
            redraw();
        }
        return 1;
    case VK_SPACE:
    case VK_LEFT:
    case VK_RIGHT:
        return searching;       /* a space is typed (WM_CHAR); the arrows have nothing to move */
    case VK_RETURN:
        if (!searching)
            return 0;
        move_focus(1);          /* to the first key that matches */
        return 1;
    case VK_PRIOR:
    case VK_NEXT:
        hotkeys_scroll((key == VK_PRIOR ? -1 : 1) * 260);
        return 1;
    }
    return 0;
}

static void key_down(WPARAM key)
{
    int shift = GetKeyState(VK_SHIFT) < 0;
    if (app.drop_id != ID_NONE) {
        drop_key(key);
        return;
    }
    if (app.overlay == OVERLAY_HOTKEYS && hotkeys_key(key))
        return;
    switch (key) {
    case VK_TAB:
        move_focus(shift ? -1 : 1);
        break;
    case VK_UP:
        move_focus(-1);
        break;
    case VK_DOWN:
        move_focus(1);
        break;
    case VK_LEFT:
    case VK_RIGHT:
        move_focus(key == VK_LEFT ? -1 : 1);
        break;
    case VK_SPACE:
    case VK_RETURN:
        if (app.focus_id != ID_NONE && find_item(app.focus_id, app.focus_param))
            activate(app.focus_id, app.focus_param);
        else if (key == VK_RETURN && app.overlay == OVERLAY_NONE)
            activate(ID_PLAY, 0);
        else if (key == VK_RETURN && app.overlay == OVERLAY_HOTKEYS)
            activate(ID_SAVE, 0);
        break;
    case VK_ESCAPE:
        if (app.overlay != OVERLAY_NONE) {
            close_overlay();
            redraw();
        }
        break;
    }
}

/* ---- The window ---------------------------------------------------------------------------- */

static int window_dpi(HWND window)
{
    typedef UINT(WINAPI * GetDpiForWindowFn)(HWND);
    static GetDpiForWindowFn get_dpi;
    static int looked;
    if (!looked) {
        looked = 1;
        get_dpi = (GetDpiForWindowFn)(void *)GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForWindow");
    }
    UINT dpi = get_dpi ? get_dpi(window) : 0;
    return dpi ? (int)dpi : 96;
}

static void back_buffer(int width, int height)
{
    if (back_dc && width == back_width && height == back_height)
        return;
    if (back_dc) {
        DeleteDC(back_dc);
        DeleteObject(back_bitmap);
    }
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    back_dc = CreateCompatibleDC(NULL);
    back_bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&back_pixels, NULL, 0);
    SelectObject(back_dc, back_bitmap);
    back_width = width;
    back_height = height;
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(window, &ps);
        RECT client;
        GetClientRect(window, &client);
        back_buffer(client.right, client.bottom);
        ui_paint(back_dc, back_pixels, client.right, client.bottom);
        BitBlt(dc, 0, 0, client.right, client.bottom, back_dc, 0, 0, SRCCOPY);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST: {
        LRESULT where = DefWindowProcW(window, message, wparam, lparam);
        POINT p = {(short)LOWORD(lparam), (short)HIWORD(lparam)};
        ScreenToClient(window, &p);
        const Item *it = hit(p.x, p.y);
        if (where == HTCLIENT && ui_drag_area(p.x, p.y) && (!it || it->id == ID_BACKDROP))
            return HTCAPTION;
        return where;
    }
    case WM_NCMOUSEMOVE:
        set_hover(NULL);
        break;
    case WM_MOUSEMOVE: {
        if (!tracking_mouse) {
            TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, window, 0};
            tracking_mouse = TrackMouseEvent(&track);
        }
        set_hover(hit((short)LOWORD(lparam), (short)HIWORD(lparam)));
        return 0;
    }
    case WM_MOUSELEAVE:
        tracking_mouse = 0;
        set_hover(NULL);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lparam) == HTCLIENT) {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(window, &p);
            SetCursor(LoadCursorW(NULL, clickable(hit(p.x, p.y)) ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: {
        const Item *it = hit((short)LOWORD(lparam), (short)HIWORD(lparam));
        if (it && it->id == ID_DROP_BACK) {
            app.drop_id = ID_NONE;      /* a click outside an open list only closes it */
            redraw();
            return 0;
        }
        if (app.overlay == OVERLAY_HOTKEYS) {
            int deciding = it && (it->id == ID_HK_SWAP || it->id == ID_HK_TAKE || it->id == ID_HK_KEEP);
            if (app.hk_capture >= 0 || (app.hk_pending >= 0 && !deciding)) {
                app.hk_capture = app.hk_pending = -1;
                redraw();
                it = hit((short)LOWORD(lparam), (short)HIWORD(lparam));
            }
        }
        if (it && it->id != ID_PANEL && !(it->flags & ITEM_DISABLED)) {
            app.press_id = it->id;
            app.press_param = it->param;
            if (it->flags & ITEM_FOCUSABLE) {
                app.focus_id = it->id;
                app.focus_param = it->param;
            }
            app.show_focus = 0;
            SetCapture(window);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int id = app.press_id, param = app.press_param;
        if (id == ID_NONE)
            return 0;
        app.press_id = ID_NONE;
        ReleaseCapture();
        const Item *it = hit((short)LOWORD(lparam), (short)HIWORD(lparam));
        if (it && it->id == ID_DROP_ITEM && id == ID_DROP_ITEM)
            activate(id, it->param);    /* pressed on one entry of a list, let go on another */
        else if (it && it->id == id && it->param == param)
            activate(id, param);
        else
            InvalidateRect(window, NULL, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (app.press_id != ID_NONE) {
            app.press_id = ID_NONE;
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL: {
        /* The list or page under the pointer scrolls. */
        POINT p = {(short)LOWORD(lparam), (short)HIWORD(lparam)};
        int delta = (short)HIWORD(wparam);
        ScreenToClient(window, &p);
        if (app.drop_id != ID_NONE) {
            app.drop_scroll -= delta * 3 / WHEEL_DELTA;
            redraw();
            set_hover(hit(p.x, p.y));
        } else if (app.overlay == OVERLAY_HOTKEYS) {
            hotkeys_scroll(-delta * 78 / WHEEL_DELTA);
        } else if (app.overlay == OVERLAY_NONE) {
            if (p.x >= app.mod_list.left && p.x < app.mod_list.right && p.y >= app.mod_list.top &&
                p.y < app.mod_list.bottom)
                app.scroll -= delta * 48 / WHEEL_DELTA;
            else if (app.page != PAGE_GAME)
                app.page_scroll -= delta * ui_scale(64) / WHEEL_DELTA;
            redraw();
        }
        return 0;
    }
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (app.overlay == OVERLAY_HOTKEYS && app.hk_capture >= 0) {
            hotkey_capture(wparam, lparam);
            redraw();
            return 0;
        }
        if (message == WM_SYSKEYDOWN)
            break;
        key_down(wparam);
        return 0;
    case WM_CHAR:
    case WM_SYSCHAR:
        if (app.overlay == OVERLAY_HOTKEYS && app.hk_capture < 0 && message == WM_CHAR &&
            app.focus_id == ID_HK_SEARCH && wparam >= 32 && wparam != 127) {
            int n = lstrlenW(app.hk_search);
            if (n < (int)(sizeof app.hk_search / sizeof app.hk_search[0]) - 1) {
                app.hk_search[n] = (WCHAR)wparam;
                app.hk_search[n + 1] = 0;
                app.hk_scroll = 0;
                redraw();
            }
            return 0;
        }
        if (app.overlay == OVERLAY_HOTKEYS && app.hk_capture >= 0)
            return 0;   /* the key that was just set */
        break;
    case WM_DROPFILES: {
        WCHAR path[MAX_PATH];
        HDROP drop = (HDROP)wparam;
        UINT got = DragQueryFileW(drop, 0, path, MAX_PATH);
        DragFinish(drop);
        if (got && !app.launching) {
            if (app.overlay == OVERLAY_HOTKEYS)
                close_hotkeys();
            picked(path);
            redraw();
        }
        return 0;
    }
    case WM_APP_DETECTED:
        detection_done();
        redraw();
        return 0;
    case WM_APP_LAUNCHED:
        launch_done();
        if (IsWindow(window))
            redraw();
        return 0;
    case WM_DPICHANGED: {
        const RECT *suggested = (const RECT *)lparam;
        int width, height;
        app.dpi = HIWORD(wparam);
        ui_fonts();
        ui_window_size(&width, &height);
        SetWindowPos(window, NULL, suggested->left, suggested->top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
        redraw();
        return 0;
    }
    case WM_CLOSE:
        /* The launch thread owns a half-started game until it runs or is closed; quitting now
         * would leave Rings.exe suspended. The window goes, and launch_done quits. */
        if (app.launching) {
            app.close_after_launch = 1;
            ShowWindow(window, SW_HIDE);
            return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

/* ---- Start --------------------------------------------------------------------------------- */

static void load_state(void)
{
    WCHAR value[MAX_PATH];
    GetModuleFileNameW(NULL, app.exe_dir, MAX_PATH);
    path_parent(app.exe_dir);
    path_join(app.ini, app.exe_dir, L"ModManager.ini");
    path_join(app.mods_dir, app.exe_dir, L"mods");

    GetPrivateProfileStringW(L"Interface", L"Language", L"", value, 8, app.ini);
    lang = str_same_i(value, L"ru") ? 1 : str_same_i(value, L"en") ? 0 : text_system_lang();

    app.page = PAGE_GAME;
    app.mod_count = mods_scan(app.mods_dir, app.mods, MAX_MODS);
    for (int m = 0; m < app.mod_count; m++)
        app.mods[m].enabled = GetPrivateProfileIntW(L"Mods", app.mods[m].id, 1, app.ini) != 0;

    GetPrivateProfileStringW(L"Game", L"Folder", L"", value, MAX_PATH, app.ini);
    if (value[0] && game_check(value) == GAME_OK) {
        str_copy(app.game, value, MAX_PATH);
        app.game_ok = 1;
        game_identify(app.game, app.game_version, 24);
    }
}

void __cdecl start(void)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    load_state();

    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof wc;
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    /* The icon in launcher.rc, at the system's sizes: large for the taskbar and Alt+Tab, small
     * wherever Windows shows the window's icon small. */
    wc.hIcon = LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON),
                          GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    wc.hIconSm = LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                            GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"WarOfTheRingModManager";
    RegisterClassExW(&wc);

    app.window = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_ACCEPTFILES, wc.lpszClassName, T(T_WINDOW_TITLE),
                                 WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX, 0, 0, 100, 100, NULL, NULL, instance, NULL);
    if (!app.window)
        ExitProcess(1);
    app.dpi = window_dpi(app.window);
    ui_fonts();

    RECT area;
    int width, height;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    ui_window_size(&width, &height);
    SetWindowPos(app.window, NULL, area.left + (area.right - area.left - width) / 2,
                 area.top + (area.bottom - area.top - height) / 2, width, height, SWP_NOZORDER);
    DragAcceptFiles(app.window, TRUE);

    if (!str_contains_i(GetCommandLineW(), L"--no-detect")) {
        app.detecting = 1;
        HANDLE thread = CreateThread(NULL, 0, detect_thread, NULL, 0, NULL);
        if (thread)
            CloseHandle(thread);
        else
            app.detecting = 0;
    }

    ui_layout();
    ShowWindow(app.window, SW_SHOW);
    UpdateWindow(app.window);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ExitProcess(0);
}
