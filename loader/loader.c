/*
 * loader.exe - starts the original Rings.exe with mod DLLs loaded into it (see launch.c). The
 * command-line way in, for development; players use ModManager.exe.
 *
 *   loader.exe <game folder> <mod.dll> [<mod.dll> ...] [-- <arguments for Rings.exe>]
 */
#include "launch.h"
#include <shellapi.h>

static HANDLE out;
static WCHAR mod_paths[WOTR_MAX_MODS][MAX_PATH], game_args[4096];
static const WCHAR *mods[WOTR_MAX_MODS];

static void say(const char *text)
{
    DWORD written;
    WriteFile(out, text, lstrlenA(text), &written, NULL);
}

static void say_wide(const WCHAR *text)
{
    char utf8[MAX_PATH * 3];
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof utf8, NULL, NULL);
    if (n > 1) {
        DWORD written;
        WriteFile(out, utf8, n - 1, &written, NULL);
    }
}

__attribute__((noreturn)) static void die(const char *what, DWORD error)
{
    char line[300];
    wsprintfA(line, "loader: %s (error %lu)\r\n", what, error);
    say(line);
    ExitProcess(1);
}

void __cdecl start(void)
{
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    int argc = 0;
    WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc < 3) {
        say("usage: loader.exe <game folder> <mod.dll> [<mod.dll> ...] [-- <game arguments>]\r\n");
        ExitProcess(2);
    }

    int count = 0, i = 2;
    for (; i < argc && !(argv[i][0] == '-' && argv[i][1] == '-' && !argv[i][2]); i++) {
        if (count == WOTR_MAX_MODS)
            die("too many mods", 0);
        if (!GetFullPathNameW(argv[i], MAX_PATH, mod_paths[count], NULL))
            die("a mod DLL was not found", GetLastError());
        mods[count] = mod_paths[count];
        count++;
    }
    for (i++; i < argc; i++) {
        if (lstrlenW(game_args) + 1 + lstrlenW(argv[i]) >= (int)(sizeof game_args / sizeof *game_args))
            die("the game arguments are too long", 0);
        if (game_args[0])
            lstrcatW(game_args, L" ");
        lstrcatW(game_args, argv[i]);
    }

    WotrError error;
    if (!wotr_launch(argv[1], mods, count, game_args, &error)) {
        switch (error.result) {
        case WOTR_NO_GAME: die("Rings.exe was not found in the game folder", 0);
        case WOTR_TOO_MANY_MODS: die("too many mods", 0);
        case WOTR_MOD_MISSING: die("a mod DLL was not found", 0);
        case WOTR_START_FAILED: die("could not start Rings.exe", error.code);
        case WOTR_MOD_FAILED: die("a mod DLL failed to load (see its log next to the DLL)", 0);
        case WOTR_MOD_TIMEOUT: die("a mod DLL did not finish loading in 30 seconds; the game was closed", 0);
        default: die("could not prepare the game for the mods", error.code);
        }
    }
    for (int m = 0; m < count; m++) {
        say("loader: loaded ");
        say_wide(mods[m]);
        say("\r\n");
    }
    say("loader: game started\r\n");
    ExitProcess(0);
}
