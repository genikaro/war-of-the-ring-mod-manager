/*
 * ModManager.exe - the window players start: it finds the game folder, lists the mods with a
 * tick box each, gives each mod a page with what it does and its settings, and starts the game
 * with the ticked mods (launch.c).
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
#define MAX_OPTIONS 16
#define MAX_CHOICES 6         /* the entries of a choice option */
#define MAX_FEATURES 10
#define MAX_INSTALLS 8
#define MAX_MODES 40
#define MAX_ITEMS 192

/* ---- Strings (text.c) ------------------------------------------------------------------- */

enum {
    T_WINDOW_TITLE, T_TITLE, T_SUBTITLE, T_SECTION_MODS,
    T_CHANGE, T_FIND_GAME, T_LOOKING, T_NOT_FOUND, T_NOT_FOUND_HINT,
    T_VERSION_KNOWN, T_VERSION_UNKNOWN,
    T_PLAY, T_STARTING, T_OPEN_MODS, T_OPEN_LOG,
    T_NO_MODS, T_DLL_MISSING, T_MOD_UNREADABLE, T_MOD_BAD_JSON, T_MOD_NO_DLL, T_MADE_FOR,
    T_GAME_PAGE, T_SECTION_FOLDER, T_SECTION_STARTS, T_STARTS_NONE, T_GAME_HINT,
    T_MOD_VERSION, T_MOD_GAME, T_USE_MOD, T_SECTION_SETTINGS, T_SECTION_FEATURES,
    T_OPEN_MOD_FOLDER,
    T_CHOOSE_TITLE, T_CHOOSE_HINT, T_CHOOSE_NONE, T_CHOOSE_SEVERAL, T_BROWSE, T_CANCEL,
    T_DROP_TIP, T_PICK_TITLE, T_PICKED_NO_GAME, T_PICKED_NO_DATA,
    T_SAVE, T_DEFAULTS, T_DESKTOP_RES, T_RES_VALUE,
    T_NEED_GAME, T_RUNNING, T_ERR_NO_GAME, T_ERR_START, T_ERR_PREPARE, T_ERR_MOD,
    T_ERR_MOD_TIMEOUT, T_ERR_SAVE,
    T_CHANGE_KEYS, T_HK_TITLE, T_HK_HELP, T_HK_SEARCH, T_HK_SHEET, T_HK_NONE, T_HK_PRESS,
    T_HK_TAKEN, T_HK_SWAP, T_HK_TAKE, T_HK_KEEP, T_HK_CLASH, T_HK_FROM_PROFILE, T_HK_FROM_GAME,
    T_HK_NO_DATA, T_HK_NO_MATCH, T_HK_PRESET_DONE, T_HK_RESET_KEY, T_HK_CLEAR_KEY,
    T_HK_SHEET_TITLE, T_HK_SHEET_NOTE, T_HK_SAVE_FAILED,
    T_HK_IMPORT, T_HK_EXPORT, T_HK_FILE_TYPE, T_HK_IMPORTED, T_HK_IMPORT_FAILED, T_HK_EXPORTED,
    T_HK_EXPORT_FAILED, T_HK_CUSTOM, T_HK_CUSTOM_BACK,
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
/* Writes path whole or not at all: through path.tmp beside it, moved over path once complete. */
int file_replace(const WCHAR *path, const void *data, int size);
void utf8_to_wide(const char *text, WCHAR *out, int cap);

/* ---- JSON, enough for mod.json (json.c) ------------------------------------------------- */

enum { JSON_NULL, JSON_BOOL, JSON_NUMBER, JSON_STRING, JSON_ARRAY, JSON_OBJECT };

typedef struct Json Json;
struct Json {
    int type;
    int number;                 /* JSON_BOOL; JSON_NUMBER as an int (see json.c) */
    const char *string;         /* JSON_STRING, UTF-8 */
    const char *key;            /* set on members of an object */
    Json *child, *next;         /* JSON_ARRAY, JSON_OBJECT: first element; then the next one */
};

/* NULL when it is not valid JSON (RFC 8259); *error_line, which may be NULL, is then the line
 * where reading stopped. */
Json *json_parse(const char *text, int length, int *error_line);
Json *json_get(const Json *object, const char *key);
int json_int(const Json *value, int fallback);
int json_wstr(const Json *value, WCHAR *out, int cap);

/* ---- Mods (mods.c) ---------------------------------------------------------------------- */

typedef enum { OPTION_TOGGLE, OPTION_RESOLUTION, OPTION_HOTKEYS, OPTION_CHOICE } OptionType;

typedef struct {
    OptionType type;
    WCHAR section[48], key[48], key2[48];       /* key2: the height key of a resolution */
    WCHAR file[64];                             /* hotkeys: the mod's hotkeys.json */
    int fallback;                               /* a toggle's or a choice's default */
    int choice_count, choice_value[MAX_CHOICES];  /* a choice's entries: the value written, */
    WCHAR choice_label[MAX_CHOICES][LANGS][64];   /* and what the list shows */
    WCHAR label[LANGS][96], hint[LANGS][240];
    WCHAR group[LANGS][48];                     /* the heading it is shown under, "" for the default */
} ModOption;

/* A line of what the mod does, on its page. */
typedef struct {
    WCHAR title[LANGS][80], text[LANGS][320];
} ModFeature;

/* Why a mod cannot be used; MOD_FINE when it can. */
enum { MOD_FINE, MOD_DLL_MISSING, MOD_UNREADABLE, MOD_BAD_JSON, MOD_NO_DLL };

typedef struct {
    WCHAR id[64], dir[MAX_PATH], dll[MAX_PATH], dll_name[64], ini[MAX_PATH], log[MAX_PATH];
    WCHAR name[LANGS][96], description[LANGS][400], version[24], game_version[24];
    int problem, problem_line;      /* MOD_*; for MOD_BAD_JSON, the line of mod.json */
    int enabled, option_count, feature_count;
    ModOption options[MAX_OPTIONS];
    ModFeature features[MAX_FEATURES];
} Mod;

int mods_scan(const WCHAR *mods_dir, Mod *mods, int max);
void option_read(const Mod *mod, const ModOption *option, int *a, int *b);
int option_write(const Mod *mod, const ModOption *option, int a, int b);  /* 0 when the .ini was not written */
int option_choice(const ModOption *option, int value);     /* the entry with this value, or -1 */

/* ---- Hotkeys: the key editor's data (hotkeys.c) ---------------------------------------- */

#define MAX_HOTKEYS 240
#define MAX_HK_GROUPS 40
#define MAX_HK_PRESETS 4
#define MAX_HK_PRESET_KEYS 96
#define MAX_HK_ROWS 288

typedef struct {
    int id, group;                  /* the game's slot id; index into the groups */
    int def_code, code;             /* DirectInput scan codes, 0 = no key */
    unsigned def_mods, mods;        /* the game's modifier mask */
    char name[40], letter, friends[48];
    WCHAR label[LANGS][64], hint[LANGS][260];
} Hotkey;

typedef struct {
    WCHAR name[LANGS][64];
    WCHAR note[LANGS][160];         /* said under the list when it is used, "" for nothing */
    int count;
    short key[MAX_HK_PRESET_KEYS];  /* index into the hotkeys */
    int code[MAX_HK_PRESET_KEYS];
    unsigned mods[MAX_HK_PRESET_KEYS];
} HkPreset;

int hk_open(const Mod *mod, const ModOption *option);      /* 0 when hotkeys.json is missing or broken */
int hk_save(void);
int hk_export(const WCHAR *path);                           /* 0 when the file could not be written */
int hk_import(const WCHAR *path);                           /* the keys it set, or -1 if it is no keys file */
void hk_apply_preset(int preset);
int hk_current_preset(void);    /* the preset the keys are now, or hk_preset_count: the player's own */
void hk_keep_custom(void);      /* remembers the keys as the player's own (the Custom entry) */
void hk_restore_custom(void);
int hk_conflict(int index, int code, unsigned mods);        /* a key that may not share these, or -1 */
int hk_clashes(int index);                                  /* a key it shares its key with against the rules, or -1 */
void hk_key_text(int code, unsigned mods, WCHAR *out, int cap);
int hk_matches(int index, const WCHAR *search);
int hk_scan_code(WPARAM vk, LPARAM lparam);                 /* a key message's DirectInput code, 0 if none */
void hk_cheat_sheet(void);

/* ---- The game (game.c) ------------------------------------------------------------------ */

enum { GAME_OK, GAME_NO_RINGS, GAME_NO_DATA };

int game_check(const WCHAR *folder);
int game_find_from(const WCHAR *picked, WCHAR found[][MAX_PATH], int max, int *reason);
int game_detect(WCHAR found[][MAX_PATH], int max);
int game_identify(const WCHAR *folder, WCHAR *version, int cap);
int game_running(void);

/* ---- Shell (shell.c) -------------------------------------------------------------------- */

int shell_pick_folder(HWND owner, const WCHAR *title, const WCHAR *start, WCHAR *out);
/* A file to open, or with save a file to write (name: the one suggested); type is the label of
 * the extension's filter, ext the extension without the dot. */
int shell_pick_file(HWND owner, int save, const WCHAR *type, const WCHAR *ext, const WCHAR *name, WCHAR *out);
int shell_resolve_link(const WCHAR *link, WCHAR *out);
void shell_open(const WCHAR *path);

/* ---- The window: state (main.c), layout and painting (ui.c) ----------------------------- */

enum { OVERLAY_NONE, OVERLAY_CHOOSER, OVERLAY_HOTKEYS };
#define PAGE_GAME (-1)          /* app.page: the game's page, or a mod's index */
enum { STATUS_INFO, STATUS_WARN, STATUS_ERROR };

enum {
    ID_NONE, ID_BACKDROP, ID_PANEL, ID_LANG, ID_MINIMIZE, ID_CLOSE,
    ID_CHANGE, ID_NAV_GAME, ID_MOD, ID_MOD_PAGE, ID_OPEN_MODS, ID_OPEN_LOG, ID_PLAY,
    ID_INSTALL, ID_BROWSE, ID_CANCEL,
    ID_MOD_ENABLE, ID_MOD_FOLDER, ID_TOGGLE, ID_CHOICE, ID_DEFAULTS, ID_SAVE,
    ID_HK_OPEN, ID_HK_SEARCH, ID_HK_SHEET, ID_HK_KEY, ID_HK_RESET, ID_HK_CLEAR,
    ID_HK_SWAP, ID_HK_TAKE, ID_HK_KEEP, ID_HK_PRESET, ID_HK_IMPORT, ID_HK_EXPORT,
    ID_DROP_BACK, ID_DROP_ITEM
};

#define ITEM_FOCUSABLE 1
#define ITEM_DISABLED 2

#define DROP_ROWS 9             /* the rows a dropdown's open list shows; the rest scroll */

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
    int mod_count, scroll, scroll_max;      /* scroll: the sidebar's mod list */

    /* The page right of the sidebar: PAGE_GAME or a mod, with that mod's settings as they are
     * in its .ini (each change is written at once). */
    int page, page_scroll, page_scroll_max;
    int value_a[MAX_OPTIONS], value_b[MAX_OPTIONS];

    int overlay;
    WCHAR choices[MAX_INSTALLS][MAX_PATH];
    int choice_count, chooser_hint;
    WCHAR chooser_error[256];
    int mode_w[MAX_MODES], mode_h[MAX_MODES], mode_count, desktop_w, desktop_h;

    WCHAR status[400];
    int status_kind;
    WCHAR status_log[MAX_PATH];
    int launching;
    int close_after_launch;         /* closed during a launch: quit once it is over */

    Item items[MAX_ITEMS];
    int item_count;
    int hover_id, hover_param, press_id, press_param, focus_id, focus_param, show_focus;
    RECT mod_list;                  /* the scrolling part of the sidebar's mod list */
    RECT page_view;                 /* the scrolling part of a mod's page */

    /* The key editor (OVERLAY_HOTKEYS), opened from a mod's settings. */
    Hotkey hk[MAX_HOTKEYS];
    int hk_count, hk_group_count, hk_preset_count;
    /* The player's own keys, kept when a preset replaces them, so the Custom entry of the preset
     * list can bring them back; hk_has_custom is 0 until there are any. */
    int hk_custom_code[MAX_HOTKEYS], hk_has_custom;
    unsigned hk_custom_mods[MAX_HOTKEYS];
    WCHAR hk_group[MAX_HK_GROUPS][LANGS][64];
    HkPreset hk_presets[MAX_HK_PRESETS];
    WCHAR hk_ini[MAX_PATH], hk_sheet[MAX_PATH], hk_note[320], hk_search[48];
    int hk_note_kind, hk_option;   /* hk_option: the settings option that opened the editor */
    int hk_scroll, hk_scroll_max;
    int hk_capture;                 /* the key waiting for a key press, or -1 */
    int hk_pending, hk_pending_code, hk_other;  /* a key press that needs a decision, and the key in its way */
    unsigned hk_pending_mods;
    int hk_row_count, hk_row_key[MAX_HK_ROWS], hk_row_top[MAX_HK_ROWS];   /* key -1 = a group's title */
    int hk_row_group[MAX_HK_ROWS];
    RECT hk_list;

    /* The open dropdown list, over everything: the box it belongs to (ID_CHOICE with its option,
     * a resolution or a choice, or ID_HK_PRESET), or ID_NONE when no list is open. drop_hot is
     * the highlighted entry, drop_scroll the first one shown. */
    int drop_id, drop_param, drop_hot, drop_scroll, drop_count;
    RECT drop_list;
} App;

extern App app;

int ui_scale(int logical);
void ui_window_size(int *width, int *height);
void ui_fonts(void);
void ui_layout(void);
void ui_paint(HDC dc, DWORD *pixels, int width, int height);
int ui_drag_area(int x, int y);              /* 1 where an empty spot moves the window */
void ui_reveal(int id, int param);           /* scrolls a list or the page to show that item */
int ui_drop_current(void);                  /* the entry of the open dropdown list that is set now */

/* A mod's text in the current language, or English when it has none. */
#define LOCAL(text) ((text)[lang][0] ? (text)[lang] : (text)[0])
