/*
 * Faster loading: a file the game reads a field at a time is read whole, and the rest of its
 * reads come from memory.
 *
 * Every file the game reads is a file object (FILE_READ, FILE_SEEK, FILE_TELL, FILE_SIZE,
 * FILE_CLOSE; KIND: 1 a file on disk, 2 an entry in an archive, 3 a buffer in memory). A read
 * of a file on disk is SetErrorMode, ReadFile, SetErrorMode; a read of an archive entry also
 * seeks the archive's own file (0x596E9A), with GetFileSize and SetFilePointer. Most of the
 * game's readers read 4 bytes at a time, so loading spends its time in system calls.
 *
 * The game handles kind 3 everywhere: reads and seeks within the buffer, and FILE_CLOSE frees it
 * when OWNED is set. So the patch counts the small reads of each file on disk or archive entry
 * that is only read, in two bytes the game never uses (SMALL_READS, STATE), and at the
 * SMALL_READS_WHOLE-th reads the whole file with one read, closes the file or entry and turns
 * the object into kind 3 at the same position. A file whose reader reads only a header, or reads
 * in big blocks (music, speech), is left as it is. Left as they are too:
 *
 * - files over MAX_WHOLE;
 * - the archives' own files, read by every entry in them (marked when opened at
 *   ARCHIVE_OPEN_SITE);
 * - movies, whose handle Bink reads directly (marked when MOVIE_HANDLE_SITE takes it).
 *
 * FILE_CLOSE, which every open calls first, clears the two bytes. The game gets the same bytes
 * either way.
 *
 * Then most of a map's load was waiting for the loading screen's flames, which run along the
 * ring's runes to show the progress. The loader raises the target as it goes and, once done,
 * sleeps in 50 ms steps until the flames reach the end (0x413578). The loading screen
 * (FLAMES_UPDATE, every frame) moves them toward the target at most 0.00025 of the ring per ms,
 * a whole ring in 4 s, with the step smoothed by 1% per frame: in game that wait was 1.4-3.1 s
 * of each load, with the game in its loading state. FLAMES_SPEED_SITE and FLAMES_SMOOTH_SITE
 * now multiply by the patch's own constants (the game's are shared with other code): at most
 * 0.002 per ms, a whole ring in 0.5 s, smoothed by 10% per frame. The flames still follow the
 * real progress; they just keep up with it.
 *
 * [Game] FastLoading=0 turns both off; the log says how long the database and each map took to
 * load either way.
 */
#include "one_patch.h"

#define FILE_READ 0x594CE0      /* ecx = file, (buffer, size, count); ret 0xC; al = read all */
#define FILE_READ_RESUME 0x594CE5
#define FILE_SEEK 0x594E72      /* ecx = file, (offset low, high); ret 8 */
#define FILE_TELL 0x594F75      /* ecx = file, (&position, 64-bit); ret 4 */
#define FILE_SIZE 0x5950DB      /* ecx = file, esi = &size (32-bit) */
#define FILE_CLOSE 0x59516C     /* ecx = file; also called first by every open */
#define FILE_CLOSE_RESUME 0x595171
#define FILE_HANDLE 0x5951F0    /* eax = file: its handle if a file on disk */
#define DISK_OPEN 0x5947AF      /* ecx = file, (name); ret 4 */
#define GAME_NEW 0x6CEF12       /* cdecl (size): memory that FILE_CLOSE frees */
#define GAME_FREE 0x6CF19F      /* cdecl (memory) */

#define ARCHIVE_OPEN_SITE 0x59650E  /* call DISK_OPEN: an archive opens its own file (0x5964FF) */
#define MOVIE_HANDLE_SITE 0x6646DC  /* call FILE_HANDLE: Bink takes a movie's handle (0x66465D) */
#define DATABASE_SITE 0x66B379      /* call DATABASE_LOAD */
#define DATABASE_LOAD 0x66B3B0      /* the Database tables; no arguments */
#define MAP_LOAD_SITE 0x412AB0      /* call MAP_LOAD, on the loading thread, over and over */
#define MAP_LOAD 0x412ADF           /* a map, its scripts, models and sounds; no arguments */
#define MAP_TO_LOAD 0x80E466        /* byte: MAP_LOAD loads a map only while it is set */
#define FLAMES_UPDATE 0x4ADBFF      /* the loading screen's flames, every frame */
#define FLAMES_SPEED_SITE 0x4ADC30  /* fmul [0x72A78C]: elapsed ms -> share of the ring */
#define FLAMES_SMOOTH_SITE 0x4ADC70 /* fmul [0x72A598]: share of the new step taken per frame */

/* The file object. */
#define KIND 0x00
#define WRITABLE 0x04               /* byte: opened for writing */
#define SMALL_READS 0x05            /* byte, ours: small reads so far */
#define STATE 0x06                  /* byte, ours: 1 = leave the file as it is */
#define DATA 0x228                  /* kind 3: the buffer */
#define SIZE 0x22C                  /* kind 3: its size */
#define POS 0x230                   /* kind 3: the position */
#define OWNED 0x234                 /* byte, kind 3: FILE_CLOSE frees DATA */

#define SMALL_READ 64
#define SMALL_READS_WHOLE 32
#define MAX_WHOLE (32 * 1024 * 1024)

DWORD op_file_read_resume = FILE_READ_RESUME, op_file_close_resume = FILE_CLOSE_RESUME,
      op_file_seek = FILE_SEEK, op_file_tell = FILE_TELL, op_file_size = FILE_SIZE,
      op_file_close = FILE_CLOSE, op_file_handle = FILE_HANDLE, op_disk_open = DISK_OPEN,
      op_game_new = GAME_NEW, op_game_free = GAME_FREE, op_database_load = DATABASE_LOAD,
      op_map_load = MAP_LOAD;
extern void op_file_read_stub(void), op_file_read_original(void), op_file_close_stub(void),
    op_archive_open_stub(void), op_movie_handle_stub(void), op_database_stub(void), op_map_load_stub(void);

static int fast;
/* Counted from several threads (loading, the game, sound); approximate is enough for the log. */
static volatile LONG files_whole, kb_whole, files_too_large;

static int file_size(BYTE *file, DWORD *size)
{
    int ok;
    __asm__ volatile("call *%[fn]"
                     : "=a"(ok), "+c"(file), "+S"(size)
                     : [fn] "m"(op_file_size)
                     : "edx", "memory", "cc");
    return ok & 0xFF;
}

static int file_tell(BYTE *file, unsigned long long *position)
{
    int ok;
    __asm__ volatile("push %[p]\n\tcall *%[fn]"
                     : "=a"(ok), "+c"(file)
                     : [p] "r"(position), [fn] "m"(op_file_tell)
                     : "edx", "memory", "cc");
    return ok & 0xFF;
}

static int file_seek(BYTE *file, DWORD offset)
{
    int ok;
    __asm__ volatile("push $0\n\tpush %[o]\n\tcall *%[fn]"
                     : "=a"(ok), "+c"(file)
                     : [o] "r"(offset), [fn] "m"(op_file_seek)
                     : "edx", "memory", "cc");
    return ok & 0xFF;
}

/* The game's own read, past the hook. */
static int file_read(BYTE *file, void *buffer, DWORD size)
{
    int ok;
    DWORD fn = (DWORD)op_file_read_original;
    __asm__ volatile("push $1\n\tpush %[s]\n\tpush %[b]\n\tcall *%[fn]"
                     : "=a"(ok), "+c"(file)
                     : [s] "r"(size), [b] "r"(buffer), [fn] "r"(fn)
                     : "edx", "memory", "cc");
    return ok & 0xFF;
}

static void file_close(BYTE *file)
{
    __asm__ volatile("call *%[fn]"
                     : "+c"(file)
                     : [fn] "m"(op_file_close)
                     : "eax", "edx", "memory", "cc");
}

static BYTE *game_new(DWORD size)
{
    return ((void *(__cdecl *)(DWORD))op_game_new)(size);
}

static void game_free(void *memory)
{
    ((void(__cdecl *)(void *))op_game_free)(memory);
}

/* Reads the whole file and turns it into a buffer in memory at the same position. */
static void read_whole(BYTE *file)
{
    DWORD size;
    unsigned long long position;
    if (!file_size(file, &size) || !file_tell(file, &position) || position > size || size == 0)
        return;
    if (size > MAX_WHOLE) {
        __atomic_fetch_add(&files_too_large, 1, __ATOMIC_RELAXED);
        return;
    }
    BYTE *data = game_new(size);
    if (!data)
        return;
    if (!file_seek(file, 0) || !file_read(file, data, size)) {
        game_free(data);
        file_seek(file, (DWORD)position);
        return;
    }
    file_close(file);
    *(DWORD *)(file + KIND) = 3;
    *(BYTE **)(file + DATA) = data;
    *(DWORD *)(file + SIZE) = size;
    *(DWORD *)(file + POS) = (DWORD)position;
    file[OWNED] = 1;
    __atomic_fetch_add(&files_whole, 1, __ATOMIC_RELAXED);
    __atomic_fetch_add(&kb_whole, (LONG)((size + 1023) / 1024), __ATOMIC_RELAXED);
}

/* Before every read. */
void __cdecl op_file_reading(BYTE *file, DWORD size, DWORD count)
{
    DWORD kind = *(volatile DWORD *)(file + KIND);
    if (!fast || (kind != 1 && kind != 2) || file[WRITABLE] || file[STATE])
        return;
    if (size > SMALL_READ || count > SMALL_READ || size * count > SMALL_READ)
        return;
    if (++file[SMALL_READS] < SMALL_READS_WHOLE)
        return;
    file[STATE] = 1;    /* once */
    read_whole(file);
}

/* Load times, from the performance counter (32 bits of it: minutes at 10 MHz, enough here). */
static DWORD ticks_per_ms;

static DWORD now_ticks(void)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.LowPart;
}

static int ms_since(DWORD start)
{
    return ticks_per_ms ? (int)((now_ticks() - start) / ticks_per_ms) : 0;
}

static DWORD database_start;

void __cdecl op_database_begin(void)
{
    database_start = now_ticks();
}

void __cdecl op_database_end(void)
{
    op_log("loading: database loaded in %d ms; %d files read whole so far (%d KB)", ms_since(database_start),
           (int)files_whole, (int)kb_whole);
}

static DWORD map_start;
static LONG map_files, map_kb, map_too_large;
static int map_loading;

/* The loading thread calls MAP_LOAD all the time; it returns at once unless MAP_TO_LOAD is set. */
void __cdecl op_map_load_begin(void)
{
    map_loading = *(volatile BYTE *)MAP_TO_LOAD != 0;
    if (!map_loading)
        return;
    map_start = now_ticks();
    map_files = files_whole;
    map_kb = kb_whole;
    map_too_large = files_too_large;
}

void __cdecl op_map_load_end(int loaded)
{
    if (!map_loading)
        return;
    op_log("loading: map %s in %d ms; %d files read whole (%d KB), %d left as they were (over 32 MB)",
           (loaded & 0xFF) ? "loaded" : "not loaded", ms_since(map_start), (int)(files_whole - map_files),
           (int)(kb_whole - map_kb), (int)(files_too_large - map_too_large));
    if (loaded & 0xFF)
        op_menu_scene_loaded();
}

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* FILE_READ (ecx = file; [esp+4] buffer, [esp+8] size, [esp+0xC] count), then the game's. */
    ".globl _op_file_read_stub\n"
    "_op_file_read_stub:\n"
    "    push ecx\n"
    "    push dword ptr [esp+0x10]\n"
    "    push dword ptr [esp+0x10]\n"
    "    push ecx\n"
    "    call _op_file_reading\n"
    "    add esp, 12\n"
    "    pop ecx\n"
    /* The replaced instructions, then the rest of FILE_READ: also its hook-free entry. */
    ".globl _op_file_read_original\n"
    "_op_file_read_original:\n"
    "    push ebp\n"
    "    mov ebp, esp\n"
    "    push ecx\n"
    "    push ecx\n"
    "    jmp dword ptr [_op_file_read_resume]\n"
    /* FILE_CLOSE (ecx = file): our two bytes cleared, then the game's. */
    ".globl _op_file_close_stub\n"
    "_op_file_close_stub:\n"
    "    mov word ptr [ecx+5], 0\n"
    "    push ebp\n"
    "    mov ebp, esp\n"
    "    push ecx\n"
    "    push esi\n"
    "    jmp dword ptr [_op_file_close_resume]\n"
    /* Replaces "call DISK_OPEN" (ecx = the archive's file, [esp+4] = name): marked once open. */
    ".globl _op_archive_open_stub\n"
    "_op_archive_open_stub:\n"
    "    push ecx\n"
    "    push dword ptr [esp+8]\n"
    "    call dword ptr [_op_disk_open]\n"
    "    pop ecx\n"
    "    test al, al\n"
    "    jz 1f\n"
    "    mov byte ptr [ecx+6], 1\n"
    "1:  ret 4\n"
    /* Replaces "call FILE_HANDLE" (eax = the movie's file): marked, then its handle. */
    ".globl _op_movie_handle_stub\n"
    "_op_movie_handle_stub:\n"
    "    mov byte ptr [eax+6], 1\n"
    "    jmp dword ptr [_op_file_handle]\n"
    /* Replace "call DATABASE_LOAD" and "call MAP_LOAD": timed. Neither takes arguments. */
    ".globl _op_database_stub\n"
    "_op_database_stub:\n"
    "    pushad\n"
    "    call _op_database_begin\n"
    "    popad\n"
    "    call dword ptr [_op_database_load]\n"
    "    pushad\n"
    "    call _op_database_end\n"
    "    popad\n"
    "    ret\n"
    ".globl _op_map_load_stub\n"
    "_op_map_load_stub:\n"
    "    pushad\n"
    "    call _op_map_load_begin\n"
    "    popad\n"
    "    call dword ptr [_op_map_load]\n"
    "    pushad\n"
    "    push eax\n"
    "    call _op_map_load_end\n"
    "    add esp, 4\n"
    "    popad\n"
    "    ret\n"
    ".att_syntax prefix\n");

/* The flames' speed (ring per ms) and smoothing (per frame); the game's are 0.00025 and 0.01. */
float op_flames_speed = 0.002f, op_flames_smooth = 0.1f;

static void flames_install(void)
{
    static const BYTE speed_code[] = {0xD8, 0x0D, 0x8C, 0xA7, 0x72, 0x00};   /* fmul [0x72A78C] */
    static const BYTE smooth_code[] = {0xD8, 0x0D, 0x98, 0xA5, 0x72, 0x00};  /* fmul [0x72A598] */
    BYTE speed[6] = {0xD8, 0x0D}, smooth[6] = {0xD8, 0x0D};
    *(DWORD *)(speed + 2) = (DWORD)&op_flames_speed;
    *(DWORD *)(smooth + 2) = (DWORD)&op_flames_smooth;
    const BYTE *now = (const BYTE *)FLAMES_SMOOTH_SITE;
    for (int i = 0; i < (int)sizeof smooth_code; i++)
        if (now[i] != smooth_code[i]) {
            op_log("loading: flames skipped, the loading screen's code is not the expected one");
            return;
        }
    /* Both or neither: the speed alone, with the slow smoothing, would hardly help. */
    if (!op_patch_bytes(FLAMES_SPEED_SITE, speed_code, speed, sizeof speed, "loading screen flames speed"))
        return;
    op_patch_bytes(FLAMES_SMOOTH_SITE, smooth_code, smooth, sizeof smooth, "loading screen flames smoothing");
    op_log("loading: the loading screen's flames keep up with the load (a whole ring in 0.5 s, not 4 s)");
}

void op_loading_install(void)
{
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    ticks_per_ms = freq.HighPart ? 0 : freq.LowPart / 1000;
    int timed = op_patch_call(DATABASE_SITE, DATABASE_LOAD, op_database_stub, "database load time");
    timed += op_patch_call(MAP_LOAD_SITE, MAP_LOAD, op_map_load_stub, "map load time");
    op_log("loading: %d of 2 load times logged", timed);

    if (!op_config.fast_loading) {
        op_log("loading: the game's own reads and loading screen ([Game] FastLoading=0)");
        return;
    }
    flames_install();
    static const BYTE read_code[] = {0x55, 0x8B, 0xEC, 0x51, 0x51, 0x53, 0x8B, 0xD9};
    static const BYTE close_code[] = {0x55, 0x8B, 0xEC, 0x51, 0x56, 0x8B, 0xF1};
    static const BYTE archive_open_code[] = {0xE8, 0x9C, 0xE2, 0xFF, 0xFF};
    static const BYTE movie_handle_code[] = {0xE8, 0x0F, 0x0B, 0xF3, 0xFF};
    const BYTE *code;
    /* All four or none: a read hook without the marks would read archives and movies whole. */
    code = (const BYTE *)FILE_READ;
    for (int i = 0; i < (int)sizeof read_code; i++)
        if (code[i] != read_code[i])
            goto mismatch;
    code = (const BYTE *)FILE_CLOSE;
    for (int i = 0; i < (int)sizeof close_code; i++)
        if (code[i] != close_code[i])
            goto mismatch;
    code = (const BYTE *)ARCHIVE_OPEN_SITE;
    for (int i = 0; i < (int)sizeof archive_open_code; i++)
        if (code[i] != archive_open_code[i])
            goto mismatch;
    code = (const BYTE *)MOVIE_HANDLE_SITE;
    for (int i = 0; i < (int)sizeof movie_handle_code; i++)
        if (code[i] != movie_handle_code[i])
            goto mismatch;

    /* The marks and the clearing first, so the read hook never sees a file without them. */
    op_patch_call(ARCHIVE_OPEN_SITE, DISK_OPEN, op_archive_open_stub, "archive files kept as they are");
    op_patch_call(MOVIE_HANDLE_SITE, FILE_HANDLE, op_movie_handle_stub, "movie files kept as they are");
    op_patch_jump(FILE_CLOSE, close_code, sizeof close_code, op_file_close_stub, "file close");
    fast = 1;
    op_patch_jump(FILE_READ, read_code, sizeof read_code, op_file_read_stub, "file read");
    op_log("loading: 4 of 4 sites patched; files read a field at a time are read whole ([Game] FastLoading=1)");
    return;
mismatch:
    op_log("loading: skipped, the file code is not the expected one; the game's own reads");
}
