/*
 * Keys from Hotkeys.ini. The mod manager's key editor writes the file; while it exists it
 * decides every hotkey, for every profile. Without it nothing changes: each profile keeps its
 * own keys.
 *
 * The game keeps a profile's keys at profile + 0x4E0: a table whose entries start at +4, one
 * {scan code, modifier mask, enabled} per slot, 242 slots (the ids of Hotkeys.lqr). Loading a
 * profile (0x4673B7) first fills in the defaults (0x467401, from Hotkeys.lqr) and then reads
 * the saved table over them. When a profile becomes active the game copies its table into the
 * live one (0xB51450) and registers every key again (0x46886C).
 *
 * The patch sets the keys from the file right after the game loads a profile, makes a new one,
 * or fills in the live table's defaults at start. A key the file does not list gets its
 * default. When the game writes a profile's keys (0x46736C), which it also does after a change
 * in its own key screen, the patch writes the differences from the defaults back to the file.
 */
#include "one_patch.h"
#include "hotkey_names.h"
#include "../../../tools/dik.h"

#define HK_SLOTS 242
#define HK_DEFAULTS 0x467401        /* eax = table */
#define HK_LOAD 0x4673B7            /* eax = table, [esp+4] = file; ret 4; al = read */
#define HK_SAVE 0x46736C            /* stdcall (table, file); al = written */
#define LOAD_SITE 0x55EB9C          /* in the profile load, table = profile + 0x4E0 */
#define NEW_PROFILE_SITE 0x55E8A9   /* in the new profile's set-up */
#define START_SITE 0x4022A0         /* the live table at start */
#define SAVE_SITE 0x55EA28          /* in the profile save */

typedef struct {
    int code;
    unsigned mods;
    unsigned enabled;
} HkEntry;

typedef struct {
    DWORD head;
    HkEntry entry[HK_SLOTS];
} HkTable;

static WCHAR ini_path[MAX_PATH];

static int ini_exists(void)
{
    return GetFileAttributesW(ini_path) != INVALID_FILE_ATTRIBUTES;
}

static void game_defaults(HkTable *table)
{
    DWORD fn = HK_DEFAULTS;
    __asm__ volatile("call *%1" : "+a"(table) : "D"(fn) : "ecx", "edx", "memory", "cc");
}

static int name_index(const char *name, int len)
{
    for (int i = 0; i < HOTKEY_NAME_COUNT; i++)
        if (dik_is(name, len, hotkey_names[i].name))
            return i;
    return -1;
}

static void apply(HkTable *table, const char *what)
{
    static WCHAR wide[16384];
    static char section[32768];
    if (!ini_exists())
        return;
    game_defaults(table);
    /* The lines, each ending in a 0, and a 0 after the last; the names and keys are ASCII. */
    int got = GetPrivateProfileSectionW(L"Keys", wide, sizeof wide / sizeof *wide, ini_path);
    got = got ? WideCharToMultiByte(CP_UTF8, 0, wide, got + 1, section, sizeof section, NULL, NULL) - 1 : 0;
    int applied = 0, bad = 0;
    for (char *line = section; line < section + got && *line; line += lstrlenA(line) + 1) {
        if (*line == ';' || *line == '#')
            continue;
        char *eq = line;
        while (*eq && *eq != '=')
            eq++;
        int len = (int)(eq - line);
        while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t'))
            len--;
        int index = name_index(line, len), code;
        unsigned mods;
        if (index < 0 || *eq != '=' || !dik_parse(eq + 1, &code, &mods)) {
            if (bad++ < 5)
                op_log("  keys: skipped \"%s\" in Hotkeys.ini", line);
            continue;
        }
        HkEntry *e = &table->entry[hotkey_names[index].id];
        e->code = code;
        e->mods = mods;
        e->enabled = 1;
        applied++;
    }
    op_log("keys: %s: the defaults and %d keys from Hotkeys.ini", what, applied);
}

/* The keys that differ from the defaults, in the order of hotkeys.json. */
static void write_back(const HkTable *table)
{
    static HkTable defaults;
    static char text[16384], old[16384];
    if (!ini_exists())
        return;
    game_defaults(&defaults);
    int n = wsprintfA(text, "; Keys for The One Patch, written by the mod manager and the game.\r\n"
                            "; Only keys that differ from the game's are listed; empty = no key.\r\n"
                            "[Keys]\r\n");
    int listed = 0;
    for (int i = 0; i < HOTKEY_NAME_COUNT && n < (int)sizeof text - 128; i++) {
        const HkEntry *e = &table->entry[hotkey_names[i].id], *d = &defaults.entry[hotkey_names[i].id];
        if (e->code == d->code && (e->mods == d->mods || !e->code))
            continue;
        char key[48];
        dik_format(e->code, e->mods, 0, key, sizeof key);
        n += wsprintfA(text + n, "%s=%s\r\n", hotkey_names[i].name, key);
        listed++;
    }

    HANDLE file = CreateFileW(ini_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD got = 0;
    if (file != INVALID_HANDLE_VALUE) {
        ReadFile(file, old, sizeof old - 1, &got, NULL);
        CloseHandle(file);
    }
    if ((int)got == n) {
        int same = 1;
        for (int i = 0; i < n && same; i++)
            same = old[i] == text[i];
        if (same)
            return;
    }
    if (!op_replace_file(ini_path, text, n)) {
        op_log("keys: could not write Hotkeys.ini (error %u); it keeps the keys it had", GetLastError());
        return;
    }
    op_log("keys: the game saved a profile's keys; %d differ from the defaults, written to Hotkeys.ini", listed);
}

void __cdecl op_hk_after_load(HkTable *table)
{
    apply(table, "profile loaded");
}

void __cdecl op_hk_after_defaults(HkTable *table)
{
    apply(table, (DWORD)table == 0xB51450 ? "start" : "new profile");
}

static char __stdcall hk_save(HkTable *table, void *file)
{
    char written = ((char(__stdcall *)(HkTable *, void *))HK_SAVE)(table, file);
    if (written)
        write_back(table);
    return written;
}

DWORD op_hk_load = HK_LOAD, op_hk_defaults = HK_DEFAULTS;
extern void op_hk_load_stub(void), op_hk_defaults_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* Replaces "call HK_LOAD" (eax = table, one argument, ret 4); then the keys from the file. */
    ".globl _op_hk_load_stub\n"
    "_op_hk_load_stub:\n"
    "    push eax\n"                        /* the table */
    "    push dword ptr [esp+8]\n"          /* the file, the caller's argument */
    "    call dword ptr [_op_hk_load]\n"    /* eax is still the table */
    "    test al, al\n"
    "    jz op_hk_load_failed\n"
    "    push eax\n"
    "    push dword ptr [esp+4]\n"
    "    call _op_hk_after_load\n"
    "    add esp, 4\n"
    "    pop eax\n"
    "op_hk_load_failed:\n"
    "    add esp, 4\n"
    "    ret 4\n"
    /* Replaces "call HK_DEFAULTS" (eax = table); then the keys from the file. */
    ".globl _op_hk_defaults_stub\n"
    "_op_hk_defaults_stub:\n"
    "    push eax\n"
    "    call dword ptr [_op_hk_defaults]\n"
    "    call _op_hk_after_defaults\n"      /* its argument is the table pushed above */
    "    add esp, 4\n"
    "    ret\n"
    ".att_syntax prefix\n");

/* Quick save and quick load (QUICK_SAVE 146, QUICK_LOAD 147). Their callbacks (registered by
 * 0x469165 in every input context) act only in single player (NET_MODE 0): they build
 * <game>\Saves\<profile +0xAC>\<text 0x176F of screen 7's table> and call SAVE_GAME (edi = the
 * path, the version on the stack, cdecl) or LOAD_GAME (eax = the path), which both do nothing
 * while SAVING_ALLOWED is 0 (a mission's script can clear it).
 *
 * The game opens files with CreateFileA, the path converted to the system's ANSI code page
 * (0x593762, WideCharToMultiByte CP_ACP). The Russian game's name is "Быстрое_сохранение"; on a
 * Windows whose code page has no Cyrillic (1252 and others) it becomes "???????_??????????", which
 * is no file name, so the save failed and the load found nothing, with no message. The name the
 * text lookup (QUICK_NAME, at both callbacks) gives is kept when the code page can hold it, and
 * is "Quick_Save" otherwise. Neither key shows anything on the screen, so the log says what each
 * did. A string object: capacity +0, UTF-16 text at +4, length +8. */
#define QUICK_SAVE_KEY 0x467CE2
#define QUICK_LOAD_KEY 0x467DE5
#define QUICK_SAVE_REGISTER 0x4695E0   /* the operand of "push QUICK_SAVE_KEY" */
#define QUICK_LOAD_REGISTER 0x4695B3   /* the operand of "push QUICK_LOAD_KEY" */
#define QUICK_SAVE_SITE 0x467DC6
#define QUICK_LOAD_SITE 0x467EBE
#define SAVE_GAME 0x5829DE
#define LOAD_GAME 0x582A66
#define NET_MODE 0xB6B0C0              /* 0 no network, 1 host, 2 client */
#define SAVING_ALLOWED 0x74D31F
#define TEXT_LOOKUP 0x597564           /* stdcall (text table, text id, string object *out) */
#define QUICK_SAVE_NAME_SITE 0x467DA2
#define QUICK_LOAD_NAME_SITE 0x467EA4
#define STRING_ASSIGN 0x593850         /* esi = string object, a UTF-16 text on the stack; ret 4 */

DWORD op_quick_save_key = QUICK_SAVE_KEY, op_quick_load_key = QUICK_LOAD_KEY, op_save_game = SAVE_GAME,
      op_load_game = LOAD_GAME, op_text_lookup = TEXT_LOOKUP;
extern void op_quick_save_key_stub(void), op_quick_load_key_stub(void), op_save_game_stub(void),
    op_load_game_stub(void), op_quick_name_stub(void);

/* The quick save's file name, as the text lookup gave it: kept if the ANSI code page holds it. */
void __cdecl op_quick_name(BYTE *string)
{
    static const WCHAR fallback[] = L"Quick_Save";
    const WCHAR *text = *(const WCHAR **)(string + 4);
    char ansi[520];
    BOOL lossy = FALSE;
    if (text && *text && WideCharToMultiByte(CP_ACP, 0, text, -1, ansi, sizeof ansi, NULL, &lossy) && !lossy)
        return;
    DWORD fn = STRING_ASSIGN;
    __asm__ volatile("push %[text]\n\tcall *%[fn]"
                     : "+S"(string)
                     : [text] "r"(fallback), [fn] "r"(fn)
                     : "eax", "ecx", "edx", "memory", "cc");
    static int logged;
    if (!logged++)
        op_log("keys: the quick save's name does not fit this Windows' code page (%u); it is Quick_Save", GetACP());
}

static void path_text(const BYTE *path, char *text, int size)
{
    const WCHAR *wide = path ? *(const WCHAR **)(path + 4) : NULL;
    text[0] = 0;
    if (wide && !WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, size, NULL, NULL))
        text[0] = 0;
}

void __cdecl op_quick_key(int save)
{
    op_log("keys: %s key (network mode %d, saving %s)", save ? "quick save" : "quick load",
           *(int *)NET_MODE, *(BYTE *)SAVING_ALLOWED ? "allowed" : "not allowed");
}

void __cdecl op_quick_done(int save, BYTE *path, int ok)
{
    char text[600];
    path_text(path, text, sizeof text);
    op_log("keys: quick %s \"%s\": %s", save ? "save to" : "load from", text, (ok & 0xFF) ? "done" : "failed");
}

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    ".globl _op_quick_save_key_stub\n"
    "_op_quick_save_key_stub:\n"
    "    pushad\n"
    "    push 1\n"
    "    call _op_quick_key\n"
    "    add esp, 4\n"
    "    popad\n"
    "    jmp dword ptr [_op_quick_save_key]\n"
    ".globl _op_quick_load_key_stub\n"
    "_op_quick_load_key_stub:\n"
    "    pushad\n"
    "    push 0\n"
    "    call _op_quick_key\n"
    "    add esp, 4\n"
    "    popad\n"
    "    jmp dword ptr [_op_quick_load_key]\n"
    /* Replaces "call TEXT_LOOKUP" for the quick save's name; then op_quick_name on the result. */
    ".globl _op_quick_name_stub\n"
    "_op_quick_name_stub:\n"
    "    push dword ptr [esp+0xC]\n"        /* the string object */
    "    push dword ptr [esp+0xC]\n"        /* the text id */
    "    push dword ptr [esp+0xC]\n"        /* the text table */
    "    call dword ptr [_op_text_lookup]\n"
    "    push dword ptr [esp+0xC]\n"
    "    call _op_quick_name\n"
    "    add esp, 4\n"
    "    ret 0xC\n"
    /* Replaces "call SAVE_GAME" (edi = path, one argument the caller pops). */
    ".globl _op_save_game_stub\n"
    "_op_save_game_stub:\n"
    "    push dword ptr [esp+4]\n"
    "    call dword ptr [_op_save_game]\n"
    "    add esp, 4\n"
    "    pushad\n"
    "    push eax\n"
    "    push edi\n"
    "    push 1\n"
    "    call _op_quick_done\n"
    "    add esp, 12\n"
    "    popad\n"
    "    ret\n"
    /* Replaces "call LOAD_GAME" (eax = path). */
    ".globl _op_load_game_stub\n"
    "_op_load_game_stub:\n"
    "    push eax\n"
    "    call dword ptr [_op_load_game]\n"
    "    pop ecx\n"                         /* the path */
    "    pushad\n"
    "    push eax\n"
    "    push ecx\n"
    "    push 0\n"
    "    call _op_quick_done\n"
    "    add esp, 12\n"
    "    popad\n"
    "    ret\n"
    ".att_syntax prefix\n");

static int quick_install(void)
{
    static const DWORD save_key = QUICK_SAVE_KEY, load_key = QUICK_LOAD_KEY;
    DWORD save_stub = (DWORD)op_quick_save_key_stub, load_stub = (DWORD)op_quick_load_key_stub;
    int patched = 0;
    patched += op_patch_bytes(QUICK_SAVE_REGISTER, &save_key, &save_stub, 4, "quick save key");
    patched += op_patch_bytes(QUICK_LOAD_REGISTER, &load_key, &load_stub, 4, "quick load key");
    patched += op_patch_call(QUICK_SAVE_SITE, SAVE_GAME, op_save_game_stub, "quick save");
    patched += op_patch_call(QUICK_LOAD_SITE, LOAD_GAME, op_load_game_stub, "quick load");
    patched += op_patch_call(QUICK_SAVE_NAME_SITE, TEXT_LOOKUP, op_quick_name_stub, "quick save name");
    patched += op_patch_call(QUICK_LOAD_NAME_SITE, TEXT_LOOKUP, op_quick_name_stub, "quick load name");
    return patched;
}

void op_hotkeys_install(void)
{
    op_mod_file(ini_path, L"Hotkeys.ini");
    int patched = 0;
    patched += op_patch_call(LOAD_SITE, HK_LOAD, op_hk_load_stub, "profile keys load");
    patched += op_patch_call(NEW_PROFILE_SITE, HK_DEFAULTS, op_hk_defaults_stub, "new profile keys");
    patched += op_patch_call(START_SITE, HK_DEFAULTS, op_hk_defaults_stub, "start keys");
    patched += op_patch_call(SAVE_SITE, HK_SAVE, (const void *)hk_save, "profile keys save");
    op_log("keys: %d of 4 sites patched; Hotkeys.ini %s", patched,
           ini_exists() ? "decides the keys" : "is not there, so each profile keeps its own keys");
    op_log("keys: %d of 6 quick save and load sites patched", quick_install());
}
