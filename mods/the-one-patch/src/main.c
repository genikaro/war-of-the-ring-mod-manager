/* The One Patch - DLL entry, configuration, log and memory patch helpers. */
#include <stdarg.h>
#include "one_patch.h"

OpConfig op_config;

static HANDLE log_file = INVALID_HANDLE_VALUE;
static char module_path[MAX_PATH], ini_path[MAX_PATH], log_path[MAX_PATH];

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

static void write_code(DWORD addr, const void *bytes, int len)
{
    DWORD old;
    VirtualProtect((void *)addr, len, PAGE_EXECUTE_READWRITE, &old);
    BYTE *dst = (BYTE *)addr;
    const BYTE *src = bytes;
    for (int i = 0; i < len; i++)
        dst[i] = src[i];
    VirtualProtect((void *)addr, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)addr, len);
}

int op_patch_bytes(DWORD addr, const void *expect, const void *bytes, int len, const char *what)
{
    if (!same_bytes((const BYTE *)addr, expect, len)) {
        op_log("  skipped %s at %08x: the code there is not the expected one", what, addr);
        return 0;
    }
    write_code(addr, bytes, len);
    return 1;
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
    if (!same_bytes((const BYTE *)addr, expect, expect_len)) {
        op_log("  skipped %s at %08x: the code there is not the expected one", what, addr);
        return 0;
    }
    BYTE jump[5];
    jump[0] = 0xE9;
    *(DWORD *)(jump + 1) = (DWORD)target - (addr + 5);
    write_code(addr, jump, 5);
    return 1;
}

/* Replaces the extension of module_path ("...\TheOnePatch.dll") with ext. */
static void sibling_path(char *dst, const char *ext)
{
    lstrcpyA(dst, module_path);
    int dot = lstrlenA(dst);
    while (dot > 0 && dst[dot] != '.' && dst[dot] != '\\')
        dot--;
    if (dst[dot] == '.')
        dst[dot] = 0;
    lstrcatA(dst, ext);
}

void op_mod_file(char *dst, const char *name)
{
    lstrcpyA(dst, module_path);
    int slash = lstrlenA(dst);
    while (slash > 0 && dst[slash - 1] != '\\')
        slash--;
    dst[slash] = 0;
    lstrcatA(dst, name);
}

static void read_config(void)
{
    op_config.width = GetPrivateProfileIntA("Display", "Width", 0, ini_path);
    op_config.height = GetPrivateProfileIntA("Display", "Height", 0, ini_path);
    op_config.widen_view = GetPrivateProfileIntA("Display", "WidenView", 1, ini_path);
    op_config.interface_4x3 = GetPrivateProfileIntA("Interface", "Keep4x3", 1, ini_path);
    op_config.hud_scale = GetPrivateProfileIntA("Interface", "HudScale", 100, ini_path);
    op_config.live_hud_scale = GetPrivateProfileIntA("Debug", "LiveHudScale", 0, ini_path);
    op_config.log_screens = GetPrivateProfileIntA("Debug", "LogScreens", 0, ini_path);
    op_config.show_keys = GetPrivateProfileIntA("Interface", "ShowKeys", 1, ini_path);
    op_config.keys_on_buttons = GetPrivateProfileIntA("Interface", "KeysOnButtons", 1, ini_path);
    op_config.responsive_orders = GetPrivateProfileIntA("Game", "ResponsiveOrders", 1, ini_path);
    op_config.log_orders = GetPrivateProfileIntA("Debug", "LogOrders", 0, ini_path);
    op_config.fast_loading = GetPrivateProfileIntA("Game", "FastLoading", 1, ini_path);
    op_config.health_show = GetPrivateProfileIntA("HealthBars", "Show", 0, ini_path);
    op_config.health_place = GetPrivateProfileIntA("HealthBars", "Place", 0, ini_path);
    op_config.health_colors = GetPrivateProfileIntA("HealthBars", "Colors", 0, ini_path);
    op_config.health_scale = GetPrivateProfileIntA("HealthBars", "Scale", 0, ini_path);
    op_config.log_health_bars = GetPrivateProfileIntA("Debug", "LogHealthBars", 0, ini_path);
    op_config.live_health_bars = GetPrivateProfileIntA("Debug", "LiveHealthBars", 0, ini_path);
    op_config.hero_bar = GetPrivateProfileIntA("Heroes", "Bar", 0, ini_path);
    op_config.hero_glow = GetPrivateProfileIntA("Heroes", "Glow", 0, ini_path);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(instance);

    GetModuleFileNameA(instance, module_path, MAX_PATH);
    sibling_path(ini_path, ".ini");
    sibling_path(log_path, ".log");
    log_file = CreateFileA(log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);

    op_log("The One Patch 0.11.1");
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
