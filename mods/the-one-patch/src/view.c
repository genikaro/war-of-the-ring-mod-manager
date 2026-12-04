/*
 * Hor+: a wide screen shows more of the battlefield to the sides.
 *
 * The game's projection (0x5A9274) treats its field of view as horizontal: the width seen is
 * fixed and the height follows from the aspect ratio, so a 16:9 screen saw the same width as
 * 4:3 and less height. The main camera (0x557212) loads that field of view from CAMERA_FOV
 * just before building its projection; the patch widens it there so the vertical view is the
 * one a 4:3 screen would have:
 *
 *     tan(fov' / 2) = tan(fov / 2) * (screen aspect) / (4/3)
 *
 * The projection setter (0x5A9550) derives the culling frustum from the same values, so what
 * is drawn and what is culled stay in step. On the battlefield only: the main menu's 3D scene
 * and the cutscenes keep the game's framing.
 */
#include "one_patch.h"

#define CAMERA_FOV_LOAD 0x557287   /* fld dword ptr [CAMERA_FOV], in 0x557212 */
static const BYTE camera_fov_code[6] = {0xD9, 0x05, 0x00, 0xD2, 0xB4, 0x00};

static float x87_tan(float x)
{
    float r;
    __asm__("fptan\n\tfstp %%st(0)" : "=t"(r) : "0"(x));
    return r;
}

static float x87_atan(float x)
{
    float r;
    __asm__("fld1\n\tfpatan" : "=t"(r) : "0"(x));
    return r;
}

static float last_fov, last_wide;

float op_unwidened_fov(float fov)
{
    return last_wide != 0.0f && fov == last_wide ? last_fov : fov;
}

float __cdecl op_camera_fov(float fov, BYTE *camera)
{
    /* Not the main menu's scene or the cutscenes: they were framed for 4:3, and widening them
     * shows the empty space around their sets. */
    (void)camera;
    if (!op_view_widens())
        return fov;
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (h <= 0 || w * 3 <= h * 4)
        return fov;
    float widen = (3.0f * (float)w) / (4.0f * (float)h);
    float wide = 2.0f * x87_atan(x87_tan(fov * 0.5f) * widen);
    last_fov = fov;
    last_wide = wide;
    static int logged;
    if (logged < 1) {
        logged++;
        op_log("view: camera fov %d -> %d mrad at %dx%d", (int)(fov * 1000), (int)(wide * 1000), w, h);
    }
    return wide;
}

extern void op_camera_fov_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* Replaces "fld [CAMERA_FOV]": leaves the widened field of view in st(0). */
    ".globl _op_camera_fov_stub\n"
    "_op_camera_fov_stub:\n"
    "    push eax\n"
    "    push ecx\n"
    "    push edx\n"
    "    push esi\n"                                   /* the camera */
    "    push dword ptr ds:[0xB4D200]\n"
    "    call _op_camera_fov\n"
    "    add esp, 8\n"
    "    pop edx\n"
    "    pop ecx\n"
    "    pop eax\n"
    "    ret\n"
    ".att_syntax prefix\n");

void op_view_install(void)
{
    if (!op_config.widen_view) {
        op_log("view: 4:3 field of view (WidenView=0)");
        return;
    }
    BYTE code[6] = {0xE8, 0, 0, 0, 0, 0x90};
    *(DWORD *)(code + 1) = (DWORD)op_camera_fov_stub - (CAMERA_FOV_LOAD + 5);
    int ok = op_patch_bytes(CAMERA_FOV_LOAD, camera_fov_code, code, 6, "camera field of view");
    op_log("view: Hor+%s", ok ? "" : " NOT applied");
}
