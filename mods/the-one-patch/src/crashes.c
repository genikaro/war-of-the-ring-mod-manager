/*
 * Two crashes of the original game, found in the crash dumps it writes into its folder.
 *
 * In missions: a unit's path is shortened by finding the farthest waypoint it can walk to in a
 * straight line, walking back from the end, and removing the waypoints before it (0x4303BE).
 * The removal (0x4304E7) walks forward from the second waypoint until it meets the one found.
 * In two dumps (Siege of the Iron Hills) that waypoint was not ahead of it, so the loop ran off
 * the end of the list and read a null node (0x5301E4). The list code is correct, so why the
 * waypoint found was not ahead is not known. PATH_TRIM_SITE now checks that it is ahead before
 * removing anything, and otherwise leaves the path as it is, as when no shortcut is found. Only
 * a path that would have crashed the game is treated differently, so replays and multiplayer
 * stay in step.
 *
 * On quitting: the shutdown (0x402C27) frees the unit table (UNIT_TABLE, in 0x402D97) before it
 * tears down a manager (0xBC2948, in 0x402970) whose objects still look units up by id. The
 * lookup returned id * 0xF70 + the table, which is 0 by then, and the caller read that address
 * (0x404463). UNIT_SLOT_SITE now answers "no unit", which every caller handles. While a game
 * runs the table always exists.
 */
#include "one_patch.h"

#define PATH_TRIM_SITE 0x4304D7     /* edi = the waypoint found; before the removal loop */
#define PATH_REMOVE 0x4304E1        /* the removal loop */
#define PATH_KEEP 0x43051F          /* after it */
#define UNIT_SLOT_SITE 0x4044A0     /* in the lookup by id 0x404482: eax = index, below 1000 */
#define UNIT_SLOT 0x44817D          /* ecx = UNIT_TABLE, [esp+4] = index; ret 4 */
#define UNIT_TABLE 0xBC2AE0         /* +0 the units, 0 once freed */

static int path_guards;

void __cdecl op_path_guarded(void)
{
    path_guards++;
    if (path_guards <= 5 || path_guards % 100 == 0)
        op_log("crashes: a unit's path shortcut pointed behind it; path kept as it was (%d so far)", path_guards);
}

static int late_lookups;

void __cdecl op_unit_after_shutdown(void)
{
    if (!late_lookups++)
        op_log("crashes: a unit looked up after the unit table was freed (quitting); answered none");
}

DWORD op_path_remove = PATH_REMOVE, op_path_keep = PATH_KEEP, op_unit_slot = UNIT_SLOT;
extern void op_path_trim_stub(void), op_unit_slot_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* Replaces "mov edi, [esp+0x1C]; cmp [esp+0x18], edi; je PATH_KEEP" at PATH_TRIM_SITE, in the
     * function's own frame: [esp+0x18] the first waypoint, [esp+0x1C] the one found, [esp+0x28]
     * the second, where the removal starts. Nodes: +0 the next one. eax and ecx are free here. */
    ".globl _op_path_trim_stub\n"
    "_op_path_trim_stub:\n"
    "    mov edi, dword ptr [esp+0x1C]\n"
    "    cmp dword ptr [esp+0x18], edi\n"
    "    je 2f\n"
    "    mov eax, dword ptr [esp+0x28]\n"
    "    mov ecx, 100000\n"
    "1:  test eax, eax\n"
    "    jz 3f\n"
    "    cmp eax, edi\n"
    "    je 4f\n"
    "    mov eax, dword ptr [eax]\n"
    "    dec ecx\n"
    "    jnz 1b\n"
    "3:  pushad\n"
    "    call _op_path_guarded\n"
    "    popad\n"
    "2:  jmp dword ptr [_op_path_keep]\n"
    "4:  jmp dword ptr [_op_path_remove]\n"
    /* Replaces "push eax; mov ecx, UNIT_TABLE; call UNIT_SLOT; ret" at UNIT_SLOT_SITE. */
    ".globl _op_unit_slot_stub\n"
    "_op_unit_slot_stub:\n"
    "    cmp dword ptr [0xBC2AE0], 0\n"
    "    je 1f\n"
    "    push eax\n"
    "    mov ecx, 0xBC2AE0\n"
    "    call dword ptr [_op_unit_slot]\n"
    "    ret\n"
    "1:  pushad\n"
    "    call _op_unit_after_shutdown\n"
    "    popad\n"
    "    xor eax, eax\n"
    "    ret\n"
    ".att_syntax prefix\n");

void op_crashes_install(void)
{
    static const BYTE path_trim_code[] = {
        0x8B, 0x7C, 0x24, 0x1C,     /* mov edi, [esp+0x1C] */
        0x39, 0x7C, 0x24, 0x18,     /* cmp [esp+0x18], edi */
        0x74, 0x3E,                 /* je PATH_KEEP */
    };
    static const BYTE unit_slot_code[] = {
        0x50,                           /* push eax */
        0xB9, 0xE0, 0x2A, 0xBC, 0x00,   /* mov ecx, UNIT_TABLE */
        0xE8, 0xD2, 0x3C, 0x04, 0x00,   /* call UNIT_SLOT */
        0xC3,                           /* ret */
    };
    int patched = 0;
    patched += op_patch_jump(PATH_TRIM_SITE, path_trim_code, sizeof path_trim_code, op_path_trim_stub,
                             "path shortcut guard");
    patched += op_patch_jump(UNIT_SLOT_SITE, unit_slot_code, sizeof unit_slot_code, op_unit_slot_stub,
                             "unit lookup after shutdown");
    op_log("crashes: %d of 2 sites patched", patched);
}
