/*
 * ModManager.exe - the window players start: it finds the game folder, lists the mods with a
 * tick box each, edits a mod's settings and starts the game with the ticked mods (launch.c).
 *
 * Everything is drawn by hand with GDI in the game's dark and gold, and like the rest of the
 * project it uses no C runtime. The launcher keeps its own state in ModManager.ini next to the
 * exe; nothing in the game's folder is changed.
 */
#pragma once
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include "../loader/launch.h"

#define LANGS 2                 /* 0 = English, 1 = Russian */
#define MAX_MODS WOTR_MAX_MODS
#define MAX_OPTIONS 8
#define MAX_INSTALLS 8
#define MAX_MODES 40
#define MAX_ITEMS 96

/* ---- Strings (text.c) ------------------------------------------------------------------- */

enum {
    T_WINDOW_TITLE, T_TITLE, T_SUBTITLE, T_SECTION_GAME, T_SECTION_MODS,
    T_CHANGE, T_FIND_GAME, T_LOOKING, T_NOT_FOUND, T_NOT_FOUND_HINT,
    T_VERSION_KNOWN, T_VERSION_UNKNOWN,
    T_PLAY, T_STARTING, T_SETTINGS, T_OPEN_MODS, T_OPEN_LOG,
    T_NO_MODS, T_DLL_MISSING, T_MADE_FOR,
    T_CHOOSE_TITLE, T_CHOOSE_HINT, T_CHOOSE_NONE, T_CHOOSE_SEVERAL, T_BROWSE, T_CANCEL,
    T_DROP_TIP, T_PICK_TITLE, T_PICKED_NO_GAME, T_PICKED_NO_DATA,
    T_SETTINGS_OF, T_SAVE, T_DEFAULTS, T_DESKTOP_RES, T_RES_VALUE,
    T_NEED_GAME, T_RUNNING, T_ERR_NO_GAME, T_ERR_START, T_ERR_PREPARE, T_ERR_MOD,
    T_COUNT
};

extern int lang;
const WCHAR *T(int id);
int text_system_lang(void);

/* ---- Small helpers (util.c) ------------------------------------------------------------- */

void str_copy(WCHAR *dst, const WCHAR *src, int cap);
void str_append(WCHAR *dst, const WCHAR *src, int cap);
int str_contains_i(const WCHAR *haystack, const WCHAR *needle);
int str_ends_with_i(const WCHAR *s, const WCHAR *suffix);
int str_same_i(const WCHAR *a, const WCHAR *b);
void path_join(WCHAR *dst, const WCHAR *dir, const WCHAR *name);   /* dst holds MAX_PATH */
int path_parent(WCHAR *path);                                      /* 0 when at a root */
void path_trim(WCHAR *path);                                       /* drops a trailing \ */
int path_is_dir(const WCHAR *path);
int path_is_file(const WCHAR *path);
int read_file(const WCHAR *path, char *buffer, int cap);           /* bytes read, or -1 */
void utf8_to_wide(const char *text, WCHAR *out, int cap);

/* ---- JSON, enough for mod.json (json.c) ------------------------------------------------- */

enum { JSON_NULL, JSON_BOOL, JSON_NUMBER, JSON_STRING, JSON_ARRAY, JSON_OBJECT };

typedef struct Json Json;
struct Json {
    int type;
    int number;                 /* JSON_BOOL, JSON_NUMBER (integer part) */
    const char *string;         /* JSON_STRING, UTF-8 */
    const char *key;            /* set on members of an object */
    Json *child, *next;         /* JSON_ARRAY, JSON_OBJECT: first element; then the next one */
};

Json *json_parse(const char *text, int length);    /* NULL when it is not valid JSON */
Json *json_get(const Json *object, const char *key);
int json_int(const Json *value, int fallback);
int json_wstr(const Json *value, WCHAR *out, int cap);

/* ---- Mods (mods.c) ---------------------------------------------------------------------- */

typedef enum { OPTION_TOGGLE, OPTION_RESOLUTION } OptionType;

typedef struct {
    OptionType type;
    WCHAR section[48], key[48], key2[48];       /* key2: the height key of a resolution */
    int fallback;                               /* a toggle's default */
    WCHAR label[LANGS][96], hint[LANGS][240];
} ModOption;

typedef struct {
    WCHAR id[64], dir[MAX_PATH], dll[MAX_PATH], dll_name[64], ini[MAX_PATH], log[MAX_PATH];
    WCHAR name[LANGS][96], description[LANGS][400], version[24], game_version[24];
    int dll_missing, enabled, option_count;
    ModOption options[MAX_OPTIONS];
} Mod;

int mods_scan(const WCHAR *mods_dir, Mod *mods, int max);
void option_read(const Mod *mod, const ModOption *option, int *a, int *b);
void option_write(const Mod *mod, const ModOption *option, int a, int b);

/* ---- The game (game.c) ------------------------------------------------------------------ */

enum { GAME_OK, GAME_NO_RINGS, GAME_NO_DATA };

int game_check(const WCHAR *folder);
int game_find_from(const WCHAR *picked, WCHAR found[][MAX_PATH], int max, int *reason);
int game_detect(WCHAR found[][MAX_PATH], int max);
int game_identify(const WCHAR *folder, WCHAR *version, int cap);
int game_running(void);

/* ---- Shell (shell.c) -------------------------------------------------------------------- */

int shell_pick_folder(HWND owner, const WCHAR *title, const WCHAR *start, WCHAR *out);
int shell_resolve_link(const WCHAR *link, WCHAR *out);
void shell_open(const WCHAR *path);

/* ---- The window: state (main.c), layout and painting (ui.c) ----------------------------- */

enum { OVERLAY_NONE, OVERLAY_CHOOSER, OVERLAY_SETTINGS };
enum { STATUS_INFO, STATUS_WARN, STATUS_ERROR };

enum {
    ID_NONE, ID_BACKDROP, ID_PANEL, ID_LANG, ID_MINIMIZE, ID_CLOSE,
    ID_CHANGE, ID_MOD, ID_MOD_SETTINGS, ID_OPEN_MODS, ID_OPEN_LOG, ID_PLAY,
    ID_INSTALL, ID_BROWSE, ID_CANCEL,
    ID_TOGGLE, ID_PREV, ID_NEXT, ID_CYCLE, ID_DEFAULTS, ID_SAVE
};

#define ITEM_FOCUSABLE 1
#define ITEM_DISABLED 2

typedef struct {
    int id, param, flags;
    RECT rect;
} Item;

typedef struct {
    HWND window;
    int dpi;
    WCHAR exe_dir[MAX_PATH], ini[MAX_PATH], mods_dir[MAX_PATH];

    WCHAR game[MAX_PATH];
    int game_ok;
    WCHAR game_version[24];         /* "" when Rings.exe is not a build we know */
    int detecting;
    WCHAR found[MAX_INSTALLS][MAX_PATH];
    int found_count;

    Mod mods[MAX_MODS];
    int mod_count, scroll, scroll_max;

    int overlay;
    WCHAR choices[MAX_INSTALLS][MAX_PATH];
    int choice_count, chooser_hint;
    WCHAR chooser_error[256];
    int settings_mod;
    int value_a[MAX_OPTIONS], value_b[MAX_OPTIONS];
    int mode_w[MAX_MODES], mode_h[MAX_MODES], mode_count, desktop_w, desktop_h;

    WCHAR status[400];
    int status_kind;
    WCHAR status_log[MAX_PATH];
    int launching;

    Item items[MAX_ITEMS];
    int item_count;
    int hover_id, hover_param, press_id, press_param, focus_id, focus_param, show_focus;
    RECT mod_list;                  /* the scrolling part of the mod list */
} App;

extern App app;

int ui_scale(int logical);
void ui_window_size(int *width, int *height);
void ui_fonts(void);
void ui_layout(void);
void ui_paint(HDC dc, DWORD *pixels, int width, int height);
int ui_header_height(void);
void ui_show_mod(int index);                 /* scrolls the mod list to show that row */

/* A mod's text in the current language, or English when it has none. */
#define LOCAL(text) ((text)[lang][0] ? (text)[lang] : (text)[0])
