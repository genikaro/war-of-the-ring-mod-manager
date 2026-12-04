/*
 * [Debug] LogViews=1, for research: logs every distinct viewport and projection the game sets,
 * with the address of the call that set it, so a view that comes out the wrong size can be traced
 * to its code.
 *
 * Viewports go through VIEWPORT_SET (eax = &D3DVIEWPORT9: x, y, width, height, min z, max z),
 * projections through PROJECTION_SET ([esp+4] = &{field of view, aspect, near, far}, which
 * 0x5A9274 hands to D3DXMatrixPerspectiveFovLH). The
 * calls listed below go through stubs that log, then go on to the game's function. Calls another
 * patch has already taken (the effects' projections) are left alone and say so.
 */
#include "one_patch.h"

#define VIEWPORT_SET 0x5A9671
#define PROJECTION_SET 0x5A9550
static const DWORD viewport_sites[] = { 0x556C24, 0x556C78, 0x5A6702, 0x5A6834, 0x5C9B42 };
static const DWORD projection_sites[] = {
    0x407B60, 0x407D2B, 0x4C57FF, 0x53B427, 0x53B5A6, 0x557299, 0x565E89, 0x566062, 0x5663CF,
    0x5A6807, 0x5A8DC3, 0x5A93C1,
};
/* The terrain's list of visible patches is remade by TERRAIN_REFRESH (edi = the map) from the
 * culling frustum set at that moment: the camera state at VIEW_STATE says which. */
#define TERRAIN_REFRESH 0x6353B4
static const DWORD terrain_sites[] = { 0x406041, 0x406A79, 0x4C5473, 0x4C54DC, 0x4C5548, 0x556802 };
#define VIEW_STATE 0x74FC00         /* eye, target, up (4 floats each), then fov, aspect, near, far */
#define MAX_SEEN 96

static struct { DWORD site; int a, b, c, d; } seen[MAX_SEEN];
static int seen_count;

/* 1 the first time this site sets these values. */
static int first_time(DWORD site, int a, int b, int c, int d)
{
    for (int i = 0; i < seen_count; i++)
        if (seen[i].site == site && seen[i].a == a && seen[i].b == b && seen[i].c == c && seen[i].d == d)
            return 0;
    if (seen_count >= MAX_SEEN)
        return 0;
    seen[seen_count].site = site;
    seen[seen_count].a = a;
    seen[seen_count].b = b;
    seen[seen_count].c = c;
    seen[seen_count].d = d;
    seen_count++;
    return 1;
}

void __cdecl op_log_viewport(const DWORD *viewport, DWORD return_address)
{
    DWORD site = return_address - 5;
    if (first_time(site, (int)viewport[0], (int)viewport[1], (int)viewport[2], (int)viewport[3]))
        op_log("views: viewport %d,%d %dx%d from %06x", (int)viewport[0], (int)viewport[1], (int)viewport[2],
               (int)viewport[3], site);
}

void __cdecl op_log_projection(const float *params, DWORD return_address)
{
    DWORD site = return_address - 5;
    int fov = (int)(params[0] * 1000), aspect = (int)(params[1] * 1000);
    int near_mm = (int)(params[2] * 1000), far_m = (int)params[3];
    if (first_time(site | 0x80000000u, fov, aspect, near_mm, far_m))
        op_log("views: projection fov %d mrad, aspect %d/1000, near %d mm, far %d m from %06x", fov, aspect, near_mm,
               far_m, site);
}

void __cdecl op_log_terrain_refresh(DWORD return_address)
{
    static int logged;
    if (logged >= 40)
        return;
    logged++;
    const volatile float *v = (const volatile float *)VIEW_STATE;
    op_log("views: terrain list remade from %06x: eye %d %d %d, target %d %d %d (cm), fov %d mrad, aspect %d/1000",
           return_address - 5, (int)(v[0] * 100), (int)(v[1] * 100), (int)(v[2] * 100), (int)(v[4] * 100),
           (int)(v[5] * 100), (int)(v[6] * 100), (int)(v[12] * 1000), (int)(v[13] * 1000));
}

DWORD op_viewport_set = VIEWPORT_SET, op_projection_set = PROJECTION_SET, op_terrain_refresh = TERRAIN_REFRESH;
extern void op_viewport_log_stub(void), op_projection_log_stub(void), op_terrain_log_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* eax = the viewport; [esp] = the return address. */
    ".globl _op_viewport_log_stub\n"
    "_op_viewport_log_stub:\n"
    "    pushad\n"
    "    push dword ptr [esp+32]\n"
    "    push eax\n"
    "    call _op_log_viewport\n"
    "    add esp, 8\n"
    "    popad\n"
    "    jmp dword ptr [_op_viewport_set]\n"
    /* [esp] = the return address, [esp+4] = the parameters. */
    ".globl _op_projection_log_stub\n"
    "_op_projection_log_stub:\n"
    "    pushad\n"
    "    push dword ptr [esp+32]\n"
    "    push dword ptr [esp+40]\n"
    "    call _op_log_projection\n"
    "    add esp, 8\n"
    "    popad\n"
    "    jmp dword ptr [_op_projection_set]\n"
    /* edi = the map; [esp] = the return address. */
    ".globl _op_terrain_log_stub\n"
    "_op_terrain_log_stub:\n"
    "    pushad\n"
    "    push dword ptr [esp+32]\n"
    "    call _op_log_terrain_refresh\n"
    "    add esp, 4\n"
    "    popad\n"
    "    jmp dword ptr [_op_terrain_refresh]\n"
    ".att_syntax prefix\n");

void op_debug_views_install(void)
{
    char ini[MAX_PATH];
    op_mod_file(ini, "TheOnePatch.ini");
    if (!GetPrivateProfileIntA("Debug", "LogViews", 0, ini))
        return;
    int patched = 0, total = 0;
    for (unsigned i = 0; i < sizeof viewport_sites / sizeof *viewport_sites; i++, total++)
        patched += op_patch_call(viewport_sites[i], VIEWPORT_SET, op_viewport_log_stub, "viewport log");
    for (unsigned i = 0; i < sizeof projection_sites / sizeof *projection_sites; i++, total++)
        patched += op_patch_call(projection_sites[i], PROJECTION_SET, op_projection_log_stub, "projection log");
    for (unsigned i = 0; i < sizeof terrain_sites / sizeof *terrain_sites; i++, total++)
        patched += op_patch_call(terrain_sites[i], TERRAIN_REFRESH, op_terrain_log_stub, "terrain refresh log");
    op_log("views: %d of %d viewport, projection and terrain calls logged (LogViews=1)", patched, total);
}
