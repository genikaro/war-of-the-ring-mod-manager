/* The One Patch - DLL entry, configuration, log and memory patch helpers. */
#include <stdarg.h>
#include "one_patch.h"

OpConfig op_config;

static HANDLE log_file = INVALID_HANDLE_VALUE;
/* UTF-16, so that a folder with letters outside the system's code page still works. */
static WCHAR module_path[MAX_PATH], ini_path[MAX_PATH], log_path[MAX_PATH];

void op_log(const char *format, ...)
{
    if (log_file == INVALID_HANDLE_VALUE)
        return;
    char line[1100];
    va_list args;
    va_start(args, format);
    int n = wvsprintfA(line, format, args);
    va_end(args);
    line[n++] = '\r';
    line[n++] = '\n';
    DWORD written;
    WriteFile(log_file, line, n, &written, NULL);
}

static int same_bytes(const BYTE *a, const BYTE *b, int len)
{
    for (int i = 0; i < len; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}

int op_readable(DWORD addr, int len)
{
    DWORD end = addr + (DWORD)len;
    while (addr < end) {
        MEMORY_BASIC_INFORMATION memory;
        if (!VirtualQuery((const void *)addr, &memory, sizeof memory) || memory.State != MEM_COMMIT ||
            (memory.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            return 0;
        addr = (DWORD)memory.BaseAddress + memory.RegionSize;
    }
    return 1;
}

int op_code_is(DWORD addr, const void *expect, int len)
{
    return op_readable(addr, len) && same_bytes((const BYTE *)addr, expect, len);
}

/* 0, with the code left as it is, when it cannot be made writable. */
static int write_code(DWORD addr, const void *bytes, int len)
{
    DWORD old;
    if (!VirtualProtect((void *)addr, len, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    BYTE *dst = (BYTE *)addr;
    const BYTE *src = bytes;
    for (int i = 0; i < len; i++)
        dst[i] = src[i];
    /* Should this fail, the code is patched all the same; it only stays writable. */
    VirtualProtect((void *)addr, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)addr, len);
    return 1;
}

/* Checks expect_len bytes at addr, then writes len bytes there. */
static int patch(DWORD addr, const void *expect, int expect_len, const void *bytes, int len, const char *what)
{
    if (!op_code_is(addr, expect, expect_len)) {
        op_log("  skipped %s at %08x: the code there is not the expected one", what, addr);
        return 0;
    }
    if (!write_code(addr, bytes, len)) {
        op_log("  skipped %s at %08x: the code could not be made writable (error %u)", what, addr,
               GetLastError());
        return 0;
    }
    return 1;
}

int op_patch_bytes(DWORD addr, const void *expect, const void *bytes, int len, const char *what)
{
    return patch(addr, expect, len, bytes, len, what);
}

int op_patch_call(DWORD site, DWORD expected_target, const void *new_target, const char *what)
{
    BYTE expect[5], call[5];
    expect[0] = call[0] = 0xE8;
    *(DWORD *)(expect + 1) = expected_target - (site + 5);
    *(DWORD *)(call + 1) = (DWORD)new_target - (site + 5);
    return op_patch_bytes(site, expect, call, 5, what);
}

int op_patch_jump(DWORD addr, const void *expect, int expect_len, const void *target, const char *what)
{
    if (expect_len < 5) {
        op_log("  skipped %s at %08x: only %d of the jump's 5 bytes checked", what, addr, expect_len);
        return 0;
    }
    BYTE jump[5];
    jump[0] = 0xE9;
    *(DWORD *)(jump + 1) = (DWORD)target - (addr + 5);
    return patch(addr, expect, expect_len, jump, 5, what);
}

/* Replaces the extension of module_path ("...\TheOnePatch.dll") with ext. */
static void sibling_path(WCHAR *dst, const WCHAR *ext)
{
    lstrcpyW(dst, module_path);
    int dot = lstrlenW(dst);
    while (dot > 0 && dst[dot] != '.' && dst[dot] != '\\')
        dot--;
    if (dst[dot] == '.')
        dst[dot] = 0;
    lstrcatW(dst, ext);
}

void op_mod_file(WCHAR *dst, const WCHAR *name)
{
    lstrcpyW(dst, module_path);
    int slash = lstrlenW(dst);
    while (slash > 0 && dst[slash - 1] != '\\')
        slash--;
    dst[slash] = 0;
    if (slash + lstrlenW(name) < MAX_PATH)
        lstrcatW(dst, name);
}

/* An ASCII name as UTF-16. */
static void widen(WCHAR *dst, const char *src, int cap)
{
    int i = 0;
    while (src[i] && i < cap - 1) {
        dst[i] = (BYTE)src[i];
        i++;
    }
    dst[i] = 0;
}

int op_ini_int(const char *section, const char *key, int fallback)
{
    WCHAR wide_section[48], wide_key[64];
    widen(wide_section, section, 48);
    widen(wide_key, key, 64);
    return (int)GetPrivateProfileIntW(wide_section, wide_key, fallback, ini_path);
}

int op_replace_file(const WCHAR *path, const void *data, int size)
{
    WCHAR temp[MAX_PATH];
    if (lstrlenW(path) + 4 >= MAX_PATH)
        return 0;
    lstrcpyW(temp, path);
    lstrcatW(temp, L".tmp");
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    DWORD written = 0;
    int ok = WriteFile(file, data, size, &written, NULL) && written == (DWORD)size && FlushFileBuffers(file);
    CloseHandle(file);
    ok = ok && MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) {
        DWORD error = GetLastError();
        DeleteFileW(temp);
        SetLastError(error);
    }
    return ok;
}

static void read_config(void)
{
    op_config.width = op_ini_int("Display", "Width", 0);
    op_config.height = op_ini_int("Display", "Height", 0);
    op_config.widen_view = op_ini_int("Display", "WidenView", 1);
    op_config.interface_4x3 = op_ini_int("Interface", "Keep4x3", 1);
    op_config.hud_scale = op_ini_int("Interface", "HudScale", 100);
    op_config.live_hud_scale = op_ini_int("Debug", "LiveHudScale", 0);
    op_config.log_screens = op_ini_int("Debug", "LogScreens", 0);
    op_config.show_keys = op_ini_int("Interface", "ShowKeys", 1);
    op_config.keys_on_buttons = op_ini_int("Interface", "KeysOnButtons", 1);
    op_config.responsive_orders = op_ini_int("Game", "ResponsiveOrders", 1);
    op_config.log_orders = op_ini_int("Debug", "LogOrders", 0);
    op_config.fast_loading = op_ini_int("Game", "FastLoading", 1);
    op_config.health_show = op_ini_int("HealthBars", "Show", 0);
    op_config.health_place = op_ini_int("HealthBars", "Place", 0);
    op_config.health_colors = op_ini_int("HealthBars", "Colors", 0);
    op_config.health_scale = op_ini_int("HealthBars", "Scale", 0);
    op_config.log_health_bars = op_ini_int("Debug", "LogHealthBars", 0);
    op_config.live_health_bars = op_ini_int("Debug", "LiveHealthBars", 0);
    op_config.hero_bar = op_ini_int("Heroes", "Bar", 0);
    op_config.hero_glow = op_ini_int("Heroes", "Glow", 0);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(instance);

    GetModuleFileNameW(instance, module_path, MAX_PATH);
    sibling_path(ini_path, L".ini");
    sibling_path(log_path, L".log");
    log_file = CreateFileW(log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);

    op_log("The One Patch 0.11.2");
    read_config();
    op_log("config: Width=%d Height=%d WidenView=%d Keep4x3=%d HudScale=%d ShowKeys=%d KeysOnButtons=%d "
           "ResponsiveOrders=%d FastLoading=%d",
           op_config.width, op_config.height, op_config.widen_view, op_config.interface_4x3, op_config.hud_scale,
           op_config.show_keys, op_config.keys_on_buttons, op_config.responsive_orders, op_config.fast_loading);

    /* Report true pixels even when Windows scales the desktop. */
    SetProcessDPIAware();

    op_resolution_install();
    op_view_install();
    op_interface_install();
    op_effects_install();
    op_hotkeys_install();
    op_tooltips_install();
    op_key_letters_install();
    op_orders_install();
    op_terrain_install();
    op_crashes_install();
    op_loading_install();
    op_health_bars_install();
    op_heroes_install();
    op_debug_views_install();
    op_log("ready");
    return TRUE;
}
