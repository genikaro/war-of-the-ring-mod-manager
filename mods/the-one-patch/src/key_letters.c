/*
 * Key letters on the console's buttons: the key that presses a button, drawn over its icon.
 *
 * Every console button (vtable 0x727130) has a text of its own that the game never draws, because
 * its font id (+0x1A8) is -1. Giving it a font and a text makes the button draw the text with the
 * game's own text code, so the letter scales with the interface and stays in the 4:3 area.
 *
 * Which key a button has:
 * - The idle worker and Fate powers buttons always press the same key.
 * - The 12 action slots (controls 0x23-0x2E) show the selected building's panel from a table the
 *   game builds when a map loads (0x52749E): at PANEL_TABLE, 12 entries of {kind, id} for each
 *   building type, the type being building + 0xF0. Kind 1 trains or summons unit id, 2 researches
 *   technique id (the panel fill swaps in the next level of a chain), 4 upgrades the building,
 *   6 demolishes it, 7 ejects its garrison; 5, 8 and 9 are cursor modes that have no key. The
 *   click handler (0x49BE69) and the panel fill (0x4A5812) read the same table.
 *   hotkey_buttons.h gives the key of each unit and technique.
 * - With one unit or a mixed group selected (not only workers), slots 0-3 are the abilities of
 *   the unit (0x4A6591 fills them): slot N uses the ability whose BattleGear SpecificIndex is N,
 *   as the key USE_BATTLE_GEAR_N+1 does (both call 0x49D343 with N). The key buys an ability not
 *   bought yet, and uses a bought one only when its spell is clicked; so a passive ability gets a
 *   letter only until it is bought. The unit's own ability list says which spell is at each place.
 *   The Goblin Slavemaster's slot 0 is not an ability: 0x49D343 starts placing a War Post there
 *   (the Dark Banner), so it always gets USE_BATTLE_GEAR_1.
 * - Workers and other units have the same order buttons: slot 9 Hold ground, 10 Guard, 11 Patrol,
 *   and workers slot 7 Harvest. 8 Force attack has no key; it shows the key held for attack-move
 *   as a hint. With only workers selected, the
 *   console's middle shows the build page: button 0x68 + i places entry i + 1 of the side's list
 *   at BUILD_LISTS, whose building's BUILD_* key hotkey_buttons.h gives.
 * - With nothing selected and the Fate powers panel open (selection kind 5), slots 0-4 are the
 *   side's Fate powers in a fixed order (0x4A4C74 fills them, 0x49D208 casts them), each with
 *   its FATE_* key. A slot is filled only when the player has that power.
 *
 * Each frame, each slot with a key for what is selected shows it. Otherwise the slots get their
 * own font back (-1) with no text and no laid-out glyphs (W_GLYPHS, which are drawn even with no
 * font), because other panels use the same slots for other buttons.
 * A slot that already draws a text (font not -1) is taken only when that text is a key's name,
 * such as a fixed "F1", and gets it back afterwards; any other text is left alone and logged.
 *
 * The buttons are looked up again each time the console screen opens or is freed
 * (op_screen_generation), not only when its address changes: a new game frees the console with
 * its buttons, and the new console can get the old one's address. Writing to the old buttons
 * then crashed the game (0.11.0, loading a saved game during a game).
 *
 * [Interface] KeysOnButtons=0 turns the letters off (the Settings window's "Keys on buttons").
 * [Debug] KeyFont, KeySize, KeyAlignH, KeyAlignV, KeyMarginX, KeyMarginY (thousandths of the
 * screen) change the look while the game runs; KeyTune=1 also logs each console screen's widgets.
 */
#include "one_patch.h"
#include "hotkey_buttons.h"
#include "../../../tools/dik.h"

#define FRAME_SITE 0x40771D      /* call FRAME_FN, in the frame function (before the screenshot check) */
#define FRAME_FN 0x48D06B
#define SCREEN_WIDGET 0x5C9609   /* thiscall: ecx = screen, push control id; the widget or 0 */
#define SET_TEXT 0x5B6E8B        /* esi = widget, [esp+4] = &string; ret 4 */
#define SET_FONT 0x5B6E06        /* esi = widget, ebx = Fonts table id or -1; then lays the text out */
#define CLEAR_GLYPHS 0x5B7449    /* esi = widget + W_GLYPHS: frees the laid-out text */
#define LIVE_KEYS 0xB51454       /* the live key table's entries: {scan code, modifiers, enabled} */
#define CONSOLE_SCREEN 5         /* Screens table index of the console (the HUD at the bottom) */

#define CONSOLE 0xB52080         /* the console object, 0 outside a match */
#define SELECTION_KIND 0x4B9C1A  /* no arguments; reads the console, so only with one */
#define SELECTED_BUILDING 0xB506DC
#define LOCAL_PLAYER 0xB50618
#define OBJECT_OWNER 0x24        /* object vtable: thiscall, the owning player */
#define BUILDING_TYPE 0xF0       /* Buildings.lqr id; the panel table's row */
#define PANEL_TABLE 0xBC1568     /* {kind, id}[building type][12] */
#define PANEL_TYPES 41
#define PANEL_SLOTS 12
#define FIRST_SLOT_CONTROL 0x23
#define BUILD_LISTS 0xBC1468     /* the worker build pages: 16 {kind, Buildings id}, Light, then Dark at +0x80 */
#define BUILD_BUTTONS 15
#define FIRST_BUILD_CONTROL 0x68 /* button i builds entry i + 1 of its side's list (0x49C0C1) */
#define CONSOLE_SIDE 0xB4F4      /* the console's side: 1 Light, 2 Dark */
#define SELECTED_UNITS 0xB5064C  /* a list: first node at +0; a node is {next, ?, element} */
#define CURRENT_UNIT_TYPE 0xB506D4 /* Units.lqr id of the type whose abilities the panel shows */
#define UNIT_RECORD 0xD0         /* a unit's Units.lqr record; its first dword is the id */
#define UNIT_OWNER 0x504
#define UNIT_ABILITIES 0xDA0     /* a list of the unit's abilities: item[0] BattleGear id, +0x18 its spell */
#define ABILITY_SPELL 0x18       /* -> +0xC the Spells.lqr record */
#define SPELL_USAGE 0x38         /* UsageType: 0 passive, 1-2 clicked, 3 context-sensitive */
#define BATTLE_GEAR_RECORDS 0x750F70 /* BattleGear.lqr records, 0x74 bytes each */
#define BATTLE_GEAR_RECORD_SIZE 0x74
#define BATTLE_GEAR_INDEX 0x20   /* SpecificIndex: the ability's button and key */
#define PLAYERS 0xB505E4         /* +4: the player records, 0x560 bytes each (0x55CCE5) */
#define PLAYER_RECORD_SIZE 0x560
#define PLAYER_IN_USE 0x90       /* -1 when the record is not in use */
#define PLAYER_BOUGHT 0x348      /* a bit set of bought BattleGear ids, its bits at +8 (0x40A9D2) */
#define TECHNIQUE_RECORDS 0x750F78 /* Techniques.lqr records, 0xD0 bytes each */
#define TECHNIQUE_RECORD_SIZE 0xD0
#define TECHNIQUE_NEXT_LEVEL 0x10
#define FATE_POWERS 0xB73FD8     /* +1 a byte, 0 when there are none; +4 a bit set per player (12 bytes), its bits at +8 */
#define FATE_SLOTS 5

/* Hotkey slots (hotkey_names.h). */
#define KEY_NONE 255
#define KEY_UPGRADE_BUILDING 216
#define KEY_DEMOLISH_BUILDING 102
#define KEY_EJECT_GARRISON 138
#define KEY_IDLE_WORKER 166
#define KEY_FATE_POWERS 56
#define KEY_FIRST_ABILITY 87     /* USE_BATTLE_GEAR_1; 2-4 follow */
#define ABILITY_SLOTS 4
#define KEY_HARVEST 156
#define KEY_HOLD_GROUND 91       /* GUARD 92 and PATROL 93 follow */

/* The order buttons of workers and other units (0x49C0C1, 0x49C746, 0x49CB8B): slot 7 Harvest
 * (workers only), 8 Force attack (no key of its own), 9 Hold ground, 10 Guard, 11 Patrol. */
#define ORDER_SLOT_HARVEST 7
#define ORDER_SLOT_ATTACK 8      /* Force attack: no key presses it; the attack-move key as a hint */
#define ORDER_SLOT_HOLD_GROUND 9
#define ORDER_SLOTS_WITH_KEYS 3  /* Hold ground, Guard, Patrol */

#define W_ID 0x44
#define W_ALIGN_H 0x188
#define W_ALIGN_V 0x18C
#define W_SIZE 0x190
#define W_MARGIN_X 0x194
#define W_MARGIN_Y 0x198
#define W_FONT_ID 0x1A8
#define W_GLYPHS 0x1B0           /* the laid-out text (8 dwords); drawn whatever the font id */
#define W_TEXT 0x1D8
#define BUTTON_VTABLE 0x727130

#define F(object, offset) (*(float *)((BYTE *)(object) + (offset)))
#define D(object, offset) (*(DWORD *)((BYTE *)(object) + (offset)))

typedef struct {
    DWORD capacity;
    WCHAR *chars;
    DWORD length;
    BYTE owns, unused[3];
    DWORD extra;
} GameString;

/* The buttons that get a letter: the 12 action slots, the worker build page, then the fixed ones. */
static const struct {
    unsigned short control, key;
} fixed_buttons[] = {
    {0x1C, KEY_IDLE_WORKER},
    {0x06, KEY_FATE_POWERS},
};
#define FIXED_COUNT ((int)(sizeof fixed_buttons / sizeof fixed_buttons[0]))
#define FIRST_BUILD_TARGET PANEL_SLOTS
#define FIRST_FIXED_TARGET (PANEL_SLOTS + BUILD_BUTTONS)
#define TARGET_COUNT (FIRST_FIXED_TARGET + FIXED_COUNT)

static int target_control(int target)
{
    if (target < FIRST_BUILD_TARGET)
        return FIRST_SLOT_CONTROL + target;
    if (target < FIRST_FIXED_TARGET)
        return FIRST_BUILD_CONTROL + target - FIRST_BUILD_TARGET;
    return fixed_buttons[target - FIRST_FIXED_TARGET].control;
}

typedef struct {
    BYTE *widget;
    int owned;        /* the patch gave it a font; the fields below are the widget's own */
    int generation;   /* the look last applied */
    int warned;
    int had_text;     /* it drew a key name of the game's when taken: text, to give back */
    char text[32];
    DWORD font, align_h, align_v;
    float size, margin_x, margin_y;
} Target;

static Target targets[TARGET_COUNT];
static BYTE *console_screen;
static unsigned console_generation;   /* op_screen_generation when the targets were found */

static struct {
    int font, size, align_h, align_v, margin_x, margin_y, tune;
} look;
static int look_generation;

static BYTE *screen_widget(BYTE *screen, int control)
{
    BYTE *widget;
    DWORD fn = SCREEN_WIDGET;
    __asm__ volatile("push %2\n\tcall *%3" : "=a"(widget), "+c"(screen) : "r"(control), "r"(fn) : "edx", "memory", "cc");
    return widget;
}

static void set_font(BYTE *widget, int font)
{
    DWORD fn = SET_FONT;
    __asm__ volatile("call *%2" : "+S"(widget), "+b"(font) : "D"(fn) : "eax", "ecx", "edx", "memory", "cc");
}

/* The layout (0x5B6EC1) keeps the old glyphs when the text is empty, and draws them with no font. */
static void clear_glyphs(BYTE *widget)
{
    BYTE *glyphs = widget + W_GLYPHS;
    DWORD fn = CLEAR_GLYPHS;
    __asm__ volatile("call *%1" : "+S"(glyphs) : "r"(fn) : "eax", "ecx", "edx", "memory", "cc");
}

static void rebuild_text(BYTE *widget)
{
    DWORD fn = (*(DWORD **)widget)[0xEC / 4];
    __asm__ volatile("call *%1" : "+c"(widget) : "r"(fn) : "eax", "edx", "memory", "cc");
}

static void set_text(BYTE *widget, const char *label)
{
    static WCHAR chars[32];
    static GameString text;
    int n = 0;
    for (; label[n] && n < 31; n++)
        chars[n] = (WCHAR)(unsigned char)label[n];
    chars[n] = 0;
    text.capacity = 32;
    text.chars = chars;
    text.length = (DWORD)n;
    text.owns = 0;
    text.extra = 0;
    DWORD fn = SET_TEXT;
    __asm__ volatile("push %1\n\tcall *%2" : : "S"(widget), "D"(&text), "b"(fn) : "eax", "ecx", "edx", "memory", "cc");
}

static int same_text(BYTE *widget, const char *label)
{
    const GameString *text = (const GameString *)(widget + W_TEXT);
    DWORD n = 0;
    while (label[n])
        n++;
    if (text->length != n || (n && !text->chars))
        return 0;
    for (DWORD i = 0; i < n; i++)
        if (text->chars[i] != (WCHAR)(unsigned char)label[i])
            return 0;
    return 1;
}

int op_selection_kind(void)
{
    if (!*(BYTE **)CONSOLE)
        return 0;
    int kind;
    DWORD fn = SELECTION_KIND;
    __asm__ volatile("call *%1" : "=a"(kind) : "r"(fn) : "ecx", "edx", "memory", "cc");
    return kind;
}

/* "F1", "Ctrl+Q": a key's name as the game or the patch writes it. */
static int is_key_name(const char *text)
{
    const char *plus = text;
    for (const char *c = text; *c; c++)
        if (*c == '+')
            plus = c + 1;
    int len = 0;
    while (plus[len])
        len++;
    if (!len)
        return 0;
    for (int i = 0; i < DIK_KEY_COUNT; i++)
        if (dik_is(plus, len, dik_keys[i].label) || dik_is(plus, len, dik_keys[i].name))
            return 1;
    return 0;
}

/* The widget's own text as ASCII, other characters as '?'. */
static void widget_text(BYTE *widget, char *out, int cap)
{
    const GameString *text = (const GameString *)(widget + W_TEXT);
    int n = 0;
    if (text->chars)
        for (DWORD i = 0; i < text->length && n < cap - 1; i++)
            out[n++] = text->chars[i] >= 32 && text->chars[i] < 127 ? (char)text->chars[i] : '?';
    out[n] = 0;
}

static int object_owner(BYTE *object)
{
    int player;
    DWORD fn = (*(DWORD **)object)[OBJECT_OWNER / 4];
    __asm__ volatile("call *%2" : "=a"(player), "+c"(object) : "r"(fn) : "edx", "memory", "cc");
    return player;
}

static void dump_widget(const char *what, BYTE *widget)
{
    char line[1000];
    int n = wsprintfA(line, "%s %08x vt %06x id %x rect %d,%d %dx%d:", what, (DWORD)widget, D(widget, 0),
                      D(widget, W_ID), (int)(F(widget, 0x50) * 1000), (int)(F(widget, 0x54) * 1000),
                      (int)(F(widget, 0x64) * 1000), (int)(F(widget, 0x68) * 1000));
    if (D(widget, 0) != 0x7269B0 && D(widget, 0) != BUTTON_VTABLE) {
        op_log("%s", line);
        return;
    }
    for (int off = 0x170; off < 0x1F0; off += 4)
        n += wsprintfA(line + n, " %x=%x", off, D(widget, off));
    op_log("%s", line);
}

static void scan_screen(BYTE *screen)
{
    op_log("keys: console screen at %08x, its widgets:", (DWORD)screen);
    for (int id = 0; id < 0x900; id++) {
        BYTE *widget = screen_widget(screen, id);
        if (widget) {
            char what[32];
            wsprintfA(what, "  control %x", id);
            dump_widget(what, widget);
        }
    }
}

static void read_look(void)
{
    char ini[MAX_PATH];
    op_mod_file(ini, "TheOnePatch.ini");
    int font = GetPrivateProfileIntA("Debug", "KeyFont", 2, ini);
    int size = GetPrivateProfileIntA("Debug", "KeySize", 30, ini);
    int align_h = GetPrivateProfileIntA("Debug", "KeyAlignH", 1, ini);
    int align_v = GetPrivateProfileIntA("Debug", "KeyAlignV", 1, ini);
    int margin_x = GetPrivateProfileIntA("Debug", "KeyMarginX", 4, ini);
    int margin_y = GetPrivateProfileIntA("Debug", "KeyMarginY", 3, ini);
    look.tune = GetPrivateProfileIntA("Debug", "KeyTune", 0, ini);
    if (font != look.font || size != look.size || align_h != look.align_h || align_v != look.align_v ||
        margin_x != look.margin_x || margin_y != look.margin_y) {
        look.font = font, look.size = size, look.align_h = align_h, look.align_v = align_v;
        look.margin_x = margin_x, look.margin_y = margin_y;
        look_generation++;
        op_log("key letters: font %d size %d align %d,%d margin %d,%d", font, size, align_h, align_v,
               margin_x, margin_y);
    }
}

/* Techniques' keys, with each chain's later levels given its first level's key. */
static unsigned char chain_keys[TECHNIQUE_KEY_COUNT];
static BYTE *chain_records;

static int technique_key(int id)
{
    BYTE *records = *(BYTE **)TECHNIQUE_RECORDS;
    if (id < 0 || id >= TECHNIQUE_KEY_COUNT || !records)
        return KEY_NONE;
    if (records != chain_records) {
        chain_records = records;
        int levels = 0;
        for (int i = 0; i < TECHNIQUE_KEY_COUNT; i++)
            chain_keys[i] = technique_keys[i];
        for (int i = 0; i < TECHNIQUE_KEY_COUNT; i++) {
            if (technique_keys[i] == KEY_NONE)
                continue;
            int level = i;
            for (int step = 0; step < 16; step++) {
                level = *(int *)(records + level * TECHNIQUE_RECORD_SIZE + TECHNIQUE_NEXT_LEVEL);
                if (level < 0 || level >= TECHNIQUE_KEY_COUNT || chain_keys[level] != KEY_NONE)
                    break;
                chain_keys[level] = technique_keys[i];
                levels++;
            }
        }
        op_log("key letters: %d later research levels share their chain's key", levels);
    }
    return chain_keys[id];
}

static int panel_key(int kind, int id)
{
    switch (kind) {
    case 1:
        return id >= 0 && id < UNIT_KEY_COUNT ? unit_keys[id] : KEY_NONE;
    case 2:
        return technique_key(id);
    case 4:
        return KEY_UPGRADE_BUILDING;
    case 6:
        return KEY_DEMOLISH_BUILDING;
    case 7:
        return KEY_EJECT_GARRISON;
    }
    return KEY_NONE;
}

static void key_label(int key, char *label, int cap)
{
    label[0] = 0;
    if (key == KEY_NONE)
        return;
    const int *entry = (const int *)(LIVE_KEYS + key * 12);
    dik_format(entry[0], (unsigned)entry[1], 1, label, cap);
}

/* The selected building's panel: each slot's label, or 0 when no own building is selected. */
static int building_labels(char labels[][32])
{
    static DWORD logged_types[2];
    BYTE *building = *(BYTE **)SELECTED_BUILDING;
    if (!building || object_owner(building) != *(int *)LOCAL_PLAYER)
        return 0;
    int type = *(int *)(building + BUILDING_TYPE);
    if (type < 0 || type >= PANEL_TYPES)
        return 0;
    const int *row = (const int *)(PANEL_TABLE + type * PANEL_SLOTS * 8);
    for (int i = 0; i < PANEL_SLOTS; i++)
        key_label(panel_key(row[i * 2], row[i * 2 + 1]), labels[i], 32);

    if (!(logged_types[type / 32] & (1u << (type % 32)))) {
        logged_types[type / 32] |= 1u << (type % 32);
        char line[1000];
        int n = wsprintfA(line, "key letters: building type %d:", type);
        for (int i = 0; i < PANEL_SLOTS; i++)
            n += wsprintfA(line + n, " %d/%d=%s", row[i * 2], row[i * 2 + 1], labels[i][0] ? labels[i] : "-");
        op_log("%s", line);
    }
    return 1;
}

/* The unit whose abilities the panel shows: the first selected one of the current type, as
 * 0x49D343 finds it; 0 when there is none or it is not the player's. The lists are walked without
 * the game's iterators, which also move a cursor kept in the list. */
static BYTE *ability_unit(void)
{
    int type = *(int *)CURRENT_UNIT_TYPE;
    for (BYTE **node = *(BYTE ***)SELECTED_UNITS; node; node = (BYTE **)node[0]) {
        BYTE *unit = node[2];
        const int *record = unit ? *(const int **)(unit + UNIT_RECORD) : NULL;
        if (record && record[0] == type)
            return *(int *)(unit + UNIT_OWNER) == *(int *)LOCAL_PLAYER ? unit : NULL;
    }
    return NULL;
}

int op_current_unit_type(void)
{
    return *(int *)CURRENT_UNIT_TYPE;
}

int op_ability_bought(int gear)
{
    BYTE *players = *(BYTE **)(PLAYERS + 4);
    int player = *(int *)LOCAL_PLAYER;
    if (!players || player < 0 || player >= 16 || gear < 0 || gear >= 1024)
        return 1;
    BYTE *record = players + player * PLAYER_RECORD_SIZE;
    const DWORD *bits = *(const DWORD **)(record + PLAYER_BOUGHT + 8);
    if (*(int *)(record + PLAYER_IN_USE) == -1 || !bits)
        return 1;
    return (bits[gear >> 5] >> (gear & 31)) & 1;
}

/* The unit has an ability at this place that its key does something for (0x49D343): not bought
 * yet (the key buys it), or bought and clicked, not passive or context-sensitive. */
static int ability_has_key(BYTE *unit, int index)
{
    BYTE *gear = *(BYTE **)BATTLE_GEAR_RECORDS;
    if (!gear)
        return 0;
    for (BYTE **node = *(BYTE ***)(unit + UNIT_ABILITIES); node; node = (BYTE **)node[0]) {
        const int *item = (const int *)node[2];
        if (!item || item[0] < 0 || item[0] >= 1024)
            continue;
        if (*(int *)(gear + item[0] * BATTLE_GEAR_RECORD_SIZE + BATTLE_GEAR_INDEX) != index)
            continue;
        if (!op_ability_bought(item[0]))
            return 1;
        BYTE *spell = *(BYTE **)((BYTE *)item + ABILITY_SPELL);
        BYTE *record = spell ? *(BYTE **)(spell + 0xC) : NULL;
        int usage = record ? *(int *)(record + SPELL_USAGE) : -1;
        return usage == 1 || usage == 2;
    }
    return 0;
}

/* Hold ground, Guard and Patrol, in slots 9-11 for workers and other units alike, and the
 * attack-move key on Force attack (slot 8) as a hint: held while ordering a move, it attacks on
 * the way, as the button's cursor does. */
static void order_labels(char labels[][32])
{
    key_label(KEY_ATTACK_MOVE, labels[ORDER_SLOT_ATTACK], 32);
    for (int i = 0; i < ORDER_SLOTS_WITH_KEYS; i++)
        key_label(KEY_HOLD_GROUND + i, labels[ORDER_SLOT_HOLD_GROUND + i], 32);
}

/* Workers: their orders, and the build page of the console's side. */
static void worker_labels(char labels[][32])
{
    static int logged_side;
    BYTE **first = *(BYTE ***)SELECTED_UNITS;
    BYTE *worker = first ? first[2] : NULL;
    int side = *(int *)(*(BYTE **)CONSOLE + CONSOLE_SIDE);
    if (!worker || *(int *)(worker + UNIT_OWNER) != *(int *)LOCAL_PLAYER || (side != 1 && side != 2))
        return;
    key_label(KEY_HARVEST, labels[ORDER_SLOT_HARVEST], 32);
    order_labels(labels);

    const int *list = (const int *)(BUILD_LISTS + (side == 2 ? 0x80 : 0));
    for (int i = 0; i < BUILD_BUTTONS; i++) {
        int kind = list[(i + 1) * 2], building = list[(i + 1) * 2 + 1];
        if (kind != -1 && building >= 0 && building < BUILDING_KEY_COUNT)
            key_label(building_keys[building], labels[FIRST_BUILD_TARGET + i], 32);
    }
    if (logged_side != side) {
        logged_side = side;
        char line[1000];
        int n = wsprintfA(line, "key letters: %s build page:", side == 1 ? "Light" : "Dark");
        for (int i = 0; i < BUILD_BUTTONS + 1; i++)
            n += wsprintfA(line + n, " %d/%d=%s", list[i * 2], list[i * 2 + 1],
                           i && labels[FIRST_BUILD_TARGET + i - 1][0] ? labels[FIRST_BUILD_TARGET + i - 1] : "-");
        op_log("%s", line);
    }
}

/* The Fate powers panel's slots 0-4 for each side: the power (GlobalSpells.lqr id) and its key,
 * whose callback casts the same id (0x467B37-0x467CA8). */
static const struct {
    unsigned char power, key;
} fate_slots[2][FATE_SLOTS] = {
    /* Light: FATE_BLIND, FATE_BRAMBLES, FATE_HEROIC_LEGACY, FATE_BLESSED_WIND, FATE_SUMMON_ENT */
    {{4, 71}, {6, 82}, {5, 86}, {3, 103}, {1, 59}},
    /* Dark: FATE_SUMMON_BOG, FATE_MURDER_OF_CROWS, FATE_VILE_SURGE, FATE_SUMMON_OBELISK, FATE_SUMMON_BALROG */
    {{7, 160}, {8, 162}, {2, 163}, {9, 164}, {0, 161}},
};

/* The local player has this Fate power, as 0x54509E reads it; the panel shows only those. */
static int has_fate_power(int power)
{
    const BYTE *powers = (const BYTE *)FATE_POWERS;
    int player = *(int *)LOCAL_PLAYER;
    if (!powers[1] || player < 0 || player >= 16)
        return 0;
    const DWORD *bits = *(const DWORD **)(powers + 4 + player * 12 + 8);
    return bits && ((bits[power >> 5] >> (power & 31)) & 1);
}

/* The Fate powers panel: slots 0-4 for the console's side. */
static void fate_labels(char labels[][32])
{
    static int logged_side;
    int side = *(int *)(*(BYTE **)CONSOLE + CONSOLE_SIDE);
    if (side != 1 && side != 2)
        return;
    for (int i = 0; i < FATE_SLOTS; i++)
        if (has_fate_power(fate_slots[side - 1][i].power))
            key_label(fate_slots[side - 1][i].key, labels[i], 32);
    if (logged_side != side) {
        logged_side = side;
        op_log("key letters: %s Fate powers: %s %s %s %s %s", side == 1 ? "Light" : "Dark",
               labels[0][0] ? labels[0] : "-", labels[1][0] ? labels[1] : "-", labels[2][0] ? labels[2] : "-",
               labels[3][0] ? labels[3] : "-", labels[4][0] ? labels[4] : "-");
    }
}

/* Each button's label for what is selected; all empty when nothing has keys. */
static void panel_labels(char labels[][32])
{
    static int logged_type = -1, logged_keys = -1;
    BYTE *unit;
    int keys = 0;
    for (int i = 0; i < FIRST_FIXED_TARGET; i++)
        labels[i][0] = 0;
    switch (op_selection_kind()) {
    case 1:
        building_labels(labels);
        break;
    case 2: /* only workers */
        worker_labels(labels);
        break;
    case 3: /* one unit, not a worker */
    case 4: /* a mixed group: the abilities of the group's current unit type */
        unit = ability_unit();
        if (!unit)
            break;
        order_labels(labels);
        for (int i = 0; i < ABILITY_SLOTS; i++)
            if (ability_has_key(unit, i)) {
                key_label(KEY_FIRST_ABILITY + i, labels[i], 32);
                keys |= 1 << i;
            }
        /* The Slavemaster's first place is the Dark Banner, whatever abilities it has. */
        if (*(int *)CURRENT_UNIT_TYPE == UNIT_SLAVEMASTER) {
            key_label(KEY_FIRST_ABILITY, labels[0], 32);
            keys |= 1;
        }
        /* Logged when the unit type or its keyed places change (an ability bought). */
        if (logged_type != *(int *)CURRENT_UNIT_TYPE || logged_keys != keys) {
            logged_type = *(int *)CURRENT_UNIT_TYPE;
            logged_keys = keys;
            op_log("key letters: unit type %d, abilities: %s %s %s %s", logged_type, labels[0][0] ? labels[0] : "-",
                   labels[1][0] ? labels[1] : "-", labels[2][0] ? labels[2] : "-", labels[3][0] ? labels[3] : "-");
        }
        break;
    case 5: /* nothing selected, the Fate powers panel open */
        fate_labels(labels);
        break;
    }
}

static void release(Target *t)
{
    BYTE *w = t->widget;
    F(w, W_SIZE) = t->size;
    D(w, W_ALIGN_H) = t->align_h;
    D(w, W_ALIGN_V) = t->align_v;
    F(w, W_MARGIN_X) = t->margin_x;
    F(w, W_MARGIN_Y) = t->margin_y;
    if (t->had_text) {
        set_text(w, t->text);
        set_font(w, (int)t->font);
    } else {
        /* Back to no text at all: the font alone would leave the letter drawn. */
        set_text(w, "");
        set_font(w, (int)t->font);
        clear_glyphs(w);
    }
    t->owned = 0;
}

static void show(Target *t, const char *label)
{
    BYTE *w = t->widget;
    if (!w)
        return;
    if (!label[0]) {
        if (t->owned)
            release(t);
        return;
    }
    if (!t->owned) {
        t->had_text = (int)D(w, W_FONT_ID) != -1;
        if (t->had_text) {
            widget_text(w, t->text, sizeof t->text);
            if (!is_key_name(t->text)) {
                if (!t->warned) {
                    t->warned = 1;
                    op_log("key letters: control %x has its own text \"%s\" (font %d), left alone", D(w, W_ID),
                           t->text, (int)D(w, W_FONT_ID));
                }
                return;
            }
            op_log("key letters: control %x shows the key name \"%s\"; it now shows \"%s\"", D(w, W_ID), t->text,
                   label);
        }
        t->owned = 1;
        t->generation = 0;
        t->font = D(w, W_FONT_ID);
        t->align_h = D(w, W_ALIGN_H);
        t->align_v = D(w, W_ALIGN_V);
        t->size = F(w, W_SIZE);
        t->margin_x = F(w, W_MARGIN_X);
        t->margin_y = F(w, W_MARGIN_Y);
    }
    if (!same_text(w, label))
        set_text(w, label);
    if (t->generation != look_generation) {
        t->generation = look_generation;
        F(w, W_SIZE) = (float)look.size / 1000.0f;
        D(w, W_ALIGN_H) = (DWORD)look.align_h;
        D(w, W_ALIGN_V) = (DWORD)look.align_v;
        F(w, W_MARGIN_X) = (float)look.margin_x / 1000.0f;
        F(w, W_MARGIN_Y) = (float)look.margin_y / 1000.0f;
        if ((int)D(w, W_FONT_ID) != look.font)
            set_font(w, look.font);
        else
            rebuild_text(w);
    }
}

static void find_targets(BYTE *screen)
{
    int found = 0;
    for (int i = 0; i < TARGET_COUNT; i++) {
        int control = target_control(i);
        BYTE *widget = screen_widget(screen, control);
        if (widget && (D(widget, 0) != BUTTON_VTABLE || (int)D(widget, W_ID) != control)) {
            op_log("key letters: control %x is not a button (vtable %06x), skipped", control, D(widget, 0));
            widget = NULL;
        }
        Target fresh = {0};
        fresh.widget = widget;
        targets[i] = fresh;
        found += widget != NULL;
    }
    op_log("key letters: console screen at %08x, %d of %d buttons found", (DWORD)screen, found, TARGET_COUNT);
}

void __cdecl op_key_letters_frame(void)
{
    static unsigned frames;
    if ((frames++ % 120) == 0)
        read_look();

    BYTE *screen = op_live_screen(CONSOLE_SCREEN);
    unsigned generation = op_screen_generation(CONSOLE_SCREEN);
    if (screen != console_screen || generation != console_generation) {
        /* A new console, or none: the last one's widgets are gone, even when the new console
         * has the same address, so they are not released. */
        console_screen = screen;
        console_generation = generation;
        if (!screen)
            return;
        if (look.tune)
            scan_screen(screen);
        find_targets(screen);
    }
    if (!screen)
        return;

    char labels[TARGET_COUNT][32];
    panel_labels(labels);
    for (int i = 0; i < FIXED_COUNT; i++)
        key_label(fixed_buttons[i].key, labels[FIRST_FIXED_TARGET + i], 32);
    for (int i = 0; i < TARGET_COUNT; i++)
        show(&targets[i], labels[i]);
}

DWORD op_frame_fn = FRAME_FN;
extern void op_frame_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    ".globl _op_frame_stub\n"
    "_op_frame_stub:\n"
    "    pushad\n"
    "    call _op_key_letters_frame\n"
    "    popad\n"
    "    jmp dword ptr [_op_frame_fn]\n"
    ".att_syntax prefix\n");

void op_key_letters_install(void)
{
    if (!op_config.keys_on_buttons) {
        op_log("key letters: not shown ([Interface] KeysOnButtons=0)");
        return;
    }
    int patched = op_patch_call(FRAME_SITE, FRAME_FN, op_frame_stub, "key letters frame");
    op_log("key letters: %d of 1 sites patched", patched);
}
