/*
 * The One Patch - shared declarations.
 *
 * The DLL is loaded into Rings.exe by the loader before the game starts. It patches the
 * game in memory only; the files in the game's folder are never changed. Every patch site
 * is checked against the bytes the original 1.01.0011 code has there, and a site that
 * does not match is left alone and reported in TheOnePatch.log.
 */
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct {
    int width;              /* [Display] Width, Height: render resolution, 0 = the desktop's */
    int height;
    int widen_view;         /* [Display] WidenView: Hor+, a wide screen shows more to the sides */
    int interface_4x3;      /* [Interface] Keep4x3: draw menus and the HUD in a centered 4:3 area */
    int hud_scale;          /* [Interface] HudScale: the console and tooltips, percent of their size, 50-100 */
    int live_hud_scale;     /* [Debug] LiveHudScale: read HudScale again every second */
    int log_screens;        /* [Debug] LogScreens: log each screen as it opens (Screens table index) */
    int show_keys;          /* [Interface] ShowKeys: the key in tooltip titles */
    int keys_on_buttons;    /* [Interface] KeysOnButtons: the key drawn on each button */
    int responsive_orders;  /* [Game] ResponsiveOrders: single player orders at the next turn */
    int log_orders;         /* [Debug] LogOrders: log how long orders take to be carried out */
    int fast_loading;       /* [Game] FastLoading: files read a field at a time are read whole */
    int health_show;        /* [HealthBars] Show: 0 when selected, 1 when damaged, 2 always */
    int health_place;       /* [HealthBars] Place: 0 under, 1 above */
    int health_colors;      /* [HealthBars] Colors: 0 by health, 1 the owner's color */
    int health_scale;       /* [HealthBars] Scale: a building's bar fits its footprint */
    int log_health_bars;    /* [Debug] LogHealthBars: log the boxes of the first units and buildings */
    int live_health_bars;   /* [Debug] LiveHealthBars: read [HealthBars] again every second */
    int hero_bar;           /* [Heroes] Bar: a hero's health bar always shown, bigger, in a gold frame */
    int hero_glow;          /* [Heroes] Glow: a soft glow in the owner's color at each hero's feet */
} OpConfig;

extern OpConfig op_config;

void op_log(const char *format, ...);
/* dst (MAX_PATH) = the DLL's folder \ name. */
void op_mod_file(WCHAR *dst, const WCHAR *name);
/* [section] key from the DLL's .ini (TheOnePatch.ini), or fallback; section and key are ASCII. */
int op_ini_int(const char *section, const char *key, int fallback);
/* Writes path whole or not at all: through path.tmp beside it, moved over path once complete.
 * 0 with GetLastError() set when it was not written; path is then as it was. */
int op_replace_file(const WCHAR *path, const void *data, int size);

/* The len bytes at addr can be read: committed memory, neither no-access nor a guard page. In a
 * Rings.exe other than the one the patch was made for, an address may hold nothing at all, so
 * anything read from the game while installing is checked with this first. */
int op_readable(DWORD addr, int len);
/* The len bytes at addr can be read and are expect. Use it for any check of the game's code. */
int op_code_is(DWORD addr, const void *expect, int len);
/* Each patch helper checks the code first, and leaves a site that is not the expected code, or
 * cannot be made writable, as it is: it says so in the log and returns 0. */
/* Overwrites len bytes at addr after checking that expect (len bytes) is what is there now. */
int op_patch_bytes(DWORD addr, const void *expect, const void *bytes, int len, const char *what);
/* Retargets the 5-byte call at site, which must currently call expected_target. */
int op_patch_call(DWORD site, DWORD expected_target, const void *new_target, const char *what);
/* Puts a 5-byte jump to target at addr, after checking expect (expect_len >= 5 bytes). */
int op_patch_jump(DWORD addr, const void *expect, int expect_len, const void *target, const char *what);

/* The screen size as the game knows it. */
void op_screen_size(int *width, int *height);
/* The 3D view should widen now (the battlefield; not menus or cutscenes). */
int op_view_widens(void);
/* A field of view as the game set it, if it is the one Hor+ last widened it to. */
float op_unwidened_fov(float fov);
/* The current map is the main menu's scene (MenuScene.wor). */
int op_is_menu_scene(void);
/* A map has loaded: on a wide screen the main menu's scene loses its floating volcanoes. */
void op_menu_scene_loaded(void);

void op_resolution_install(void);
void op_view_install(void);
void op_interface_install(void);
void op_effects_install(void);
void op_hotkeys_install(void);
void op_tooltips_install(void);
void op_key_letters_install(void);
void op_orders_install(void);
void op_terrain_install(void);
void op_crashes_install(void);
void op_loading_install(void);
void op_health_bars_install(void);
void op_heroes_install(void);
void op_debug_views_install(void);
/* A unit's type record (unit +0xD0) is a hero's: its Units id has IsHero set. */
int op_is_hero(const BYTE *type);
/* A player's color (D3DCOLOR), 0 when there is no such player. */
int op_player_color(int player, DWORD *color);
/* The screen opening and freeing hooks are both in place (op_interface_install). Without them
 * no screen is known: op_live_screen gives NULL, and the 3D view does not widen. */
int op_screens_tracked(void);
/* A screen's instance by Screens table index, while it exists. */
BYTE *op_live_screen(int screen);
/* Goes up each time the screen opens or is freed: its widgets are then new or gone, even when a
 * new instance has the address of the last one. */
unsigned op_screen_generation(int screen);
/* What is selected (0x4B9C1A): 1 one of the buildings, 2 only workers, 3 one other unit, 4 a mixed
 * group, 5-6 other panels; 0 outside a match. */
int op_selection_kind(void);
/* The local player has bought this BattleGear id (unknown counts as bought). */
int op_ability_bought(int gear);
/* Units.lqr id of the unit type whose abilities the console shows (0xB506D4). */
int op_current_unit_type(void);
/* The Goblin Slavemaster's first ability place is not an ability: 0x49D343, which both the
 * button and USE_BATTLE_GEAR_1 call, starts placing a War Post there, the Dark Banner
 * (Buildings.lqr 1, its name GameConsole 3000). */
#define UNIT_SLAVEMASTER 50
#define WAR_POST_TITLE 3000
/* Force attack (slot 8, its title GameConsole 8100) has no key; the key held for attack-move
 * (FORCEATTACKMOVE_MODIFIER) is shown on it as a hint. */
#define KEY_ATTACK_MOVE 106
#define FORCE_ATTACK_TITLE 8100
