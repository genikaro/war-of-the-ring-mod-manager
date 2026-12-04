/*
 * The ground is drawn to the screen's edges from a game's first frame.
 *
 * The terrain keeps a list of its visible patches, made by walking its quadtree against the
 * culling frustum (0x641E9B, from TERRAIN_REFRESH 0x6353B4). The game remakes the list only
 * when the camera says it moved: at the start of each battlefield frame (CAMERA_MOVED_SITES)
 * it asks the camera (CAMERA_MOVED: the "placed" flag at +2, else the "moved" flag at +0x28)
 * and, if so, remakes the list with the frustum set at that moment, the one the previous
 * frame's render left. The render rebuilds the camera's projection every frame (0x556C3B,
 * 0x556BB8), so the picture follows a new field of view at once; the list does not:
 *
 * - The list is made while the map loads, before the console is shown and Hor+ widens the
 *   view: with the 4:3 field of view. Then the picture is wider, and the sides of a wide screen
 *   had no ground until the camera moved.
 * - The camera's first request (+2, set when it is placed) can be answered while the frustum
 *   is still the loading screen's, which sees none of the map: no ground at all.
 *
 * So the patch keeps a copy of the view and projection (VIEW_STATE: eye, target and up, then
 * field of view, aspect, near and far) as they were when the list was last remade, and
 * answers that the camera moved whenever they differ now. The game then remakes the list with
 * the battlefield's frustum, as it does after a scroll.
 */
#include "one_patch.h"

#define CAMERA_MOVED 0x556E11      /* eax = camera: al = 1 if it was placed (clears +2) or moved (+0x28) */
#define MAP 0xB6BC30               /* the battlefield's map, 0 when none is loaded */
#define VIEW_STATE 0x74FC00        /* eye, target, up (4 floats each), the projection (6 floats) */
#define VIEW_STATE_SIZE 0x48
#define CAMERA_ENABLED 0x00        /* byte: the camera was placed on the map (0x556767) */

static const DWORD camera_moved_sites[] = {
    0x40602A,   /* in the battlefield frame 0x405FCB, before TERRAIN_REFRESH at 0x406041 */
    0x406A62,   /* in the other battlefield frame 0x4069FE, before 0x406A79 */
};

static BYTE seen[VIEW_STATE_SIZE];   /* VIEW_STATE when the list was last remade */
static int refreshes;

int __cdecl op_camera_moved(BYTE *camera)
{
    DWORD fn = CAMERA_MOVED;
    int moved;
    __asm__ volatile("call *%2" : "=a"(moved) : "0"(camera), "r"(fn) : "memory", "cc");
    moved &= 0xFF;
    /* Placed on a loaded map: the game has made the list once already. The main menu's scene
     * never places its camera, and its list was made while it loaded, from whatever frustum the
     * loading screen left (with Keep4x3, its effects' narrowed one): its mountains stopped at a
     * straight line, x = 236 of 1920, while the soldiers in front went on. */
    if ((!camera[CAMERA_ENABLED] && !op_is_menu_scene()) || !*(volatile DWORD *)MAP)
        return moved;
    const volatile BYTE *now = (const volatile BYTE *)VIEW_STATE;
    int same = 1;
    for (int i = 0; i < VIEW_STATE_SIZE; i++)
        if (seen[i] != now[i]) {
            same = 0;
            break;
        }
    if (same)
        return moved;
    for (int i = 0; i < VIEW_STATE_SIZE; i++)
        seen[i] = now[i];
    if (moved)
        return moved;
    /* A few times per game is expected; a count that keeps growing means every frame. */
    refreshes++;
    if (refreshes <= 8)
        op_log("terrain: visible ground remade for a new view (fov %d mrad, aspect %d/1000)",
               (int)(*(const volatile float *)(VIEW_STATE + 0x30) * 1000.0f),
               (int)(*(const volatile float *)(VIEW_STATE + 0x34) * 1000.0f));
    else if (refreshes == 100 || refreshes == 1000 || refreshes == 10000)
        op_log("terrain: visible ground remade %d times by the patch", refreshes);
    return 1;
}

extern void op_camera_moved_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* Replaces "call CAMERA_MOVED" (eax = camera): al = 1 to remake the terrain's list. */
    ".globl _op_camera_moved_stub\n"
    "_op_camera_moved_stub:\n"
    "    push ecx\n"
    "    push edx\n"
    "    push eax\n"
    "    call _op_camera_moved\n"
    "    add esp, 4\n"
    "    pop edx\n"
    "    pop ecx\n"
    "    ret\n"
    ".att_syntax prefix\n");

void op_terrain_install(void)
{
    int patched = 0;
    for (int i = 0; i < (int)(sizeof camera_moved_sites / sizeof *camera_moved_sites); i++)
        patched += op_patch_call(camera_moved_sites[i], CAMERA_MOVED, op_camera_moved_stub, "terrain refresh");
    op_log("terrain: %d of 2 sites patched", patched);
}
