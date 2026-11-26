/*
 * launch.c - starts the original Rings.exe and loads mod DLLs into it before any of the game's
 * own code runs. Nothing is written into the game's folder.
 *
 * How: Rings.exe is created suspended, its entry point is replaced by a two-byte endless loop,
 * and the process is resumed until the main thread spins there. At that point Windows has
 * loaded the game's imports but the game itself has not started. Each mod DLL is then loaded
 * with LoadLibraryW in a remote thread, the entry point is restored and the game continues.
 * The programs using this are 32-bit because Rings.exe is 32-bit.
 */
#include "launch.h"

static WCHAR exe_path[MAX_PATH + 16], command[4096];

static int fail(WotrError *error, WotrResult result, int mod, DWORD code, HANDLE process)
{
    error->result = result;
    error->mod = mod;
    error->code = code;
    if (process)
        TerminateProcess(process, 1);
    return 0;
}

int wotr_launch(const WCHAR *game_dir, const WCHAR *const *dlls, int count, const WCHAR *args,
                WotrError *error)
{
    error->result = WOTR_OK;
    error->mod = -1;
    error->code = 0;
    if (count > WOTR_MAX_MODS)
        return fail(error, WOTR_TOO_MANY_MODS, -1, 0, NULL);

    int length = lstrlenW(game_dir);
    if (length == 0 || length >= MAX_PATH)
        return fail(error, WOTR_NO_GAME, -1, 0, NULL);
    lstrcpyW(exe_path, game_dir);
    if (exe_path[length - 1] != '\\')
        lstrcatW(exe_path, L"\\");
    lstrcatW(exe_path, L"Rings.exe");
    if (GetFileAttributesW(exe_path) == INVALID_FILE_ATTRIBUTES)
        return fail(error, WOTR_NO_GAME, -1, 0, NULL);
    for (int m = 0; m < count; m++)
        if (GetFileAttributesW(dlls[m]) == INVALID_FILE_ATTRIBUTES)
            return fail(error, WOTR_MOD_MISSING, m, 0, NULL);

    lstrcpyW(command, L"\"");
    lstrcatW(command, exe_path);
    lstrcatW(command, L"\"");
    if (args && *args && lstrlenW(command) + 1 + lstrlenW(args) < (int)(sizeof command / sizeof *command)) {
        lstrcatW(command, L" ");
        lstrcatW(command, args);
    }

    STARTUPINFOW si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof si;
    if (!CreateProcessW(exe_path, command, NULL, NULL, FALSE, count ? CREATE_SUSPENDED : 0, NULL,
                        game_dir, &si, &pi))
        return fail(error, WOTR_START_FAILED, -1, GetLastError(), NULL);
    if (count == 0) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 1;
    }

    /* Find the entry point: PEB -> image base -> PE header. */
    CONTEXT ctx = {0};
    ctx.ContextFlags = CONTEXT_FULL;
    DWORD base = 0, pe = 0, entry_rva = 0;
    if (!GetThreadContext(pi.hThread, &ctx) ||
        !ReadProcessMemory(pi.hProcess, (void *)(ctx.Ebx + 8), &base, 4, NULL) ||
        !ReadProcessMemory(pi.hProcess, (void *)(base + 0x3C), &pe, 4, NULL) ||
        !ReadProcessMemory(pi.hProcess, (void *)(base + pe + 0x28), &entry_rva, 4, NULL))
        return fail(error, WOTR_PREPARE_FAILED, -1, GetLastError(), pi.hProcess);
    BYTE *entry = (BYTE *)(base + entry_rva);

    /* Park the main thread on an endless loop at the entry point. */
    BYTE original[2], spin[2] = {0xEB, 0xFE};
    DWORD old_protect;
    if (!ReadProcessMemory(pi.hProcess, entry, original, 2, NULL) ||
        !VirtualProtectEx(pi.hProcess, entry, 2, PAGE_EXECUTE_READWRITE, &old_protect) ||
        !WriteProcessMemory(pi.hProcess, entry, spin, 2, NULL))
        return fail(error, WOTR_PREPARE_FAILED, -1, GetLastError(), pi.hProcess);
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
        return fail(error, WOTR_PREPARE_FAILED, -1, 0, pi.hProcess);

    /* Load each mod. kernel32 is mapped at the same address in every 32-bit process. */
    LPTHREAD_START_ROUTINE load_library =
        (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryW");
    for (int m = 0; m < count; m++) {
        int bytes = (lstrlenW(dlls[m]) + 1) * (int)sizeof(WCHAR);
        void *remote = VirtualAllocEx(pi.hProcess, NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!remote || !WriteProcessMemory(pi.hProcess, remote, dlls[m], bytes, NULL))
            return fail(error, WOTR_PREPARE_FAILED, m, GetLastError(), pi.hProcess);
        HANDLE thread = CreateRemoteThread(pi.hProcess, NULL, 0, load_library, remote, 0, NULL);
        if (!thread)
            return fail(error, WOTR_PREPARE_FAILED, m, GetLastError(), pi.hProcess);
        DWORD loaded = 0;
        WaitForSingleObject(thread, 30000);
        GetExitCodeThread(thread, &loaded);
        CloseHandle(thread);
        if (!loaded)
            return fail(error, WOTR_MOD_FAILED, m, 0, pi.hProcess);
    }

    /* Restore the entry point and let the game run. */
    WriteProcessMemory(pi.hProcess, entry, original, 2, NULL);
    VirtualProtectEx(pi.hProcess, entry, 2, old_protect, &old_protect);
    FlushInstructionCache(pi.hProcess, entry, 2);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}
