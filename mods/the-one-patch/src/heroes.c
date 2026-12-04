/*
 * Heroes easier to spot: a soft glow in the owner's color at each hero's feet, like Warcraft
 * III's hero glow ([Heroes] Glow=1, off by default). The hero's bar is in health_bars.c.
 *
 * The game has no art for it: its selection rings are runic circles, already gold or red, and
 * its glow textures are cracks, a flat color and a starburst. So the patch makes a texture of its
 * own when it first draws, a white disc whose alpha is a soft halo, and draws it with Direct3D 9
 * itself (the device at D3D_DEVICE, made without D3DCREATE_PUREDEVICE, so its state can be read).
 *
 * Each battlefield frame the game queues the selection rings (0x4BB10F) and draws them
 * (RINGS_DRAW, edi = the ring renderer 0x80EBE8) from two places in its frame functions. The
 * patch takes both calls: before the rings it draws one patch of ground per hero the player sees
 * (the same checks as the health bars), a grid that follows the terrain (the ground's height at
 * each corner, HB_GROUND) a little above it, tinted with the owner's color, added to what is
 * there (additive blending), depth-tested without writing depth. Every render state, texture
 * stage state, sampler state, transform, shader, vertex format and stream it changes is read
 * first and put back after, so the game's own cache of the device's state stays right. The
 * texture is in the managed pool, so it survives the device being reset (alt-tab).
 *
 * [Debug] HeroGlowSize (hundredths of the unit's selection ring radius) and HeroGlowAlpha
 * (0-255); with [Debug] LiveHealthBars=1 they are read again every second.
 */
#define COBJMACROS
#include "one_patch.h"
#include <d3d9.h>

#define RINGS_DRAW 0x4BAFF5
static const DWORD rings_draw_sites[] = { 0x406652, 0x40711E };
#define D3D_DEVICE 0x80E680
#define MAP 0xB6BC30                /* the loaded map, 0 when there is none */

#define UNITS 0xB66F88              /* list: +0 the first node; a node: +0 the next, +8 the object */
#define LOCAL_PLAYER 0xB50618
#define U_TYPE 0xD0                 /* its type record: +0 the Units id, +0x34 the selection ring radius */
#define U_ON_OBJECT 0x110           /* byte: it stands on an object (a wall, a bridge), not the ground */
#define U_OWNER 0x504
#define U_STATE 0x57C
#define U_POSITION 0xBC0            /* x, y, z */
#define U_HIDDEN_A 0xDDB
#define U_HIDDEN_B 0xE78

#define GLOW_SIZE 220               /* hundredths of the selection ring radius */
#define GLOW_ALPHA 255
#define GLOW_LIFT 0.06f             /* meters over the ground, so the ground does not cut it */
#define GRID 6                      /* cells per side of a glow's patch of ground */
#define MAX_GLOWS 32
#define TEXTURE_SIZE 64

#define B(p, o) (*(volatile BYTE *)((BYTE *)(p) + (o)))
#define I(p, o) (*(volatile int *)((BYTE *)(p) + (o)))
#define F(p, o) (*(volatile float *)((BYTE *)(p) + (o)))
#define P(p, o) (*(BYTE *volatile *)((BYTE *)(p) + (o)))

/* The game's functions, wrapped in health_bars.c. */
int __cdecl hb_sees_unit(int player, BYTE *unit);
int __cdecl hb_unit_dead(BYTE *unit);
int __cdecl hb_sees_hidden(BYTE *unit, int player);
int __cdecl hb_allied(int a, int b);
float __cdecl hb_ground(float x, float y);

typedef struct { float x, y, z; DWORD color; float u, v; } Vertex;
#define VERTEX_FVF (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1)
#define VERTICES_PER_GLOW (GRID * GRID * 6)

static Vertex vertices[MAX_GLOWS * VERTICES_PER_GLOW];
static IDirect3DTexture9 *texture;
static int broken, logged;
static int glow_size = GLOW_SIZE, glow_alpha = GLOW_ALPHA;
static DWORD next_read;

static float x87_sqrt(float x)
{
    float r;
    __asm__("fsqrt" : "=t"(r) : "0"(x));
    return r;
}

static float smoothstep(float a, float b, float x)
{
    float t = (x - a) / (b - a);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

/* The halo's alpha at r (0 the center, 1 the edge): a bright band a little past half way, a faint
 * core, nothing at the edge. */
static float halo(float r)
{
    float band = 1.0f - smoothstep(0.0f, 0.32f, r > 0.56f ? r - 0.56f : 0.56f - r);
    float core = 1.0f - smoothstep(0.0f, 0.8f, r);
    float edge = 1.0f - smoothstep(0.78f, 1.0f, r);
    float a = edge * (0.62f * band + 0.22f * core);
    return a > 1.0f ? 1.0f : a;
}

static int make_texture(IDirect3DDevice9 *device)
{
    HRESULT hr = IDirect3DDevice9_CreateTexture(device, TEXTURE_SIZE, TEXTURE_SIZE, 1, 0, D3DFMT_A8R8G8B8,
                                                D3DPOOL_MANAGED, &texture, NULL);
    if (FAILED(hr)) {
        op_log("heroes: the glow's texture could not be made (0x%08X); no glow", (unsigned)hr);
        texture = NULL;
        return 0;
    }
    D3DLOCKED_RECT locked;
    if (FAILED(IDirect3DTexture9_LockRect(texture, 0, &locked, NULL, 0))) {
        op_log("heroes: the glow's texture could not be written; no glow");
        IDirect3DTexture9_Release(texture);
        texture = NULL;
        return 0;
    }
    for (int y = 0; y < TEXTURE_SIZE; y++) {
        DWORD *row = (DWORD *)((BYTE *)locked.pBits + y * locked.Pitch);
        for (int x = 0; x < TEXTURE_SIZE; x++) {
            float dx = ((float)x + 0.5f) / TEXTURE_SIZE * 2.0f - 1.0f;
            float dy = ((float)y + 0.5f) / TEXTURE_SIZE * 2.0f - 1.0f;
            DWORD a = (DWORD)(halo(x87_sqrt(dx * dx + dy * dy)) * 255.0f + 0.5f);
            row[x] = a << 24 | 0x00FFFFFF;
        }
    }
    IDirect3DTexture9_UnlockRect(texture, 0);
    return 1;
}

static void read_live(void)
{
    DWORD now = GetTickCount();
    if (!op_config.live_health_bars || (int)(now - next_read) < 0)
        return;
    next_read = now + 1000;
    char ini[MAX_PATH];
    op_mod_file(ini, "TheOnePatch.ini");
    op_config.hero_glow = GetPrivateProfileIntA("Heroes", "Glow", op_config.hero_glow, ini);
    glow_size = GetPrivateProfileIntA("Debug", "HeroGlowSize", GLOW_SIZE, ini);
    glow_alpha = GetPrivateProfileIntA("Debug", "HeroGlowAlpha", GLOW_ALPHA, ini);
}

/* One hero's patch of ground, centered on x, y, radius r: GRID x GRID cells, each two triangles,
 * at the ground's height (or at z for a unit on an object). Returns the vertices written. */
static int add_glow(Vertex *out, float x, float y, float z, int flat, float r, DWORD color)
{
    float heights[GRID + 1][GRID + 1];
    for (int j = 0; j <= GRID; j++)
        for (int i = 0; i <= GRID; i++) {
            float px = x - r + 2.0f * r * i / GRID, py = y - r + 2.0f * r * j / GRID;
            heights[j][i] = (flat ? z : hb_ground(px, py)) + GLOW_LIFT;
        }
    int n = 0;
    for (int j = 0; j < GRID; j++)
        for (int i = 0; i < GRID; i++) {
            static const int corner[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
            for (int k = 0; k < 6; k++) {
                int ci = i + corner[k][0], cj = j + corner[k][1];
                Vertex *v = &out[n++];
                v->u = (float)ci / GRID;
                v->v = (float)cj / GRID;
                v->x = x - r + 2.0f * r * v->u;
                v->y = y - r + 2.0f * r * v->v;
                v->z = heights[cj][ci];
                v->color = color;
            }
        }
    return n;
}

/* The heroes' glows this frame; the number of vertices. */
static int queue_glows(void)
{
    int local = *(volatile int *)LOCAL_PLAYER, count = 0, n = 0;
    DWORD alpha = (DWORD)(glow_alpha < 0 ? 0 : glow_alpha > 255 ? 255 : glow_alpha) << 24;
    for (BYTE *node = P(UNITS, 0); node && count < MAX_GLOWS; node = P(node, 0)) {
        BYTE *unit = P(node, 8);
        if (!unit || !hb_sees_unit(local, unit) || hb_unit_dead(unit))
            continue;
        BYTE *type = P(unit, U_TYPE);
        int state = I(unit, U_STATE);
        if (!type || !op_is_hero(type) || I(type, 0xA0) != -1 || state == 10 || state == 11)
            continue;
        int owner = I(unit, U_OWNER);
        int hidden = !(B(unit, U_HIDDEN_A) && B(unit, U_HIDDEN_B));
        if (hidden && !hb_sees_hidden(unit, local) && !hb_allied(owner, local))
            continue;
        DWORD color;
        if (!op_player_color(owner, &color))
            continue;
        float ring = F(type, 0x34);
        if (!(ring > 0.2f && ring < 5.0f))
            ring = 0.8f;
        float r = ring * (float)glow_size / 100.0f;
        if (r < 0.5f)
            r = 0.5f;
        n += add_glow(&vertices[n], F(unit, U_POSITION), F(unit, U_POSITION + 4), F(unit, U_POSITION + 8),
                      B(unit, U_ON_OBJECT), r, (color & 0x00FFFFFF) | alpha);
        count++;
    }
    return n;
}

/* The device state the glow changes, read before and put back after. */
static const D3DRENDERSTATETYPE render_states[] = {
    D3DRS_LIGHTING, D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP,
    D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC, D3DRS_CULLMODE,
    D3DRS_ALPHATESTENABLE, D3DRS_FOGENABLE, D3DRS_SPECULARENABLE,
};
static const DWORD render_values[] = {
    FALSE, TRUE, D3DBLEND_SRCALPHA, D3DBLEND_ONE, D3DBLENDOP_ADD,
    FALSE, D3DZB_TRUE, FALSE, D3DCMP_LESSEQUAL, D3DCULL_NONE,
    FALSE, FALSE, FALSE,
};
static const struct { DWORD stage; D3DTEXTURESTAGESTATETYPE type; DWORD value; } stage_states[] = {
    {0, D3DTSS_COLOROP, D3DTOP_MODULATE},   {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
    {0, D3DTSS_COLORARG2, D3DTA_DIFFUSE},   {0, D3DTSS_ALPHAOP, D3DTOP_MODULATE},
    {0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE},   {0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE},
    {0, D3DTSS_TEXCOORDINDEX, 0},           {0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE},
    {1, D3DTSS_COLOROP, D3DTOP_DISABLE},    {1, D3DTSS_ALPHAOP, D3DTOP_DISABLE},
};
static const struct { D3DSAMPLERSTATETYPE type; DWORD value; } sampler_states[] = {
    {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP},
    {D3DSAMP_MINFILTER, D3DTEXF_LINEAR},   {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR},
    {D3DSAMP_MIPFILTER, D3DTEXF_NONE},
};
#define COUNT(a) ((int)(sizeof(a) / sizeof(a[0])))

static void draw(IDirect3DDevice9 *device, int n)
{
    DWORD saved_rs[COUNT(render_states)], saved_tss[COUNT(stage_states)], saved_ss[COUNT(sampler_states)];
    for (int i = 0; i < COUNT(render_states); i++)
        IDirect3DDevice9_GetRenderState(device, render_states[i], &saved_rs[i]);
    for (int i = 0; i < COUNT(stage_states); i++)
        IDirect3DDevice9_GetTextureStageState(device, stage_states[i].stage, stage_states[i].type, &saved_tss[i]);
    for (int i = 0; i < COUNT(sampler_states); i++)
        IDirect3DDevice9_GetSamplerState(device, 0, sampler_states[i].type, &saved_ss[i]);
    D3DMATRIX saved_world, identity = {{{0}}};
    IDirect3DDevice9_GetTransform(device, D3DTS_WORLD, &saved_world);
    IDirect3DBaseTexture9 *saved_texture = NULL;
    IDirect3DDevice9_GetTexture(device, 0, &saved_texture);
    IDirect3DVertexShader9 *saved_vs = NULL;
    IDirect3DDevice9_GetVertexShader(device, &saved_vs);
    IDirect3DPixelShader9 *saved_ps = NULL;
    IDirect3DDevice9_GetPixelShader(device, &saved_ps);
    IDirect3DVertexDeclaration9 *saved_decl = NULL;
    IDirect3DDevice9_GetVertexDeclaration(device, &saved_decl);
    DWORD saved_fvf = 0;
    IDirect3DDevice9_GetFVF(device, &saved_fvf);
    IDirect3DVertexBuffer9 *saved_stream = NULL;
    UINT saved_offset = 0, saved_stride = 0;
    IDirect3DDevice9_GetStreamSource(device, 0, &saved_stream, &saved_offset, &saved_stride);

    for (int i = 0; i < COUNT(render_states); i++)
        IDirect3DDevice9_SetRenderState(device, render_states[i], render_values[i]);
    for (int i = 0; i < COUNT(stage_states); i++)
        IDirect3DDevice9_SetTextureStageState(device, stage_states[i].stage, stage_states[i].type,
                                              stage_states[i].value);
    for (int i = 0; i < COUNT(sampler_states); i++)
        IDirect3DDevice9_SetSamplerState(device, 0, sampler_states[i].type, sampler_states[i].value);
    identity._11 = identity._22 = identity._33 = identity._44 = 1.0f;
    IDirect3DDevice9_SetTransform(device, D3DTS_WORLD, &identity);
    IDirect3DDevice9_SetTexture(device, 0, (IDirect3DBaseTexture9 *)texture);
    IDirect3DDevice9_SetVertexShader(device, NULL);
    IDirect3DDevice9_SetPixelShader(device, NULL);
    IDirect3DDevice9_SetFVF(device, VERTEX_FVF);
    HRESULT hr = IDirect3DDevice9_DrawPrimitiveUP(device, D3DPT_TRIANGLELIST, n / 3, vertices, sizeof(Vertex));

    /* Back as it was. DrawPrimitiveUP also leaves stream 0 empty. */
    for (int i = 0; i < COUNT(render_states); i++)
        IDirect3DDevice9_SetRenderState(device, render_states[i], saved_rs[i]);
    for (int i = 0; i < COUNT(stage_states); i++)
        IDirect3DDevice9_SetTextureStageState(device, stage_states[i].stage, stage_states[i].type, saved_tss[i]);
    for (int i = 0; i < COUNT(sampler_states); i++)
        IDirect3DDevice9_SetSamplerState(device, 0, sampler_states[i].type, saved_ss[i]);
    IDirect3DDevice9_SetTransform(device, D3DTS_WORLD, &saved_world);
    IDirect3DDevice9_SetTexture(device, 0, saved_texture);
    IDirect3DDevice9_SetVertexShader(device, saved_vs);
    IDirect3DDevice9_SetPixelShader(device, saved_ps);
    if (saved_fvf)
        IDirect3DDevice9_SetFVF(device, saved_fvf);
    else
        IDirect3DDevice9_SetVertexDeclaration(device, saved_decl);
    IDirect3DDevice9_SetStreamSource(device, 0, saved_stream, saved_offset, saved_stride);
    if (saved_texture)
        IDirect3DBaseTexture9_Release(saved_texture);
    if (saved_vs)
        IDirect3DVertexShader9_Release(saved_vs);
    if (saved_ps)
        IDirect3DPixelShader9_Release(saved_ps);
    if (saved_decl)
        IDirect3DVertexDeclaration9_Release(saved_decl);
    if (saved_stream)
        IDirect3DVertexBuffer9_Release(saved_stream);

    if (!logged && n) {
        logged = 1;
        op_log("heroes: glow drawn under %d hero(es)%s", n / VERTICES_PER_GLOW,
               FAILED(hr) ? ", but the draw failed" : "");
    }
}

/* Called instead of RINGS_DRAW (which the stub then runs): the glows go under the rings. */
void __cdecl op_hero_glow(void)
{
    read_live();
    if (broken || !op_config.hero_glow || !*(void *volatile *)MAP)
        return;
    IDirect3DDevice9 *device = *(IDirect3DDevice9 *volatile *)D3D_DEVICE;
    if (!device)
        return;
    if (!texture && !make_texture(device)) {
        broken = 1;
        return;
    }
    int n = queue_glows();
    if (n)
        draw(device, n);
}

extern void op_hero_glow_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* Replaces "call RINGS_DRAW" (edi = the ring renderer): the glows, then the rings, with every
     * register as it was. */
    ".globl _op_hero_glow_stub\n"
    "_op_hero_glow_stub:\n"
    "    pushad\n"
    "    call _op_hero_glow\n"
    "    popad\n"
    "    push 0x4BAFF5\n"
    "    ret\n"
    ".att_syntax prefix\n");

void op_heroes_install(void)
{
    if (!op_config.hero_glow && !op_config.live_health_bars) {
        op_log("heroes: no glow (Glow=0)");
        return;
    }
    int patched = 0;
    for (int i = 0; i < COUNT(rings_draw_sites); i++)
        patched += op_patch_call(rings_draw_sites[i], RINGS_DRAW, op_hero_glow_stub, "hero glow");
    op_log("heroes: %d of %d glow sites patched (Glow=%d)", patched, COUNT(rings_draw_sites), op_config.hero_glow);
}
