/*
 * Interface effects: the sprite effects that screens place as widgets, such as the two flames
 * that etch the runes into the ring on the loading screen.
 *
 * They live in a small 3D space of their own (the pool at 0xBF7900, drawn by 0x648594): the
 * camera stands at (0, -5, 0) looking along +y with z up, and an effect widget's position is a
 * point in that space (x across, z up). The menus' render (0x407B9D) and the game's HUD render
 * (0x4078D6) both draw them with a projection copied from the current camera (0x74FC30, which
 * the projection setter 0x5A9550 keeps), with the aspect replaced by 1.25. Two things go wrong
 * with that:
 *
 * - The field of view is whichever camera was set last. The loading screen's two flames, one
 *   per row of runes, follow the ring at the engine's default 45 degrees; they get it only for
 *   the first frame of the first load, then inherit 58 degrees from a camera the load sets up
 *   (60 after a mission, 75 with Hor+). That pulls their paths towards the screen's middle:
 *   both burn a row too high (the bottom row's flame on the top runes, the top row's above the
 *   ring) and stop short of the ring's ends. Menus now always use 45 degrees; the HUD keeps
 *   the battlefield camera's, without Hor+.
 * - The horizontal scale follows the screen width, so at 16:9 effects spread a third wider
 *   than the 4:3 interface they belong to. With Keep4x3 the projection is narrowed to it.
 */
#include "one_patch.h"

#define SET_PROJECTION     0x5A9550   /* [esp+4] = &{field of view, aspect, near, far, ...} */
#define MENU_EFFECTS_SITE  0x407D0B   /* call SET_PROJECTION before drawing effects, in 0x407B9D */
#define HUD_EFFECTS_SITE   0x407B3A   /* the same in 0x4078D6 */
#define MENU_EFFECTS_FOV   0.7853982f /* 45 degrees, the engine's default (0x74FC30) */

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

/* The projection the effects get: a copy of the caller's. Both renders set the effects' projection
 * from a struct of their own and, once the effects are drawn, set that same struct again with the
 * old aspect put back as the projection for the rest of the frame (0x407B60, 0x407D2B). Changed in
 * place, the struct took the effects' field of view along: the menus' scene was drawn with Hor+'s
 * narrowed 75° after the HUD's effects, and the menus' effects themselves started from 58°. */
static float effects_params[8];

float *__cdecl op_effects_camera(int hud, const float *caller)
{
    float *params = effects_params;
    for (int i = 0; i < 6; i++)
        params[i] = caller[i];
    float fov = hud ? op_unwidened_fov(params[0]) : MENU_EFFECTS_FOV;
    if (op_config.log_screens) {
        static int logged;
        if (logged < 6) {
            logged++;
            op_log("effects: %s camera fov %d -> %d mrad", hud ? "HUD" : "menu", (int)(params[0] * 1000),
                   (int)(fov * 1000));
        }
    }
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (op_config.interface_4x3 && h > 0 && w * 3 > h * 4) {
        /* Horizontal scale x (4:3 width / screen width), vertical scale unchanged: the
         * projection's x scale is 1/tan(fov/2) and its y scale that times the aspect. */
        float narrow = ((float)h * 4.0f / 3.0f) / (float)w;
        fov = 2.0f * x87_atan(x87_tan(fov * 0.5f) / narrow);
        params[1] /= narrow;
    }
    params[0] = fov;
    return params;
}

DWORD op_set_projection = SET_PROJECTION;
extern void op_menu_effects_camera_stub(void), op_hud_effects_camera_stub(void);

/* The caller's parameters are replaced, in its argument slot, by the patch's copy; the caller pops
 * the slot and does not read it again. */
#define EFFECTS_CAMERA_STUB(name, hud) \
    ".globl _" name "\n" \
    "_" name ":\n" \
    "    pushad\n" \
    "    push dword ptr [esp+36]\n"     /* the parameters, past the saved registers and the return */ \
    "    push " hud "\n" \
    "    call _op_effects_camera\n" \
    "    add esp, 8\n" \
    "    mov [esp+36], eax\n"           /* the copy, in the argument slot */ \
    "    popad\n" \
    "    jmp dword ptr [_op_set_projection]\n"

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    EFFECTS_CAMERA_STUB("op_menu_effects_camera_stub", "0")
    EFFECTS_CAMERA_STUB("op_hud_effects_camera_stub", "1")
    ".att_syntax prefix\n");

void op_effects_install(void)
{
    int patched = 0;
    patched += op_patch_call(MENU_EFFECTS_SITE, SET_PROJECTION, op_menu_effects_camera_stub, "menu effects camera");
    patched += op_patch_call(HUD_EFFECTS_SITE, SET_PROJECTION, op_hud_effects_camera_stub, "HUD effects camera");
    op_log("effects: %d of 2 sites patched", patched);
}
