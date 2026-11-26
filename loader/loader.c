/*
 * loader.exe - starts the original Rings.exe and loads mod DLLs into it before any of the
 * game's own code runs. Nothing is written into the game's folder.
 *
 *   loader.exe <game folder> <mod.dll> [<mod.dll> ...] [-- <arguments for Rings.exe>]
 *
 * How: Rings.exe is created suspended, its entry point is replaced by a two-byte endless
 * loop, and the process is resumed until the main thread spins there. At that point Windows
 * has loaded the game's imports but the game itself has not started. Each mod DLL is then
 * loaded with LoadLibraryA in a remote thread, the entry point is restored and the game
 * continues. This is a 32-bit program because Rings.exe is 32-bit.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define MAX_MODS 16

static HANDLE out;

static void say(const char *text)
{
    DWORD written;
    WriteFile(out, text, lstrlenA(text), &written, NULL);
}

static void die(const char *what, DWORD error, HANDLE process)
{
    char line[600];
    wsprintfA(line, "loader: %s (error %lu)\r\n", what, error);
    say(line);
    if (process)
        TerminateProcess(process, 1);
    ExitProcess(1);
}

/* Splits the command line in place: arguments are separated by spaces, double quotes group. */
static int split_args(char *line, char **argv, int max)
{
    int argc = 0;
    while (*line) {
        while (*line == ' ' || *line == '\t')
            line++;
        if (!*line)
            break;
        char *arg = line, *dst = line;
        int quoted = 0;
        while (*line && (quoted || (*line != ' ' && *line != '\t'))) {
            if (*line == '"')
                quoted = !quoted;
            else
                *dst++ = *line;
            line++;
        }
        if (*line)
            line++;
        *dst = 0;
        if (argc < max)
            argv[argc++] = arg;
    }
    return argc;
}

static char command_copy[32768];
static char exe_path[MAX_PATH], game_cmd[32768], mod_paths[MAX_MODS][MAX_PATH];

void __cdecl start(void)
{
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    lstrcpyA(command_copy, GetCommandLineA());

    char *argv[64];
    int argc = split_args(command_copy, argv, 64);
    if (argc < 3) {
        say("usage: loader.exe <game folder> <mod.dll> [<mod.dll> ...] [-- <game arguments>]\r\n");
        ExitProcess(2);
    }

    const char *game_dir = argv[1];
    lstrcpyA(exe_path, game_dir);
    lstrcatA(exe_path, "\\Rings.exe");
    if (GetFileAttributesA(exe_path) == INVALID_FILE_ATTRIBUTES)
        die("Rings.exe was not found in the game folder", 0, NULL);

    int mods = 0, i = 2;
    for (; i < argc && lstrcmpA(argv[i], "--") != 0; i++) {
        if (mods == MAX_MODS)
            die("too many mods", 0, NULL);
        if (!GetFullPathNameA(argv[i], MAX_PATH, mod_paths[mods], NULL) ||
            GetFileAttributesA(mod_paths[mods]) == INVALID_FILE_ATTRIBUTES)
            die("a mod DLL was not found", 0, NULL);
        mods++;
    }

    lstrcpyA(game_cmd, "\"");
    lstrcatA(game_cmd, exe_path);
    lstrcatA(game_cmd, "\"");
    for (i++; i < argc; i++) {
        lstrcatA(game_cmd, " ");
        lstrcatA(game_cmd, argv[i]);
    }

    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof si;
    if (!CreateProcessA(exe_path, game_cmd, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, game_dir, &si, &pi))
        die("could not start Rings.exe", GetLastError(), NULL);

    /* Find the entry point: PEB -> image base -> PE header. */
    CONTEXT ctx = {0};
    ctx.ContextFlags = CONTEXT_FULL;
    if (!GetThreadContext(pi.hThread, &ctx))
        die("GetThreadContext", GetLastError(), pi.hProcess);
    DWORD base = 0, pe = 0, entry_rva = 0;
    if (!ReadProcessMemory(pi.hProcess, (void *)(ctx.Ebx + 8), &base, 4, NULL) ||
        !ReadProcessMemory(pi.hProcess, (void *)(base + 0x3C), &pe, 4, NULL) ||
        !ReadProcessMemory(pi.hProcess, (void *)(base + pe + 0x28), &entry_rva, 4, NULL))
        die("could not read the game's header", GetLastError(), pi.hProcess);
    BYTE *entry = (BYTE *)(base + entry_rva);

    /* Park the main thread on an endless loop at the entry point. */
    BYTE original[2], spin[2] = {0xEB, 0xFE};
    DWORD old_protect;
    if (!ReadProcessMemory(pi.hProcess, entry, original, 2, NULL) ||
        !VirtualProtectEx(pi.hProcess, entry, 2, PAGE_EXECUTE_READWRITE, &old_protect) ||
        !WriteProcessMemory(pi.hProcess, entry, spin, 2, NULL))
        die("could not park the game at its entry point", GetLastError(), pi.hProcess);
    FlushInstructionCache(pi.hProcess, entry, 2);

    ResumeThread(pi.hThread);
    int parked = 0;
    for (int tries = 0; tries < 1000 && !parked; tries++) {
        Sleep(5);
        SuspendThread(pi.hThread);
        ctx.ContextFlags = CONTEXT_CONTROL;
        if (GetThreadContext(pi.hThread, &ctx) && ctx.Eip == (DWORD)entry)
            parked = 1;
        else
            ResumeThread(pi.hThread);
    }
    if (!parked)
        die("the game did not reach its entry point", 0, pi.hProcess);

    /* Load each mod. kernel32 is mapped at the same address in every 32-bit process. */
    LPTHREAD_START_ROUTINE load_library =
        (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA");
    for (int m = 0; m < mods; m++) {
        int length = lstrlenA(mod_paths[m]) + 1;
        void *remote = VirtualAllocEx(pi.hProcess, NULL, length, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!remote || !WriteProcessMemory(pi.hProcess, remote, mod_paths[m], length, NULL))
            die("could not pass a mod path to the game", GetLastError(), pi.hProcess);
        HANDLE thread = CreateRemoteThread(pi.hProcess, NULL, 0, load_library, remote, 0, NULL);
        if (!thread)
            die("could not start the mod loading thread", GetLastError(), pi.hProcess);
        DWORD loaded = 0;
        WaitForSingleObject(thread, 30000);
        GetExitCodeThread(thread, &loaded);
        CloseHandle(thread);
        if (!loaded)
            die("a mod DLL failed to load (see its log next to the DLL)", 0, pi.hProcess);
        say("loader: loaded ");
        say(mod_paths[m]);
        say("\r\n");
    }

    /* Restore the entry point and let the game run. */
    WriteProcessMemory(pi.hProcess, entry, original, 2, NULL);
    VirtualProtectEx(pi.hProcess, entry, 2, old_protect, &old_protect);
    FlushInstructionCache(pi.hProcess, entry, 2);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    say("loader: game started\r\n");
    ExitProcess(0);
}
