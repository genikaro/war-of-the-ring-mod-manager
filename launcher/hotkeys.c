/*
 * The key editor's data: a mod's hotkeys.json (every key the game lets players change, with its
 * group, names, conflict rule and default), the keys being edited, and Hotkeys.ini.
 *
 * hotkeys.json:
 *   settings     the file the keys are written to, in the mod's folder ("Hotkeys.ini")
 *   groups       [{"id", "name"}], in the order the editor lists them
 *   presets      [{"name", "note", "keys": {"GUARD": "G", ...}}]; keys not listed get their
 *                default; the note, if any, is said under the list when the preset is used
 *   keys         [{"id", "name", "group", "letter", "friends", "default", "label", "hint"}]
 *
 * Keys are written as in tools/dik.h ("Ctrl+Q", "NUMPAD5", "" for no key). Hotkeys.ini lists the
 * keys that differ from the defaults, under [Keys], in the order of hotkeys.json; The One Patch
 * writes the same file the same way when the game saves a profile's keys. Export writes the
 * editor's keys to a file of the same format, and import reads one.
 *
 * Two keys may share a key only when each one's letter is in the other's friends (the game's
 * Hotkeys.lqr rule). The game's own defaults break it in a few places, so the editor asks
 * instead of refusing.
 */
#include "launcher.h"
#include "../tools/dik.h"

static char file_text[1 << 18];

static void local_text(const Json *value, WCHAR *en, WCHAR *ru, int cap)
{
    en[0] = ru[0] = 0;
    if (!value)
        return;
    if (value->type == JSON_STRING) {
        json_wstr(value, en, cap);
        return;
    }
    json_wstr(json_get(value, "en"), en, cap);
    json_wstr(json_get(value, "ru"), ru, cap);
}

static void copy_ascii(char *dst, const char *src, int cap)
{
    int i = 0;
    for (; src && src[i] && i < cap - 1; i++)
        dst[i] = src[i];
    dst[i] = 0;
}

static int find_key(const char *name, int len)
{
    for (int i = 0; i < app.hk_count; i++)
        if (dik_is(name, len, app.hk[i].name))
            return i;
    return -1;
}

static int find_group(const char *id, char ids[][32])
{
    for (int g = 0; g < app.hk_group_count; g++)
        if (lstrcmpA(ids[g], id) == 0)
            return g;
    return -1;
}

static int parse_key(const Json *value, int *code, unsigned *mods)
{
    *code = 0;
    *mods = 0;
    return value && value->type == JSON_STRING && dik_parse(value->string, code, mods);
}

static int load_json(const WCHAR *path)
{
    static char group_ids[MAX_HK_GROUPS][32];
    int length = read_file(path, file_text, sizeof file_text);
    Json *root = length > 0 ? json_parse(file_text, length) : NULL;
    if (!root || root->type != JSON_OBJECT)
        return 0;

    app.hk_group_count = 0;
    const Json *groups = json_get(root, "groups");
    for (const Json *g = groups ? groups->child : NULL; g && app.hk_group_count < MAX_HK_GROUPS; g = g->next) {
        const Json *id = json_get(g, "id");
        if (!id || id->type != JSON_STRING)
            continue;
        copy_ascii(group_ids[app.hk_group_count], id->string, 32);
        local_text(json_get(g, "name"), app.hk_group[app.hk_group_count][0], app.hk_group[app.hk_group_count][1], 64);
        app.hk_group_count++;
    }

    app.hk_count = 0;
    const Json *keys = json_get(root, "keys");
    for (const Json *k = keys ? keys->child : NULL; k && app.hk_count < MAX_HOTKEYS; k = k->next) {
        Hotkey *h = &app.hk[app.hk_count];
        const Json *name = json_get(k, "name"), *group = json_get(k, "group"), *letter = json_get(k, "letter");
        if (!name || name->type != JSON_STRING || !group || group->type != JSON_STRING)
            continue;
        h->id = json_int(json_get(k, "id"), -1);
        h->group = find_group(group->string, group_ids);
        if (h->id < 0 || h->group < 0 || !parse_key(json_get(k, "default"), &h->def_code, &h->def_mods))
            continue;
        copy_ascii(h->name, name->string, sizeof h->name);
        h->letter = letter && letter->type == JSON_STRING ? letter->string[0] : 0;
        const Json *friends = json_get(k, "friends");
        copy_ascii(h->friends, friends && friends->type == JSON_STRING ? friends->string : "", sizeof h->friends);
        local_text(json_get(k, "label"), h->label[0], h->label[1], 64);
        local_text(json_get(k, "hint"), h->hint[0], h->hint[1], 260);
        if (!h->label[0][0])
            utf8_to_wide(h->name, h->label[0], 64);
        h->code = h->def_code;
        h->mods = h->def_mods;
        app.hk_count++;
    }

    app.hk_preset_count = 0;
    const Json *presets = json_get(root, "presets");
    for (const Json *p = presets ? presets->child : NULL; p && app.hk_preset_count < MAX_HK_PRESETS; p = p->next) {
        HkPreset *preset = &app.hk_presets[app.hk_preset_count];
        local_text(json_get(p, "name"), preset->name[0], preset->name[1], 64);
        local_text(json_get(p, "note"), preset->note[0], preset->note[1], 160);
        preset->count = 0;
        const Json *list = json_get(p, "keys");
        for (const Json *m = list ? list->child : NULL; m && preset->count < MAX_HK_PRESET_KEYS; m = m->next) {
            int index = m->key ? find_key(m->key, lstrlenA(m->key)) : -1, code;
            unsigned mods;
            if (index < 0 || !parse_key(m, &code, &mods))
                continue;
            preset->key[preset->count] = (short)index;
            preset->code[preset->count] = code;
            preset->mods[preset->count] = mods;
            preset->count++;
        }
        app.hk_preset_count++;
    }

    WCHAR settings[64] = L"Hotkeys.ini";
    json_wstr(json_get(root, "settings"), settings, 64);
    str_copy(app.hk_ini, path, MAX_PATH);
    path_parent(app.hk_ini);
    str_copy(app.hk_sheet, app.hk_ini, MAX_PATH);
    path_join(app.hk_ini, app.hk_ini, settings);
    path_join(app.hk_sheet, app.hk_sheet, L"Hotkeys.html");
    return app.hk_count > 0;
}

/* The [Keys] of a Hotkeys.ini over the keys as they are; the number of keys it set. */
static int read_keys(const WCHAR *path)
{
    static WCHAR section[32768];
    int got = GetPrivateProfileSectionW(L"Keys", section, 32768, path), set = 0;
    for (WCHAR *line = section; line < section + got && *line; line += lstrlenW(line) + 1) {
        char text[160];
        int n = 0;
        for (; line[n] && n < 159; n++)
            text[n] = line[n] < 128 ? (char)line[n] : '?';
        text[n] = 0;
        char *eq = text;
        while (*eq && *eq != '=')
            eq++;
        int len = (int)(eq - text);
        while (len > 0 && (text[len - 1] == ' ' || text[len - 1] == '\t'))
            len--;
        int index = *eq == '=' ? find_key(text, len) : -1, code;
        unsigned mods;
        if (index >= 0 && dik_parse(eq + 1, &code, &mods)) {
            app.hk[index].code = code;
            app.hk[index].mods = mods;
            set++;
        }
    }
    return set;
}

static void reset_keys(void)
{
    for (int i = 0; i < app.hk_count; i++) {
        app.hk[i].code = app.hk[i].def_code;
        app.hk[i].mods = app.hk[i].def_mods;
    }
}

/* The keys of the most recently saved profile in the game's PlayerProfiles; 0 if there is none. */
static int load_profile(WCHAR *profile_name, int cap)
{
    if (!app.game_ok)
        return 0;
    WCHAR pattern[MAX_PATH], best[MAX_PATH] = L"";
    WIN32_FIND_DATAW entry;
    FILETIME newest = {0, 0};
    path_join(pattern, app.game, L"PlayerProfiles\\*.wrp");
    HANDLE find = FindFirstFileW(pattern, &entry);
    if (find == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && CompareFileTime(&entry.ftLastWriteTime, &newest) > 0) {
            newest = entry.ftLastWriteTime;
            str_copy(best, entry.cFileName, MAX_PATH);
        }
    } while (FindNextFileW(find, &entry));
    FindClose(find);
    if (!best[0])
        return 0;

    WCHAR path[MAX_PATH];
    path_join(path, app.game, L"PlayerProfiles");
    path_join(path, path, best);
    int length = read_file(path, file_text, sizeof file_text);
    static const char magic[8] = {'L', 'I', 'Q', 'D', 'P', 'L', 'R', 'P'};
    if (length < 0x107)
        return 0;
    for (int i = 0; i < 8; i++)
        if (file_text[i] != magic[i])
            return 0;
    DWORD count = *(const DWORD *)(file_text + 0x103);
    if (count > 1024 || 0x107 + count * 12 > (DWORD)length)
        return 0;
    for (int i = 0; i < app.hk_count; i++) {
        if ((DWORD)app.hk[i].id >= count)
            continue;
        const int *e = (const int *)(file_text + 0x107 + app.hk[i].id * 12);
        if (e[0] && !dik_by_code(e[0]))
            continue;       /* a code the game's own table has but DirectInput does not; keep the default */
        app.hk[i].code = e[0];
        app.hk[i].mods = e[0] ? (unsigned)e[1] : 0;
    }

    /* "profileDude.wrp" -> "Dude" */
    WCHAR *name = best;
    if (lstrlenW(name) > 7) {
        WCHAR head[8];
        str_copy(head, name, 8);
        if (str_same_i(head, L"profile"))
            name += 7;
    }
    str_copy(profile_name, name, cap);
    if (str_ends_with_i(profile_name, L".wrp"))
        profile_name[lstrlenW(profile_name) - 4] = 0;
    return 1;
}

int hk_open(const Mod *mod, const ModOption *option)
{
    WCHAR path[MAX_PATH];
    path_join(path, mod->dir, option->file[0] ? option->file : L"hotkeys.json");
    app.hk_capture = app.hk_pending = app.hk_other = -1;
    app.hk_scroll = 0;
    app.hk_search[0] = 0;
    app.hk_note[0] = 0;
    app.hk_note_kind = STATUS_INFO;
    app.hk_has_custom = 0;
    if (!load_json(path)) {
        app.hk_count = app.hk_group_count = app.hk_preset_count = 0;
        str_copy(app.hk_note, T(T_HK_NO_DATA), 320);
        app.hk_note_kind = STATUS_WARN;
        return 0;
    }
    WCHAR profile[64];
    if (path_is_file(app.hk_ini)) {
        read_keys(app.hk_ini);
    } else if (load_profile(profile, 64)) {
        wsprintfW(app.hk_note, T(T_HK_FROM_PROFILE), profile);
    } else {
        str_copy(app.hk_note, T(T_HK_FROM_GAME), 320);
    }
    if (hk_current_preset() == app.hk_preset_count)
        hk_keep_custom();
    return 1;
}

/* The editor's keys in the format of Hotkeys.ini, under a first comment line of its own. */
static int write_keys(const WCHAR *path, const char *first_line)
{
    static char text[16384];
    int n = wsprintfA(text, "; %s\r\n"
                            "; Only keys that differ from the game's are listed; empty = no key.\r\n"
                            "[Keys]\r\n", first_line);
    for (int i = 0; i < app.hk_count && n < (int)sizeof text - 128; i++) {
        const Hotkey *h = &app.hk[i];
        if (h->code == h->def_code && (h->mods == h->def_mods || !h->code))
            continue;
        char key[48];
        dik_format(h->code, h->mods, 0, key, sizeof key);
        n += wsprintfA(text + n, "%s=%s\r\n", h->name, key);
    }
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    DWORD written;
    int ok = WriteFile(file, text, n, &written, NULL) && written == (DWORD)n;
    CloseHandle(file);
    return ok;
}

int hk_save(void)
{
    return write_keys(app.hk_ini, "Keys for The One Patch, written by the mod manager and the game.");
}

int hk_export(const WCHAR *path)
{
    return write_keys(path, "Keys for The One Patch, exported from the mod manager. Import them in its key editor.");
}

/* A file with a [Keys] section, even an empty one, is a keys file: every key goes back to the
 * game's, then the file's are set. */
int hk_import(const WCHAR *path)
{
    static WCHAR names[4096];
    int got = GetPrivateProfileSectionNamesW(names, 4096, path), found = 0;
    for (WCHAR *name = names; name < names + got && *name; name += lstrlenW(name) + 1)
        if (str_same_i(name, L"Keys"))
            found = 1;
    if (!found)
        return -1;
    reset_keys();
    return read_keys(path);
}

void hk_apply_preset(int preset)
{
    reset_keys();
    if (preset < 0 || preset >= app.hk_preset_count)
        return;
    const HkPreset *p = &app.hk_presets[preset];
    for (int k = 0; k < p->count; k++) {
        app.hk[p->key[k]].code = p->code[k];
        app.hk[p->key[k]].mods = p->mods[k];
    }
}

/* A key's modifiers count only when it has a key, as in Hotkeys.ini. */
static int same_key(int code, unsigned mods, int other_code, unsigned other_mods)
{
    return code == other_code && (!code || mods == other_mods);
}

static int preset_matches(int preset)
{
    static int code[MAX_HOTKEYS];
    static unsigned mods[MAX_HOTKEYS];
    for (int i = 0; i < app.hk_count; i++) {
        code[i] = app.hk[i].def_code;
        mods[i] = app.hk[i].def_mods;
    }
    const HkPreset *p = &app.hk_presets[preset];
    for (int k = 0; k < p->count; k++) {
        code[p->key[k]] = p->code[k];
        mods[p->key[k]] = p->mods[k];
    }
    for (int i = 0; i < app.hk_count; i++)
        if (!same_key(app.hk[i].code, app.hk[i].mods, code[i], mods[i]))
            return 0;
    return 1;
}

/* Worked out from the keys each time, so any change to a key shows at once as Custom. */
int hk_current_preset(void)
{
    for (int p = 0; p < app.hk_preset_count; p++)
        if (preset_matches(p))
            return p;
    return app.hk_preset_count;
}

void hk_keep_custom(void)
{
    for (int i = 0; i < app.hk_count; i++) {
        app.hk_custom_code[i] = app.hk[i].code;
        app.hk_custom_mods[i] = app.hk[i].mods;
    }
    app.hk_has_custom = 1;
}

void hk_restore_custom(void)
{
    if (!app.hk_has_custom)
        return;
    for (int i = 0; i < app.hk_count; i++) {
        app.hk[i].code = app.hk_custom_code[i];
        app.hk[i].mods = app.hk_custom_mods[i];
    }
}

static int has_letter(const char *list, char letter)
{
    for (; *list; list++)
        if (*list == letter)
            return 1;
    return 0;
}

static int may_share(const Hotkey *a, const Hotkey *b)
{
    return has_letter(a->friends, b->letter) && has_letter(b->friends, a->letter);
}

int hk_conflict(int index, int code, unsigned mods)
{
    for (int j = 0; j < app.hk_count; j++)
        if (j != index && dik_same_press(code, mods, app.hk[j].code, app.hk[j].mods) &&
            !may_share(&app.hk[index], &app.hk[j]))
            return j;
    return -1;
}

int hk_clashes(int index)
{
    return hk_conflict(index, app.hk[index].code, app.hk[index].mods);
}

void hk_key_text(int code, unsigned mods, WCHAR *out, int cap)
{
    char text[64];
    dik_format(code, mods, 1, text, sizeof text);
    if (!text[0]) {
        str_copy(out, T(T_HK_NONE), cap);
        return;
    }
    utf8_to_wide(text, out, cap);
}

/* The search is in the key's name, its group's name, or is the key itself ("F1", "Ctrl+Q"). */
int hk_matches(int index, const WCHAR *search)
{
    if (!search[0])
        return 1;
    const Hotkey *h = &app.hk[index];
    if (str_contains_i(LOCAL(h->label), search) || str_contains_i(LOCAL(app.hk_group[h->group]), search))
        return 1;
    WCHAR key[64];
    hk_key_text(h->code, h->mods, key, 64);
    return h->code && str_same_i(key, search);
}

int hk_scan_code(WPARAM vk, LPARAM lparam)
{
    if (vk == VK_PAUSE)
        return 0xC5;        /* Pause comes as Num Lock's scan code, and Num Lock as Pause's */
    if (vk == VK_NUMLOCK)
        return 0x45;
    int code = (int)((lparam >> 16) & 0x7F) | (lparam & (1 << 24) ? 0x80 : 0);
    return dik_by_code(code) ? code : 0;
}

/* ---- The cheat sheet: a page with every key, to print or keep beside the game ------------- */

static int put(char *out, int n, int cap, const WCHAR *text)
{
    int got = WideCharToMultiByte(CP_UTF8, 0, text, -1, out + n, cap - n, NULL, NULL);
    return got > 0 ? n + got - 1 : n;
}

static int put_html(char *out, int n, int cap, const WCHAR *text)
{
    WCHAR one[2] = {0, 0};
    for (; *text && n < cap - 16; text++) {
        const WCHAR *s = *text == '<' ? L"&lt;" : *text == '>' ? L"&gt;" : *text == '&' ? L"&amp;" : NULL;
        if (!s) {
            one[0] = *text;
            s = one;
        }
        n = put(out, n, cap, s);
    }
    return n;
}

void hk_cheat_sheet(void)
{
    static char page[1 << 17];
    int cap = sizeof page, n = 0;
    n = put(page, n, cap, L"<!doctype html><html><head><meta charset=\"utf-8\"><title>");
    n = put_html(page, n, cap, T(T_HK_SHEET_TITLE));
    n = put(page, n, cap, L"</title><style>"
        L"body{font:13px 'Segoe UI',sans-serif;color:#1c1a16;margin:24px;columns:3 240px;column-gap:28px}"
        L"h1{column-span:all;font:600 22px 'Palatino Linotype',serif;margin:0 0 4px}"
        L"p{column-span:all;color:#6b6250;margin:0 0 16px}"
        L"section{break-inside:avoid;margin:0 0 14px}"
        L"h2{font:600 12px 'Segoe UI',sans-serif;letter-spacing:.08em;text-transform:uppercase;color:#8a6d2f;"
        L"border-bottom:1px solid #d9cba6;margin:0 0 4px;padding-bottom:2px}"
        L"div{display:flex;justify-content:space-between;gap:12px;padding:1px 0}"
        L"kbd{font:600 12px Consolas,monospace;white-space:nowrap}.none{color:#aaa}"
        L"@media print{body{margin:0}}</style></head><body><h1>");
    n = put_html(page, n, cap, T(T_HK_SHEET_TITLE));
    n = put(page, n, cap, L"</h1><p>");
    n = put_html(page, n, cap, T(T_HK_SHEET_NOTE));
    n = put(page, n, cap, L"</p>");
    for (int g = 0; g < app.hk_group_count && n < cap - 4096; g++) {
        int opened = 0;
        for (int i = 0; i < app.hk_count; i++) {
            const Hotkey *h = &app.hk[i];
            if (h->group != g)
                continue;
            if (!opened) {
                n = put(page, n, cap, L"<section><h2>");
                n = put_html(page, n, cap, LOCAL(app.hk_group[g]));
                n = put(page, n, cap, L"</h2>");
                opened = 1;
            }
            WCHAR key[64];
            hk_key_text(h->code, h->mods, key, 64);
            n = put(page, n, cap, L"<div><span>");
            n = put_html(page, n, cap, LOCAL(h->label));
            n = put(page, n, cap, h->code ? L"</span><kbd>" : L"</span><kbd class=\"none\">");
            n = put_html(page, n, cap, key);
            n = put(page, n, cap, L"</kbd></div>");
        }
        if (opened)
            n = put(page, n, cap, L"</section>");
    }
    n = put(page, n, cap, L"</body></html>");
    HANDLE file = CreateFileW(app.hk_sheet, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return;
    DWORD written;
    WriteFile(file, page, n, &written, NULL);
    CloseHandle(file);
    shell_open(app.hk_sheet);
}
