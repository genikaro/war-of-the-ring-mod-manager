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
 * is drawn and what is culled stay in step. On the battlefield only: the cutscenes keep the
 * game's framing.
 *
 * The main menu's scene was framed for the original 45°. The widescreen Rings.exe raised the
 * camera's field of view to 60° for every view, so the menu's set filled only the middle 75% of
 * the width, at any aspect, with empty space at its sides. While the menu's scene is the map
 * (MAP_PATH ends in MenuScene.wor, set by 0x48DE01), the field of view is at most MENU_FOV.
 * [Debug] MenuFov (milliradians) changes it, for tuning.
 */
#include "one_patch.h"

#define CAMERA_FOV_LOAD 0x557287   /* fld dword ptr [CAMERA_FOV], in 0x557212 */
static const BYTE camera_fov_code[6] = {0xD9, 0x05, 0x00, 0xD2, 0xB4, 0x00};
/* The map being played: a path object in the game's setup (0xB6A9B0), its UTF-16 text inline
 * at +0x14 (0x105 characters), copied in by 0x4033AF. */
#define MAP_PATH 0xB6A9C4
#define MAP_PATH_CHARS 0x105
#define MENU_FOV 785               /* milliradians: 45°, the original camera's */
static float menu_fov = MENU_FOV / 1000.0f;

static int is_menu_scene(void)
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
    if (!op_config.widen_view || !op_view_widens()) {
        if (menu_fov > 0.0f && fov > menu_fov && is_menu_scene()) {
            static int logged_menu;
            if (!logged_menu) {
                logged_menu = 1;
                op_log("view: main menu scene, camera fov %d -> %d mrad", (int)(fov * 1000), (int)(menu_fov * 1000));
            }
            return menu_fov;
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
    char ini[MAX_PATH];
    op_mod_file(ini, "TheOnePatch.ini");
    menu_fov = GetPrivateProfileIntA("Debug", "MenuFov", MENU_FOV, ini) / 1000.0f;
    BYTE code[6] = {0xE8, 0, 0, 0, 0, 0x90};
    *(DWORD *)(code + 1) = (DWORD)op_camera_fov_stub - (CAMERA_FOV_LOAD + 5);
    int ok = op_patch_bytes(CAMERA_FOV_LOAD, camera_fov_code, code, 6, "camera field of view");
    op_log("view: %s%s; the main menu's scene at most %d mrad", op_config.widen_view ? "Hor+" : "4:3 field of view (WidenView=0)",
           ok ? "" : " NOT applied", (int)(menu_fov * 1000));
}
