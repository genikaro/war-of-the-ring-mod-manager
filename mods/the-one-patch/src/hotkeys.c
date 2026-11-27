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

static char ini_path[MAX_PATH];

static int ini_exists(void)
{
    return GetFileAttributesA(ini_path) != INVALID_FILE_ATTRIBUTES;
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
    static char section[32768];
    if (!ini_exists())
        return;
    game_defaults(table);
    int got = GetPrivateProfileSectionA("Keys", section, sizeof section, ini_path), applied = 0, bad = 0;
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

    HANDLE file = CreateFileA(ini_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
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
    file = CreateFileA(ini_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        op_log("keys: could not write Hotkeys.ini (error %u)", GetLastError());
        return;
    }
    DWORD written;
    WriteFile(file, text, n, &written, NULL);
    CloseHandle(file);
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

void op_hotkeys_install(void)
{
    op_mod_file(ini_path, "Hotkeys.ini");
    int patched = 0;
    patched += op_patch_call(LOAD_SITE, HK_LOAD, op_hk_load_stub, "profile keys load");
    patched += op_patch_call(NEW_PROFILE_SITE, HK_DEFAULTS, op_hk_defaults_stub, "new profile keys");
    patched += op_patch_call(START_SITE, HK_DEFAULTS, op_hk_defaults_stub, "start keys");
    patched += op_patch_call(SAVE_SITE, HK_SAVE, (const void *)hk_save, "profile keys save");
    op_log("keys: %d of 4 sites patched; Hotkeys.ini %s", patched,
           ini_exists() ? "decides the keys" : "is not there, so each profile keeps its own keys");
}
