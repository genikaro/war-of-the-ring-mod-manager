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
 *
 * The console screen, whose visible flag says "battlefield", is made at startup before the main
 * menu's scene loads, flag set, so the flag alone widened the menu's scene too: [Debug] LogViews
 * showed its projection at 1312 mrad instead of 1047. That drew the scene three quarters as big,
 * and what the game had worked out as visible with its own 60° stopped at the 4:3 area's edges,
 * as straight cuts. So nothing widens while the map is the menu's scene (MAP_PATH ends in
 * MenuScene.wor, set by 0x48DE01).
 */
#include "one_patch.h"

#define CAMERA_FOV_LOAD 0x557287   /* fld dword ptr [CAMERA_FOV], in 0x557212 */
static const BYTE camera_fov_code[6] = {0xD9, 0x05, 0x00, 0xD2, 0xB4, 0x00};
/* The map being played: a path object in the game's setup (0xB6A9B0), its UTF-16 text inline
 * at +0x14 (0x105 characters), copied in by 0x4033AF. */
#define MAP_PATH 0xB6A9C4
#define MAP_PATH_CHARS 0x105

int op_is_menu_scene(void)
{
    static const WCHAR name[] = L"menuscene.wor";
    const int name_len = (int)(sizeof name / sizeof *name) - 1;
    const volatile WCHAR *path = (const volatile WCHAR *)MAP_PATH;
    int len = 0;
    while (len < MAP_PATH_CHARS && path[len])
        len++;
    if (len < name_len || (len > name_len && path[len - name_len - 1] != L'\\' && path[len - name_len - 1] != L'/'))
        return 0;
    for (int i = 0; i < name_len; i++) {
        WCHAR c = path[len - name_len + i];
        if (c >= L'A' && c <= L'Z')
            c = (WCHAR)(c - L'A' + L'a');
        if (c != name[i])
            return 0;
    }
    return 1;
}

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
    if (op_is_menu_scene()) {
        static int logged_menu;
        if (!logged_menu) {
            logged_menu = 1;
            op_log("view: the main menu's scene keeps the game's field of view (%d mrad)", (int)(fov * 1000));
        }
        return fov;
    }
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

/* The main menu's scene (MenuScene.wor) places six "Mini Volcano" objects (Objects record 39, the
 * map's objects 86-91), several of them in mid-air: Mini Volcano 0, scaled 0.29, hangs 7.4 m up
 * 22 m in front of the camera. On a 4:3 screen they could pass for volcanoes on the flat band of
 * mountains behind the scene; on a wider one they hang in the sky. So once the scene has loaded
 * on a wide screen they are deleted, as the scripts' ObjectDeleteObject (0x4C82D8) does. */
#define OBJECT_MANAGER 0xBD9148
#define OBJECT_LIST    0xBD9150   /* the objects in play: first node; a node: +0 next, +8 the object */
#define OBJECT_DELETE  0x4D6FD1   /* ecx = OBJECT_MANAGER, the object on the stack; ret 4 */
#define OBJECT_TYPE    0xF0       /* its Objects record (set by 0x4D3432) */
#define OBJECT_HANDLE  0xA0       /* bit 20: being removed */
#define MINI_VOLCANO   39

void op_menu_scene_loaded(void)
{
    int w = 0, h = 0;
    op_screen_size(&w, &h);
    if (!op_is_menu_scene() || h <= 0 || w * 3 <= h * 4)
        return;
    BYTE *volcanoes[16];
    int count = 0;
    for (DWORD *node = *(DWORD **)OBJECT_LIST; node && count < 16; node = (DWORD *)node[0]) {
        BYTE *object = (BYTE *)node[2];
        if (object && *(int *)(object + OBJECT_TYPE) == MINI_VOLCANO &&
            !(*(DWORD *)(object + OBJECT_HANDLE) & (1u << 20)))
            volcanoes[count++] = object;
    }
    for (int i = 0; i < count; i++) {   /* deleting takes the object off the list */
        DWORD manager = OBJECT_MANAGER, fn = OBJECT_DELETE;
        __asm__ volatile("push %[object]\n\tcall *%[fn]"
                         : "+c"(manager)
                         : [object] "r"(volcanoes[i]), [fn] "r"(fn)
                         : "eax", "edx", "memory", "cc");
    }
    op_log("view: the main menu's scene without its %d floating volcanoes", count);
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
