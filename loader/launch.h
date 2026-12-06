/*
 * Starting Rings.exe with mod DLLs loaded into it before any of the game's own code runs.
 * Shared by loader.exe (the command line) and ModManager.exe (the window).
 */
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define WOTR_MAX_MODS 16
#define WOTR_LOAD_TIMEOUT 30000   /* ms a mod DLL may take to load */

typedef enum {
    WOTR_OK,
    WOTR_NO_GAME,           /* Rings.exe is not in the game folder */
    WOTR_TOO_MANY_MODS,
    WOTR_MOD_MISSING,       /* a mod DLL does not exist (mod) */
    WOTR_START_FAILED,      /* Windows could not start Rings.exe (code) */
    WOTR_PREPARE_FAILED,    /* reading the header, parking or injecting failed (code) */
    WOTR_MOD_FAILED,        /* LoadLibraryW returned NULL in the game (mod) */
    WOTR_MOD_TIMEOUT        /* the mod DLL did not finish loading in WOTR_LOAD_TIMEOUT (mod) */
} WotrResult;

typedef struct {
    WotrResult result;
    int mod;                /* index into dlls of the mod concerned, or -1 */
    DWORD code;             /* GetLastError() where Windows gave one, else 0 */
} WotrError;

/*
 * Starts <game_dir>\Rings.exe with each of dlls[0..count) loaded, in order, before the game's
 * entry point runs; count may be 0 (the plain game). args, which may be NULL, is appended to
 * the game's command line. Returns 1 when the game is running; 0 with *error filled in, and
 * the half-started game closed, when not.
 */
int wotr_launch(const WCHAR *game_dir, const WCHAR *const *dlls, int count, const WCHAR *args,
                WotrError *error);
