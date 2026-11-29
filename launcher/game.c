/*
 * The game folder: what counts as one, finding it on a first start, making sense of whatever
 * the player picks or drops, and telling Rings.exe builds apart.
 *
 * The registry is only a hint: the game's own key and its uninstall entry keep the folder it
 * was installed to, which is stale once the folder is moved. So the usual install places are
 * searched too, and the game's shortcuts on the desktop and in the Start menu are followed.
 */
#include "launcher.h"
#include <tlhelp32.h>
#include <shlobj.h>

/* Rings.exe builds the mods have been checked against, by SHA-256. Both are 1.01.0011 without
 * the CD check; the widescreen one only has other sizes in its two display mode tables and a
 * wider camera field of view, so every patch site is the same in both. */
static const struct {
    BYTE sha256[32];
    const WCHAR *version;
} known_builds[] = {
    /* With the community widescreen fix: the mods are made and played on this one. */
    {{0x7D, 0x9E, 0x30, 0xA7, 0x6F, 0x08, 0x61, 0x4D, 0xE4, 0xC6, 0xC9, 0xCD, 0xBC, 0xD1, 0x07, 0x69,
      0xC7, 0x3E, 0xCC, 0x87, 0xAF, 0x04, 0xC4, 0x37, 0x6C, 0x17, 0x09, 0xFA, 0x08, 0x0B, 0x43, 0x5A},
     L"1.01.0011"},
    /* Without it, as the English game is patched to 1.01.0011. */
    {{0x18, 0x74, 0xE8, 0xC3, 0x15, 0x10, 0x68, 0x90, 0x35, 0x65, 0xDF, 0x43, 0x28, 0x15, 0xD2, 0xD9,
      0x31, 0xF3, 0x03, 0x6A, 0xD6, 0xD1, 0x3D, 0x9E, 0x45, 0xCF, 0x42, 0xD0, 0x23, 0x4D, 0xD3, 0xAC},
     L"1.01.0011"},
};

static const WCHAR *const folder_names[] = {
    L"War of the Ring", L"TLOTR - War of the Ring", L"The Lord of the Rings - War of the Ring",
    L"LOTR War of the Ring",
};
static const WCHAR *const publishers[] = {
    L"Sierra", L"Sierra Entertainment", L"Vivendi Universal Games", L"VU Games", L"Liquid Entertainment",
};

int game_check(const WCHAR *folder)
{
    WCHAR path[MAX_PATH];
    path_join(path, folder, L"Rings.exe");
    if (!path_is_file(path))
        return GAME_NO_RINGS;
    path_join(path, folder, L"Database");
    if (!path_is_dir(path))
        return GAME_NO_DATA;
    path_join(path, folder, L"Archives");
    return path_is_dir(path) ? GAME_OK : GAME_NO_DATA;
}

/* ---- Collecting candidates ---------------------------------------------------------------- */

typedef struct {
    WCHAR (*out)[MAX_PATH];
    int count, max, visited, saw_no_data;
} Found;

static void add(Found *f, const WCHAR *folder)
{
    WCHAR full[MAX_PATH];
    if (!GetFullPathNameW(folder, MAX_PATH, full, NULL))
        return;
    path_trim(full);
    for (int i = 0; i < f->count; i++)
        if (str_same_i(f->out[i], full))
            return;
    if (f->count < f->max)
        str_copy(f->out[f->count++], full, MAX_PATH);
}

/* The folder itself, or the game folder it sits in (Uninstall, Database...). */
static void consider(Found *f, const WCHAR *folder)
{
    WCHAR path[MAX_PATH];
    str_copy(path, folder, MAX_PATH);
    path_trim(path);
    if (!path[0] || !path_is_dir(path))
        return;
    int result = game_check(path);
    if (result == GAME_OK) {
        add(f, path);
        return;
    }
    if (result == GAME_NO_DATA)
        f->saw_no_data = 1;
    if (path_parent(path) && game_check(path) == GAME_OK)
        add(f, path);
}

/* Game folders inside dir, down to depth levels. */
static void scan(Found *f, const WCHAR *dir, int depth)
{
    if (depth <= 0 || f->count >= f->max || f->visited > 6000)
        return;
    WCHAR pattern[MAX_PATH], sub[MAX_PATH];
    WIN32_FIND_DATAW entry;
    path_join(pattern, dir, L"*");
    HANDLE find = FindFirstFileExW(pattern, FindExInfoBasic, &entry, FindExSearchLimitToDirectories,
                                   NULL, FIND_FIRST_EX_LARGE_FETCH);
    if (find == INVALID_HANDLE_VALUE)
        return;
    do {
        DWORD a = entry.dwFileAttributes;
        if (!(a & FILE_ATTRIBUTE_DIRECTORY) || entry.cFileName[0] == '.' ||
            (a & FILE_ATTRIBUTE_REPARSE_POINT) || ((a & FILE_ATTRIBUTE_HIDDEN) && (a & FILE_ATTRIBUTE_SYSTEM)))
            continue;
        f->visited++;
        path_join(sub, dir, entry.cFileName);
        int result = game_check(sub);
        if (result == GAME_OK) {
            add(f, sub);
        } else {
            if (result == GAME_NO_DATA)
                f->saw_no_data = 1;
            scan(f, sub, depth - 1);
        }
    } while (f->count < f->max && f->visited <= 6000 && FindNextFileW(find, &entry));
    FindClose(find);
}

/* ---- Registry ----------------------------------------------------------------------------- */

static int reg_text(HKEY key, const WCHAR *name, WCHAR *out, int cap)
{
    DWORD type = 0, bytes = (DWORD)(cap - 1) * sizeof(WCHAR);
    if (RegQueryValueExW(key, name, NULL, &type, (BYTE *)out, &bytes) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ))
        return 0;
    out[bytes / sizeof(WCHAR)] = 0;
    return out[0] != 0;
}

static void game_key(Found *f, HKEY root, REGSAM view)
{
    HKEY key;
    WCHAR path[MAX_PATH];
    if (RegOpenKeyExW(root, L"SOFTWARE\\Liquid Entertainment\\War of the Ring", 0, KEY_READ | view, &key))
        return;
    if (reg_text(key, L"Install Path", path, MAX_PATH))
        consider(f, path);
    RegCloseKey(key);
}

/* "C:\Games\WotR\Uninstall\unins000.exe" /SILENT -> C:\Games\WotR\Uninstall */
static void folder_of_command(const WCHAR *command, WCHAR *out)
{
    const WCHAR *p = command;
    int quoted = *p == '"', n = 0;
    if (quoted)
        p++;
    while (*p && n < MAX_PATH - 1 && (quoted ? *p != '"' : 1)) {
        out[n++] = *p++;
        out[n] = 0;
        if (!quoted && str_ends_with_i(out, L".exe"))
            break;
    }
    out[n] = 0;
    if (!path_parent(out))
        out[0] = 0;
}

static void uninstall_entries(Found *f, HKEY root, REGSAM view)
{
    HKEY key;
    if (RegOpenKeyExW(root, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ | view, &key))
        return;
    WCHAR name[256], display[256], path[MAX_PATH], folder[MAX_PATH];
    for (DWORD i = 0; i < 4000; i++) {
        DWORD length = 256;
        LONG result = RegEnumKeyExW(key, i, name, &length, NULL, NULL, NULL, NULL);
        if (result == ERROR_NO_MORE_ITEMS)
            break;
        HKEY entry;
        if (result != ERROR_SUCCESS || RegOpenKeyExW(key, name, 0, KEY_READ | view, &entry))
            continue;
        if (reg_text(entry, L"DisplayName", display, 256) &&
            (str_contains_i(display, L"War of the Ring") || str_contains_i(display, L"Война Кольца"))) {
            if (reg_text(entry, L"InstallLocation", path, MAX_PATH))
                consider(f, path);
            if (reg_text(entry, L"UninstallString", path, MAX_PATH)) {
                folder_of_command(path, folder);
                consider(f, folder);
            }
        }
        RegCloseKey(entry);
    }
    RegCloseKey(key);
}

/* ---- Shortcuts ---------------------------------------------------------------------------- */

static void shortcuts(Found *f, const WCHAR *dir, int depth)
{
    WCHAR pattern[MAX_PATH], path[MAX_PATH], target[MAX_PATH];
    WIN32_FIND_DATAW entry;
    path_join(pattern, dir, L"*");
    HANDLE find = FindFirstFileW(pattern, &entry);
    if (find == INVALID_HANDLE_VALUE)
        return;
    do {
        if (entry.cFileName[0] == '.')
            continue;
        path_join(path, dir, entry.cFileName);
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth > 1)
                shortcuts(f, path, depth - 1);
        } else if (str_ends_with_i(entry.cFileName, L".lnk") &&
                   (str_contains_i(entry.cFileName, L"ring") || str_contains_i(entry.cFileName, L"кольц")) &&
                   shell_resolve_link(path, target) && str_ends_with_i(target, L"\\Rings.exe") &&
                   path_parent(target)) {
            consider(f, target);
        }
    } while (f->count < f->max && FindNextFileW(find, &entry));
    FindClose(find);
}

/* ---- Finding the game --------------------------------------------------------------------- */

static int program_folders(WCHAR out[3][MAX_PATH])
{
    static const WCHAR *const names[] = {L"ProgramFiles(x86)", L"ProgramW6432", L"ProgramFiles"};
    int count = 0;
    for (int i = 0; i < 3; i++) {
        WCHAR path[MAX_PATH];
        DWORD n = GetEnvironmentVariableW(names[i], path, MAX_PATH);
        if (!n || n >= MAX_PATH)
            continue;
        int seen = 0;
        for (int j = 0; j < count; j++)
            seen |= str_same_i(out[j], path);
        if (!seen)
            str_copy(out[count++], path, MAX_PATH);
    }
    return count;
}

int game_detect(WCHAR found[][MAX_PATH], int max)
{
    Found f = {found, 0, max, 0, 0};
    WCHAR path[MAX_PATH], programs[3][MAX_PATH];

    game_key(&f, HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY);
    game_key(&f, HKEY_CURRENT_USER, 0);
    uninstall_entries(&f, HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY);
    uninstall_entries(&f, HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY);
    uninstall_entries(&f, HKEY_CURRENT_USER, 0);

    static const int link_folders[] = {CSIDL_DESKTOPDIRECTORY, CSIDL_COMMON_DESKTOPDIRECTORY,
                                       CSIDL_PROGRAMS, CSIDL_COMMON_PROGRAMS};
    for (unsigned i = 0; i < sizeof link_folders / sizeof *link_folders; i++)
        if (SHGetFolderPathW(NULL, link_folders[i], NULL, 0, path) == S_OK)
            shortcuts(&f, path, 3);

    int program_count = program_folders(programs);
    for (int p = 0; p < program_count; p++)
        for (unsigned n = 0; n < sizeof folder_names / sizeof *folder_names; n++) {
            path_join(path, programs[p], folder_names[n]);
            consider(&f, path);
            for (unsigned s = 0; s < sizeof publishers / sizeof *publishers; s++) {
                WCHAR publisher[MAX_PATH];
                path_join(publisher, programs[p], publishers[s]);
                path_join(path, publisher, folder_names[n]);
                consider(&f, path);
            }
        }

    DWORD drives = GetLogicalDrives();
    for (int d = 0; d < 26; d++) {
        WCHAR root[4] = {(WCHAR)('A' + d), ':', '\\', 0};
        if (!(drives & (1u << d)) || GetDriveTypeW(root) != DRIVE_FIXED)
            continue;
        scan(&f, root, 1);
        path_join(path, root, L"Games");
        scan(&f, path, 3);
    }
    for (int p = 0; p < program_count; p++)
        scan(&f, programs[p], 2);
    return f.count;
}

int game_find_from(const WCHAR *picked, WCHAR found[][MAX_PATH], int max, int *reason)
{
    Found f = {found, 0, max, 0, 0};
    WCHAR path[MAX_PATH], target[MAX_PATH];
    str_copy(path, picked, MAX_PATH);
    if (str_ends_with_i(path, L".lnk") && shell_resolve_link(path, target))
        str_copy(path, target, MAX_PATH);
    if (path_is_file(path))
        path_parent(path);
    consider(&f, path);
    if (!f.count)
        scan(&f, path, 2);
    *reason = f.saw_no_data ? GAME_NO_DATA : GAME_NO_RINGS;
    return f.count;
}

/* ---- Which build ------------------------------------------------------------------------- */

int game_identify(const WCHAR *folder, WCHAR *version, int cap)
{
    static BYTE chunk[65536];
    WCHAR path[MAX_PATH];
    BYTE digest[32];
    DWORD digest_length = sizeof digest, got;
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    int ok = 0;

    version[0] = 0;
    path_join(path, folder, L"Rings.exe");
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    if (CryptAcquireContextW(&provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        ok = 1;
        while (ok && ReadFile(file, chunk, sizeof chunk, &got, NULL) && got)
            ok = CryptHashData(hash, chunk, got, 0);
        ok = ok && CryptGetHashParam(hash, HP_HASHVAL, digest, &digest_length, 0) && digest_length == 32;
    }
    if (hash)
        CryptDestroyHash(hash);
    if (provider)
        CryptReleaseContext(provider, 0);
    CloseHandle(file);
    if (!ok)
        return 0;

    for (unsigned b = 0; b < sizeof known_builds / sizeof *known_builds; b++) {
        int same = 1;
        for (int i = 0; i < 32; i++)
            same &= digest[i] == known_builds[b].sha256[i];
        if (same) {
            str_copy(version, known_builds[b].version, cap);
            return 1;
        }
    }
    return 0;
}

int game_running(void)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return 0;
    PROCESSENTRY32W process;
    process.dwSize = sizeof process;
    int running = 0;
    for (BOOL more = Process32FirstW(snapshot, &process); more && !running;
         more = Process32NextW(snapshot, &process))
        running = str_same_i(process.szExeFile, L"Rings.exe");
    CloseHandle(snapshot);
    return running;
}
