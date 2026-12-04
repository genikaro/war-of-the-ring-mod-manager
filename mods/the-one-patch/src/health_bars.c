/*
 * Health bars: when they show, where, in which color, and a building's bar fitted to it.
 *
 * Each battlefield frame the frame function resets the bar object (BARS, 0x4B87B6, which also
 * sets the screen size in it), queues the units' bars (UNIT_BARS) and the buildings' bars
 * (BUILDING_BARS) as quads, at most BARS_MAX a frame, and draws them. A bar is two quads
 * (BAR_QUAD): a black background and, 1 pixel inside it, the fill, as long as the health.
 *
 * The game's rules:
 * - A unit gets a bar when the local player sees it, it is alive, its type has -1 at +0xA0, it
 *   is not in state 10 or 11, and, if it is hidden (U_HIDDEN_A and U_HIDDEN_B not both set),
 *   only for those who see through that or are its owner's allies. While the \ key's flag is
 *   off, only while its fade (U_FADE) is above zero: it rises while the unit is selected or
 *   highlighted (under the pointer or in the drag box) and falls otherwise (0x435AE5). The
 *   player's own units show it only while highlighted (U_HIGHLIGHT). While the flag is on, every
 *   unit has one, at 0.75 opacity (1 for types with +0x50 set).
 * - A building gets a bar only while its object's fade (O_FADE) is above zero, whatever the
 *   flag. The player's own building that trains or researches has a second bar, the progress.
 * - A unit's bar is centered under the bottom of its box (UNIT_BOX: half size, then center),
 *   BARS_UNDER lower; a building's under its footprint on the screen (FOOTPRINT). Units' bars
 *   are 5% of the screen's width, buildings' 25%, both 0.76% of its height.
 * - The fill is red below the lower health level, yellow below the upper one, else green; a
 *   poisoned unit's is purple and a burning building's orange, each with an alpha of its own.
 *   The player's own units with a second meter (a summoned unit's time left) get a white second
 *   bar under the first.
 *
 * The patch takes the two calls in the frame function and queues the bars itself, with the
 * game's own checks and quad function. With every setting at its default it queues what the
 * game queues, apart from two things: bars are sized from the 4:3 width while Keep4x3 is on, so
 * they keep their shape on a wide screen, and the \ key's flag shows the buildings' bars too.
 * Bars off the screen are not queued, so the quads go to the ones that show.
 *
 * [HealthBars] Show (0 when selected, 1 when damaged, 2 always), Place (0 under, 1 above),
 * Colors (0 by health, 1 the owner's), Scale (1 a building's bar fits its footprint).
 * [Heroes] Bar=1: every hero the player sees has its bar at all times, HERO_SIZE times a unit's,
 * in a gold frame (a bigger bar, gold to its edge, queued under it). Heroes are the Units.lqr
 * records with IsHero set; a unit's type record starts with its Units id.
 * [Debug] LogHealthBars=1 logs the boxes of the first units and buildings drawn. [Debug]
 * LiveHealthBars=1 reads the [HealthBars] settings again every second while the game runs, with
 * HealthBarsAboveGap and HealthBarsFit (thousandths) and HealthBarsBuildingTop (hundredths of a
 * building's half height), for tuning.
 */
#include "one_patch.h"

#define UNIT_BARS_SITE 0x4074A2     /* call UNIT_BARS, in the frame function */
#define UNIT_BARS 0x447DFC
#define BUILDING_BARS_SITE 0x4074A7 /* call BUILDING_BARS, right after */
#define BUILDING_BARS 0x52BF48
#define SHOW_ALL_RESET 0x4B805C     /* mov byte [esi+BARS_SHOW_ALL], 0: when the bars are set up */

#define BARS 0xB74DE0
#define BARS_COUNT 0x25804          /* DWORD: the quads queued this frame */
#define BARS_WIDTH 0x2580C          /* float: the screen's width in pixels */
#define BARS_HEIGHT 0x25810
#define BARS_GAP 0x25814            /* between a bar and the second one under it */
#define BARS_UNDER 0x25830          /* how far a unit's bar is under its feet */
#define BARS_SHOW_ALL 0x25838       /* byte: the \ key's flag (TOGGLE_HEALTH_METERS, 0x4680BE) */
#define BARS_POISON_ALPHA 0x25890   /* the poisoned fill's alpha, which pulses */
#define BARS_FIRE_ALPHA 0x25894     /* the burning fill's */
#define BARS_MAX 1000

#define UNIT_WIDTH 0.05f            /* of the screen's width (0x72A668) */
#define BUILDING_WIDTH 0.25f        /* (0x72A638) */
#define BAR_HEIGHT 0.0076f          /* of the screen's height (0x70C7B8) */
#define ABOVE_GAP 6                 /* thousandths of the height: between a bar placed above and the box */
#define FIT 600                     /* thousandths: a fitted building bar's share of its footprint's width */
#define BUILDING_TOP 150            /* hundredths of a building's half height: its top over its position.
                                     * The boxes are not tight: a tent's top is about 1 x, a fortress's 2 x;
                                     * 1.5 puts every bar over its building, a tent's a little high. */
#define HERO_SIZE 1.5f              /* a hero's bar, against a unit's */
#define HERO_FRAME 3.0f             /* pixels from a hero's bar to the outside of its frame: 1 black, 2 gold */

/* Units.lqr records with IsHero set (1.01.0011). */
static const BYTE hero_ids[] = {
    0x01, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x1E, 0x20, 0x23, 0x24, 0x36, 0x38, 0x46, 0x48, 0x4F,
};

#define UNITS 0xB66F88              /* list: +0 the first node; a node: +0 the next, +8 the object */
#define BUILDINGS 0xB67064
#define LOCAL_PLAYER 0xB50618
#define HEALTH_LEVELS 0x80E5A8      /* pointer: +0x64 the upper and +0x68 the lower level, percent */
#define PLAYERS 0xB505E4            /* +4 the players, PLAYER_SIZE each */
#define PLAYER_COUNT 10
#define PLAYER_SIZE 0x560
#define PLAYER_USED 0x90            /* -1 when the slot is empty */
#define PLAYER_COLOR 0xA4

#define COLOR_GREEN 0xBDC39C
#define COLOR_RED 0xBDC3A0
#define COLOR_YELLOW 0xBDC3A4
#define COLOR_SECOND 0xBDC3AC       /* white */
#define COLOR_FIRE 0xBDC3BC         /* orange */
#define COLOR_PROGRESS 0xBDC3C8
#define COLOR_POISON 0xBDC3C4       /* purple */

/* A unit. */
#define U_TYPE 0xD0                 /* its type: +0x50 opaque bar, +0xA0, +0x134 and +0x138 the second meter's most */
#define U_OWNER 0x504
#define U_STATE 0x57C
#define U_HIGHLIGHT 0xBE6
#define U_FADE 0xBF0
#define U_SECOND_A 0xD50
#define U_SECOND_B 0xD54
#define U_HIDDEN_A 0xDDB
#define U_HIDDEN_B 0xE78
#define U_POISON 0xF60
#define U_TYPE_ID 0x500

/* A building, and its object. */
#define B_STATE 0xB4
#define B_OWNER 0xB8
#define B_OBJECT 0xBC
#define O_FIRE 0xD0                 /* float, above zero while it burns (0x440738) */
#define O_FADE 0x850
#define O_QUEUE 0x92C               /* what it trains or researches; +0x10 how many */

#define B(p, o) (*(volatile BYTE *)((BYTE *)(p) + (o)))
#define I(p, o) (*(volatile int *)((BYTE *)(p) + (o)))
#define F(p, o) (*(volatile float *)((BYTE *)(p) + (o)))
#define P(p, o) (*(BYTE *volatile *)((BYTE *)(p) + (o)))

typedef struct { float x, y, z, w; } Vec;
typedef struct { Vec half, center; } Box;   /* as UNIT_BOX and BUILDING_BOX fill it */

/* The game's functions, called through the stubs at the end. */
int __cdecl hb_sees_unit(int player, BYTE *unit);
int __cdecl hb_sees_building(BYTE *building);
int __cdecl hb_unit_dead(BYTE *unit);
int __cdecl hb_sees_hidden(BYTE *unit, int player);
int __cdecl hb_allied(int a, int b);
float __cdecl hb_unit_health(BYTE *unit);
int __cdecl hb_unit_has_second(BYTE *unit);
void __cdecl hb_unit_box(BYTE *unit, Box *box);
float __cdecl hb_building_health(BYTE *object);
void __cdecl hb_building_box(BYTE *object, Box *box);
void __cdecl hb_footprint(Box *box, int rect[4]);
void __cdecl hb_project(Vec *point, int *x, int *y);
float __cdecl hb_progress(BYTE *object);
void __cdecl hb_set_alpha(DWORD *color, float alpha);
void __cdecl hb_quad(float x, float y, float w, float h, float fill, DWORD *color, float alpha);
float __cdecl hb_ground(float x, float y);
void __cdecl hb_rgb(DWORD *color, float r, float g, float b);

enum { SHOW_SELECTED, SHOW_DAMAGED, SHOW_ALWAYS };

static int logged_units, logged_buildings, batch_full;
static float above_gap = ABOVE_GAP / 1000.0f, fit = FIT / 1000.0f, building_top = BUILDING_TOP / 100.0f;
static DWORD next_read;

/* [Debug] LiveHealthBars: the settings again, at most once a second. */
static void read_live(void)
{
    DWORD now = GetTickCount();
    if (!op_config.live_health_bars || (int)(now - next_read) < 0)
        return;
    next_read = now + 1000;
    char ini[MAX_PATH];
    op_mod_file(ini, "TheOnePatch.ini");
    int show = GetPrivateProfileIntA("HealthBars", "Show", op_config.health_show, ini);
    if (show == SHOW_ALWAYS && op_config.health_show != SHOW_ALWAYS)
        B(BARS, BARS_SHOW_ALL) = 1;
    op_config.health_show = show;
    op_config.health_place = GetPrivateProfileIntA("HealthBars", "Place", op_config.health_place, ini);
    op_config.health_colors = GetPrivateProfileIntA("HealthBars", "Colors", op_config.health_colors, ini);
    op_config.health_scale = GetPrivateProfileIntA("HealthBars", "Scale", op_config.health_scale, ini);
    op_config.hero_bar = GetPrivateProfileIntA("Heroes", "Bar", op_config.hero_bar, ini);
    above_gap = GetPrivateProfileIntA("Debug", "HealthBarsAboveGap", ABOVE_GAP, ini) / 1000.0f;
    fit = GetPrivateProfileIntA("Debug", "HealthBarsFit", FIT, ini) / 1000.0f;
    building_top = GetPrivateProfileIntA("Debug", "HealthBarsBuildingTop", BUILDING_TOP, ini) / 100.0f;
}

static Box empty_box(void)
{
    Box box = {{0, 0, 0, 1}, {0, 0, 0, 1}};
    return box;
}

/* The width bars are sized from: the 4:3 area's while the interface keeps 4:3. */
static float base_width(float w, float h)
{
    return op_config.interface_4x3 && w * 3.0f > h * 4.0f ? h * 4.0f / 3.0f : w;
}

static float clamp01(float f)
{
    return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}

static int is_hero(const BYTE *type)
{
    int id = I(type, 0);
    for (unsigned i = 0; i < sizeof hero_ids; i++)
        if (hero_ids[i] == id)
            return 1;
    return 0;
}

/* A hero's frame around the bar at x, y (w by total): a bar HERO_FRAME pixels bigger on each side,
 * full and gold, queued before the bar so the bar's own black background covers its middle. */
static void queue_frame(float x, float y, float w, float total, float alpha)
{
    float screen_w = F(BARS, BARS_WIDTH), screen_h = F(BARS, BARS_HEIGHT), e = HERO_FRAME;
    if (x + w + e < 0.0f || x - e > screen_w || y + total + e < 0.0f || y - e > screen_h)
        return;
    static DWORD gold;
    if (!gold)
        hb_rgb(&gold, 0.90f, 0.70f, 0.20f);
    DWORD color = gold;
    hb_set_alpha(&color, alpha);
    hb_quad(x - e, y - e, w + 2.0f * e, total + 2.0f * e, 1.0f, &color, alpha);
}

static DWORD health_color(float health)
{
    const BYTE *levels = *(BYTE *volatile *)HEALTH_LEVELS;
    if ((float)I(levels, 0x68) * 0.01f > health)
        return *(volatile DWORD *)COLOR_RED;
    if ((float)I(levels, 0x64) * 0.01f > health)
        return *(volatile DWORD *)COLOR_YELLOW;
    return *(volatile DWORD *)COLOR_GREEN;
}

/* A player's color, 0 when there is no such player. */
static int player_color(int player, DWORD *color)
{
    BYTE *players = P(PLAYERS, 4);
    if (player < 0 || player >= PLAYER_COUNT || !players)
        return 0;
    BYTE *p = players + player * PLAYER_SIZE;
    if (I(p, PLAYER_USED) == -1)
        return 0;
    *color = *(volatile DWORD *)(p + PLAYER_COLOR);
    return 1;
}

/* The fill's color for this health and owner. */
static DWORD fill_color(float health, int owner)
{
    DWORD color;
    if (op_config.health_colors && player_color(owner, &color))
        return color;
    return health_color(health);
}

/* A bar and, with second, one more under it; x, y is the top left. 0 when it is off the screen. */
static int queue_bar(float x, float y, float w, float h, float fill, DWORD color, float fill_alpha, float alpha,
                     int second, float second_fill, DWORD *second_color)
{
    float screen_w = F(BARS, BARS_WIDTH), screen_h = F(BARS, BARS_HEIGHT), gap = F(BARS, BARS_GAP);
    float total = second ? h + gap + h : h;
    if (x + w < 0.0f || x > screen_w || y + total < 0.0f || y > screen_h)
        return 0;
    hb_set_alpha(&color, fill_alpha);
    hb_quad(x, y, w, h, clamp01(fill), &color, alpha);
    if (second)
        hb_quad(x, y + h + gap, w, h, clamp01(second_fill), second_color, alpha);
    return 1;
}

/* How high on the screen the top of a box is: the y of its center's top. */
static int box_top(const Box *box, float top_z)
{
    Vec top = {box->center.x, box->center.y, top_z, 1.0f};
    int x, y;
    hb_project(&top, &x, &y);
    return y;
}

static void log_unit(BYTE *unit, const Box *box)
{
    if (!op_config.log_health_bars || logged_units >= 12)
        return;
    logged_units++;
    op_log("health bars: unit type %d box half %d %d %d center %d %d %d (hundredths)", I(unit, U_TYPE_ID),
           (int)(box->half.x * 100), (int)(box->half.y * 100), (int)(box->half.z * 100), (int)(box->center.x * 100),
           (int)(box->center.y * 100), (int)(box->center.z * 100));
}

static void log_building(const Box *box, const int rect[4])
{
    if (!op_config.log_health_bars || logged_buildings >= 12)
        return;
    logged_buildings++;
    float ground = hb_ground(box->center.x, box->center.y);
    op_log("health bars: building box half %d %d %d center %d %d %d ground %d (hundredths), footprint %d,%d-%d,%d",
           (int)(box->half.x * 100), (int)(box->half.y * 100), (int)(box->half.z * 100), (int)(box->center.x * 100),
           (int)(box->center.y * 100), (int)(box->center.z * 100), (int)(ground * 100), rect[0], rect[1], rect[2],
           rect[3]);
}

void __cdecl op_unit_bars(void)
{
    read_live();
    int local = *(volatile int *)LOCAL_PLAYER, all = B(BARS, BARS_SHOW_ALL);
    float screen_w = F(BARS, BARS_WIDTH), screen_h = F(BARS, BARS_HEIGHT);
    float w = base_width(screen_w, screen_h) * UNIT_WIDTH, h = screen_h * BAR_HEIGHT;
    for (BYTE *node = P(UNITS, 0); node; node = P(node, 0)) {
        BYTE *unit = P(node, 8);
        if (!unit || !hb_sees_unit(local, unit) || hb_unit_dead(unit))
            continue;
        BYTE *type = P(unit, U_TYPE);
        int state = I(unit, U_STATE);
        if (I(type, 0xA0) != -1 || state == 10 || state == 11)
            continue;
        int owner = I(unit, U_OWNER), own = owner == local;
        int hidden = !(B(unit, U_HIDDEN_A) && B(unit, U_HIDDEN_B));
        if (hidden && !hb_sees_hidden(unit, local) && !hb_allied(owner, local))
            continue;

        float health = hb_unit_health(unit), fade = F(unit, U_FADE);
        float opaque = B(type, 0x50) ? 1.0f : 0.75f;
        int second = own && hb_unit_has_second(unit);
        int damaged = op_config.health_show == SHOW_DAMAGED && health < 1.0f;
        int hero = op_config.hero_bar && is_hero(type);
        float alpha;
        if (all)
            alpha = second ? 0.75f : opaque;
        else if (fade >= 1e-8f && (!own || B(unit, U_HIGHLIGHT)))
            alpha = fade;
        else if (damaged || hero)
            alpha = 0.0f;
        else
            continue;
        if (damaged) {
            float least = second ? 0.75f : opaque;
            if (alpha < least)
                alpha = least;
        }
        if (hero)
            alpha = 1.0f;
        float bw = hero ? w * HERO_SIZE : w, bh = hero ? h * HERO_SIZE : h;

        float second_fill = 0.0f;
        if (second) {
            if (F(unit, U_SECOND_A) > 0.0f)
                second_fill = F(unit, U_SECOND_A) / (float)I(type, 0x134);
            else if (F(unit, U_SECOND_B) > 0.0f)
                second_fill = F(unit, U_SECOND_B) / (float)I(type, 0x138);
        }

        Box box = empty_box();
        hb_unit_box(unit, &box);
        log_unit(unit, &box);
        float total = second ? bh + F(BARS, BARS_GAP) + bh : bh;
        Vec feet = {box.center.x, box.center.y, box.center.z - box.half.z, 1.0f};
        int px, py;
        hb_project(&feet, &px, &py);
        float x = (float)px - bw * 0.5f, y = (float)py + F(BARS, BARS_UNDER);
        if (op_config.health_place)
            y = (float)box_top(&box, box.center.z + box.half.z) - screen_h * above_gap - total;
        if (hero) {
            /* The frame needs room: under the feet it starts lower, above it ends higher. */
            y += op_config.health_place ? -HERO_FRAME : HERO_FRAME;
            queue_frame(x, y, bw, total, alpha);
        }

        DWORD color = fill_color(health, owner);
        float fill_alpha = alpha;
        if (I(unit, U_POISON)) {
            color = *(volatile DWORD *)COLOR_POISON;
            fill_alpha = F(BARS, BARS_POISON_ALPHA);
        }
        DWORD white = *(volatile DWORD *)COLOR_SECOND;
        hb_set_alpha(&white, alpha);
        queue_bar(x, y, bw, bh, health, color, fill_alpha, alpha, second, second_fill, &white);
    }
}

void __cdecl op_building_bars(void)
{
    int local = *(volatile int *)LOCAL_PLAYER, all = B(BARS, BARS_SHOW_ALL);
    float screen_w = F(BARS, BARS_WIDTH), screen_h = F(BARS, BARS_HEIGHT), base = base_width(screen_w, screen_h);
    float h = screen_h * BAR_HEIGHT;
    for (BYTE *node = P(BUILDINGS, 0); node; node = P(node, 0)) {
        BYTE *building = P(node, 8), *object = building ? P(building, B_OBJECT) : NULL;
        if (!object || !hb_sees_building(building))
            continue;
        int state = I(building, B_STATE);
        if (state == 2 || state == 3)
            continue;
        float health = hb_building_health(object), fade = F(object, O_FADE), alpha;
        int damaged = op_config.health_show == SHOW_DAMAGED && health < 1.0f;
        if (fade >= 1e-8f)
            alpha = fade;
        else if (all || damaged)
            alpha = 1.0f;
        else
            continue;
        if ((all || damaged) && alpha < 1.0f)
            alpha = 1.0f;

        Box box = empty_box();
        int rect[4];
        hb_building_box(object, &box);
        hb_footprint(&box, rect);
        log_building(&box, rect);
        float w = base * BUILDING_WIDTH;
        if (op_config.health_scale) {
            float fitted = (float)(rect[2] - rect[0]) * fit, least = base * UNIT_WIDTH;
            w = fitted < least ? least : fitted > w ? w : fitted;
        }
        int owner = I(building, B_OWNER);
        int second = owner == local && I(object, O_QUEUE + 0x10);
        float total = second ? h + F(BARS, BARS_GAP) + h : h;
        float x = (float)((rect[2] - rect[0]) / 2 + rect[0]) - w * 0.5f, y = (float)rect[3];
        if (op_config.health_place)
            y = (float)box_top(&box, box.center.z + box.half.z * building_top) - screen_h * above_gap - total;

        DWORD color = fill_color(health, owner);
        float fill_alpha = alpha;
        if (F(object, O_FIRE) > 0.0f) {
            color = *(volatile DWORD *)COLOR_FIRE;
            fill_alpha = F(BARS, BARS_FIRE_ALPHA);
        }
        queue_bar(x, y, w, h, health, color, fill_alpha, alpha, second, second ? hb_progress(object) : 0.0f,
                  (DWORD *)COLOR_PROGRESS);
    }
    if (!batch_full && *(volatile DWORD *)(BARS + BARS_COUNT) >= BARS_MAX) {
        batch_full = 1;
        op_log("health bars: the %d bars' quads of a frame were all used; some bars were not drawn", BARS_MAX);
    }
}

/* cdecl wrappers of the game's functions, whose conventions are their own. */
__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* 0x53599B, thiscall on the fog (0xB50740): (player, unit) -> al, the player sees the unit. */
    ".globl _hb_sees_unit\n"
    "_hb_sees_unit:\n"
    "    push dword ptr [esp+8]\n"
    "    push dword ptr [esp+8]\n"
    "    mov ecx, 0xB50740\n"
    "    mov eax, 0x53599B\n"
    "    call eax\n"
    "    movzx eax, al\n"
    "    ret\n"
    /* 0x535A81, thiscall on the fog: (building) -> al, the local player sees it. */
    ".globl _hb_sees_building\n"
    "_hb_sees_building:\n"
    "    push dword ptr [esp+4]\n"
    "    mov ecx, 0xB50740\n"
    "    mov eax, 0x535A81\n"
    "    call eax\n"
    "    movzx eax, al\n"
    "    ret\n"
    /* 0x4039E4, ecx = unit -> al, it is dead or dying. */
    ".globl _hb_unit_dead\n"
    "_hb_unit_dead:\n"
    "    mov ecx, [esp+4]\n"
    "    mov eax, 0x4039E4\n"
    "    call eax\n"
    "    movzx eax, al\n"
    "    ret\n"
    /* 0x440FA9, eax = unit, (player) -> al, the player sees it although it is hidden. */
    ".globl _hb_sees_hidden\n"
    "_hb_sees_hidden:\n"
    "    push dword ptr [esp+8]\n"
    "    mov eax, [esp+8]\n"
    "    mov edx, 0x440FA9\n"
    "    call edx\n"
    "    movzx eax, al\n"
    "    ret\n"
    /* 0x55CFB0, thiscall on the players (0xB505E4): (a, b) -> al, the same player or allies. */
    ".globl _hb_allied\n"
    "_hb_allied:\n"
    "    push dword ptr [esp+8]\n"
    "    push dword ptr [esp+8]\n"
    "    mov ecx, 0xB505E4\n"
    "    mov eax, 0x55CFB0\n"
    "    call eax\n"
    "    movzx eax, al\n"
    "    ret\n"
    /* 0x43ACD7, eax = unit -> st0, its health over its most. */
    ".globl _hb_unit_health\n"
    "_hb_unit_health:\n"
    "    mov eax, [esp+4]\n"
    "    mov edx, 0x43ACD7\n"
    "    call edx\n"
    "    ret\n"
    /* 0x43AC43, eax = unit -> al, its type has a second meter. */
    ".globl _hb_unit_has_second\n"
    "_hb_unit_has_second:\n"
    "    mov eax, [esp+4]\n"
    "    mov edx, 0x43AC43\n"
    "    call edx\n"
    "    movzx eax, al\n"
    "    ret\n"
    /* 0x437A15, stdcall (unit, box): its box in the world. */
    ".globl _hb_unit_box\n"
    "_hb_unit_box:\n"
    "    push dword ptr [esp+8]\n"
    "    push dword ptr [esp+8]\n"
    "    mov eax, 0x437A15\n"
    "    call eax\n"
    "    ret\n"
    /* 0x51EA58, esi = a building's object -> st0, its health over its most. */
    ".globl _hb_building_health\n"
    "_hb_building_health:\n"
    "    push esi\n"
    "    mov esi, [esp+8]\n"
    "    mov eax, 0x51EA58\n"
    "    call eax\n"
    "    pop esi\n"
    "    ret\n"
    /* 0x561720, eax = a building's object, (box): its box in the world. */
    ".globl _hb_building_box\n"
    "_hb_building_box:\n"
    "    push dword ptr [esp+8]\n"
    "    mov eax, [esp+8]\n"
    "    mov edx, 0x561720\n"
    "    call edx\n"
    "    ret\n"
    /* 0x4B896F, eax = box, stdcall (&min x, &min y, &max x, &max y): its footprint on the screen. */
    ".globl _hb_footprint\n"
    "_hb_footprint:\n"
    "    mov eax, [esp+8]\n"
    "    lea edx, [eax+12]\n"
    "    push edx\n"
    "    lea edx, [eax+8]\n"
    "    push edx\n"
    "    lea edx, [eax+4]\n"
    "    push edx\n"
    "    push eax\n"
    "    mov eax, [esp+20]\n"
    "    mov edx, 0x4B896F\n"
    "    call edx\n"
    "    ret\n"
    /* 0x5A9142, eax = point, edx = &y, (&x), the caller pops: the point on the screen. */
    ".globl _hb_project\n"
    "_hb_project:\n"
    "    push dword ptr [esp+8]\n"
    "    mov eax, [esp+8]\n"
    "    mov edx, [esp+16]\n"
    "    mov ecx, 0x5A9142\n"
    "    call ecx\n"
    "    add esp, 4\n"
    "    ret\n"
    /* 0x527087, ecx = a building's queue (O_QUEUE) -> st0, how far its first entry is. */
    ".globl _hb_progress\n"
    "_hb_progress:\n"
    "    mov ecx, [esp+4]\n"
    "    add ecx, 0x92C\n"
    "    mov eax, 0x527087\n"
    "    call eax\n"
    "    ret\n"
    /* 0x59A7BB, thiscall on a color, (alpha): sets its alpha. */
    ".globl _hb_set_alpha\n"
    "_hb_set_alpha:\n"
    "    push dword ptr [esp+8]\n"
    "    mov ecx, [esp+8]\n"
    "    mov eax, 0x59A7BB\n"
    "    call eax\n"
    "    ret\n"
    /* 0x4B887A, esi = BARS, stdcall (x, y, w, h, fill, &color, alpha): queues one bar. */
    ".globl _hb_quad\n"
    "_hb_quad:\n"
    "    push esi\n"
    "    mov esi, 0xB74DE0\n"
    "    push dword ptr [esp+32]\n"
    "    push dword ptr [esp+32]\n"
    "    push dword ptr [esp+32]\n"
    "    push dword ptr [esp+32]\n"
    "    push dword ptr [esp+32]\n"
    "    push dword ptr [esp+32]\n"
    "    push dword ptr [esp+32]\n"
    "    mov eax, 0x4B887A\n"
    "    call eax\n"
    "    pop esi\n"
    "    ret\n"
    /* 0x63501C, thiscall on the map (0xB6BC30), (x, y) -> st0, the ground's height there. */
    ".globl _hb_ground\n"
    "_hb_ground:\n"
    "    push dword ptr [esp+8]\n"
    "    push dword ptr [esp+8]\n"
    "    mov ecx, dword ptr [0xB6BC30]\n"
    "    mov eax, 0x63501C\n"
    "    call eax\n"
    "    ret\n"
    /* 0x59A646, stdcall (&color, r, g, b): an opaque color from 0..1 floats, in the game's byte
     * order (it makes the bars' green, yellow and red this way). */
    ".globl _hb_rgb\n"
    "_hb_rgb:\n"
    "    push dword ptr [esp+16]\n"
    "    push dword ptr [esp+16]\n"
    "    push dword ptr [esp+16]\n"
    "    push dword ptr [esp+16]\n"
    "    mov eax, 0x59A646\n"
    "    call eax\n"
    "    ret\n"
    ".att_syntax prefix\n");

void op_health_bars_install(void)
{
    int patched = op_patch_call(UNIT_BARS_SITE, UNIT_BARS, op_unit_bars, "unit health bars") +
                  op_patch_call(BUILDING_BARS_SITE, BUILDING_BARS, op_building_bars, "building health bars");
    if (op_config.health_show == SHOW_ALWAYS) {
        static const BYTE off[] = {0xC6, 0x86, 0x38, 0x58, 0x02, 0x00, 0x00};
        static const BYTE on[] = {0xC6, 0x86, 0x38, 0x58, 0x02, 0x00, 0x01};
        patched += op_patch_bytes(SHOW_ALL_RESET, off, on, sizeof off, "health bars shown at the start");
    }
    op_log("health bars: %d of %d sites patched (Show=%d Place=%d Colors=%d Scale=%d; heroes Bar=%d)", patched,
           op_config.health_show == SHOW_ALWAYS ? 3 : 2, op_config.health_show, op_config.health_place,
           op_config.health_colors, op_config.health_scale, op_config.hero_bar);
}
