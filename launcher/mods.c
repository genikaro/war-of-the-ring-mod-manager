/*
 * The mods: one folder per mod under mods\ next to the exe, each with a mod.json:
 *
 *   id/name/description/version   name and description: a string or {"en": ..., "ru": ...}
 *   game.version                  the Rings.exe build the mod was made for
 *   dll, settings                 the DLL and its .ini, both in the mod's folder
 *   options                       the settings on the mod's page, each one of:
 *     {"type": "toggle", "section", "key", "default", "label", "hint"}
 *     {"type": "resolution", "section", "width", "height", "label", "hint"}   0 x 0 = desktop
 *     {"type": "choice", "section", "key", "default", "choices", "label", "hint"}
 *         choices: [{"value": 0, "label": ...}, ...], a dropdown; the value picked is written
 *     {"type": "hotkeys", "keys", "label", "hint"}   keys: the mod's hotkeys.json (hotkeys.c)
 *     each with an optional "group": the heading it goes under, shared by the options after it
 *   features                      what the mod does, on its page: [{"title", "text"}, ...]
 *
 * Every text may be a string or {"en": ..., "ru": ...}.
 *
 * A folder with a mod.json that cannot be read, is not valid JSON or names no dll is still
 * listed, with the reason, and cannot be ticked. A folder without a mod.json is not a mod.
 *
 * A mod's log is its DLL's name with .log, next to the DLL.
 */
#include "launcher.h"

static char json_text[65536];

/* A string, or an object of strings by language: English, then Russian (English if missing). */
static void local_text(const Json *value, WCHAR *en, WCHAR *ru, int cap)
{
    en[0] = ru[0] = 0;
    if (!value)
        return;
    if (value->type == JSON_STRING) {
        json_wstr(value, en, cap);
        return;
    }
    if (!json_wstr(json_get(value, "en"), en, cap) && value->type == JSON_OBJECT && value->child)
        json_wstr(value->child, en, cap);
    json_wstr(json_get(value, "ru"), ru, cap);
}

static void read_options(Mod *mod, const Json *list)
{
    if (!list || list->type != JSON_ARRAY)
        return;
    for (const Json *item = list->child; item && mod->option_count < MAX_OPTIONS; item = item->next) {
        ModOption *o = &mod->options[mod->option_count];
        WCHAR type[24] = L"";
        json_wstr(json_get(item, "type"), type, 24);
        if (str_same_i(type, L"hotkeys")) {
            o->type = OPTION_HOTKEYS;
            if (!json_wstr(json_get(item, "keys"), o->file, 64))
                str_copy(o->file, L"hotkeys.json", 64);
        } else if (!json_wstr(json_get(item, "section"), o->section, 48)) {
            continue;
        } else if (str_same_i(type, L"toggle")) {
            o->type = OPTION_TOGGLE;
            if (!json_wstr(json_get(item, "key"), o->key, 48))
                continue;
            o->fallback = json_int(json_get(item, "default"), 0);
        } else if (str_same_i(type, L"choice")) {
            o->type = OPTION_CHOICE;
            if (!json_wstr(json_get(item, "key"), o->key, 48))
                continue;
            o->fallback = json_int(json_get(item, "default"), 0);
            const Json *list = json_get(item, "choices");
            o->choice_count = 0;
            for (const Json *c = list && list->type == JSON_ARRAY ? list->child : NULL;
                 c && o->choice_count < MAX_CHOICES; c = c->next) {
                int n = o->choice_count++;
                o->choice_value[n] = json_int(json_get(c, "value"), n);
                local_text(json_get(c, "label"), o->choice_label[n][0], o->choice_label[n][1], 64);
            }
            if (!o->choice_count)
                continue;
        } else if (str_same_i(type, L"resolution")) {
            o->type = OPTION_RESOLUTION;
            if (!json_wstr(json_get(item, "width"), o->key, 48) ||
                !json_wstr(json_get(item, "height"), o->key2, 48))
                continue;
        } else {
            continue;   /* a kind of option this launcher does not know yet */
        }
        local_text(json_get(item, "label"), o->label[0], o->label[1], 96);
        local_text(json_get(item, "hint"), o->hint[0], o->hint[1], 240);
        local_text(json_get(item, "group"), o->group[0], o->group[1], 48);
        if (!o->label[0][0])
            str_copy(o->label[0], o->type == OPTION_HOTKEYS ? o->file : o->key, 96);
        mod->option_count++;
    }
}

static void read_features(Mod *mod, const Json *list)
{
    if (!list || list->type != JSON_ARRAY)
        return;
    for (const Json *item = list->child; item && mod->feature_count < MAX_FEATURES; item = item->next) {
        ModFeature *f = &mod->features[mod->feature_count];
        local_text(json_get(item, "title"), f->title[0], f->title[1], 80);
        local_text(json_get(item, "text"), f->text[0], f->text[1], 320);
        if (f->title[0][0] || f->text[0][0])
            mod->feature_count++;
    }
}

static int read_mod(Mod *mod, const WCHAR *mods_dir, const WCHAR *folder)
{
    WCHAR manifest[MAX_PATH];
    path_join(mod->dir, mods_dir, folder);
    path_join(manifest, mod->dir, L"mod.json");
    if (!path_is_file(manifest))
        return 0;
    str_copy(mod->id, folder, 64);
    str_copy(mod->name[0], folder, 96);
    int length = read_file(manifest, json_text, sizeof json_text);
    if (length < 0) {
        mod->problem = MOD_UNREADABLE;
        return 1;
    }
    Json *root = json_parse(json_text, length, &mod->problem_line);
    if (!root || root->type != JSON_OBJECT) {
        mod->problem = MOD_BAD_JSON;
        if (root)
            mod->problem_line = 1;      /* valid JSON, but not an object */
        return 1;
    }

    local_text(json_get(root, "name"), mod->name[0], mod->name[1], 96);
    if (!mod->name[0][0])
        str_copy(mod->name[0], folder, 96);
    local_text(json_get(root, "description"), mod->description[0], mod->description[1], 400);
    json_wstr(json_get(root, "version"), mod->version, 24);
    json_wstr(json_get(json_get(root, "game"), "version"), mod->game_version, 24);
    read_features(mod, json_get(root, "features"));

    if (!json_wstr(json_get(root, "dll"), mod->dll_name, 64) || !mod->dll_name[0]) {
        mod->problem = MOD_NO_DLL;
        return 1;
    }
    path_join(mod->dll, mod->dir, mod->dll_name);
    if (!path_is_file(mod->dll))
        mod->problem = MOD_DLL_MISSING;
    str_copy(mod->log, mod->dll, MAX_PATH);
    if (str_ends_with_i(mod->log, L".dll"))
        mod->log[lstrlenW(mod->log) - 4] = 0;
    str_append(mod->log, L".log", MAX_PATH);

    WCHAR settings[64];
    if (json_wstr(json_get(root, "settings"), settings, 64))
        path_join(mod->ini, mod->dir, settings);
    if (mod->ini[0])
        read_options(mod, json_get(root, "options"));
    return 1;
}

int mods_scan(const WCHAR *mods_dir, Mod *mods, int max)
{
    WCHAR pattern[MAX_PATH];
    WIN32_FIND_DATAW entry;
    path_join(pattern, mods_dir, L"*");
    HANDLE find = FindFirstFileW(pattern, &entry);
    if (find == INVALID_HANDLE_VALUE)
        return 0;
    int count = 0;
    do {
        if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || entry.cFileName[0] == '.')
            continue;
        Mod *mod = &mods[count];
        for (unsigned i = 0; i < sizeof *mod; i++)
            ((char *)mod)[i] = 0;
        if (read_mod(mod, mods_dir, entry.cFileName))
            count++;
    } while (count < max && FindNextFileW(find, &entry));
    FindClose(find);
    return count;
}

void option_read(const Mod *mod, const ModOption *option, int *a, int *b)
{
    if (option->type == OPTION_HOTKEYS) {
        *a = *b = 0;            /* the key editor keeps its own file */
    } else if (option->type == OPTION_TOGGLE) {
        *a = GetPrivateProfileIntW(option->section, option->key, option->fallback, mod->ini) ? 1 : 0;
        *b = 0;
    } else if (option->type == OPTION_CHOICE) {
        *a = (int)GetPrivateProfileIntW(option->section, option->key, option->fallback, mod->ini);
        if (option_choice(option, *a) < 0)
            *a = option->fallback;      /* a value the list does not have shows the default */
        *b = 0;
    } else {
        *a = GetPrivateProfileIntW(option->section, option->key, 0, mod->ini);
        *b = GetPrivateProfileIntW(option->section, option->key2, 0, mod->ini);
    }
}

static int write_int(const WCHAR *section, const WCHAR *key, int value, const WCHAR *ini)
{
    WCHAR text[16];
    wsprintfW(text, L"%d", value);
    return WritePrivateProfileStringW(section, key, text, ini) != 0;
}

int option_choice(const ModOption *option, int value)
{
    for (int i = 0; i < option->choice_count; i++)
        if (option->choice_value[i] == value)
            return i;
    return -1;
}

int option_write(const Mod *mod, const ModOption *option, int a, int b)
{
    if (option->type == OPTION_HOTKEYS)
        return 1;               /* the key editor saves its own file */
    if (!write_int(option->section, option->key, a, mod->ini))
        return 0;
    return option->type != OPTION_RESOLUTION || write_int(option->section, option->key2, b, mod->ini);
}
