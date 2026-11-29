/*
 * The key in tooltip titles: "Гондорский мечник (F1)" for the button that trains it.
 *
 * The tooltip screen (vtable 0x7217D0) keeps two tooltips, at +0x2E8 and +0x390, each with its
 * title text widget at +0x44 (collected by 0x4AA1F7). The fill functions (0x4AA529-0x4AC019,
 * one per kind of thing under the pointer) set the title with SET_TEXT_ID (ecx = text id of the
 * GameConsole table, esi = widget). That resolves the id through the screen's text table and
 * leaves the text in the widget's own string at +0x1D8 (UTF-16; capacity, buffer, length).
 *
 * After each title is set, the patch looks its text id up in hotkey_titles (the name of a unit
 * a key trains or summons, of a technique a key researches, or of a Fate power a key casts,
 * whose tooltip's title is set at 0x4AB1A0) and, when that key is bound in
 * the live table, sets the title again with the key appended. Keeping the widget's text id
 * (+0x184) makes the game skip the title while the same thing stays under the pointer.
 *
 * While units are selected (not only workers), an ability's name (hotkey_abilities.h) gets the key
 * of its place, USE_BATTLE_GEAR_1-4, except a passive ability the player has bought. The ability
 * tooltip's title is set at 0x4AAC7A. One id is both an ability's and a research's name, so the
 * selection decides which key it gets.
 */
#include "one_patch.h"
#include "hotkey_titles.h"
#include "hotkey_abilities.h"
#include "../../../tools/dik.h"

#define SET_TEXT_ID 0x5B6CAA     /* ecx = text id, esi = widget */
#define SET_TEXT 0x5B6E8B        /* esi = widget, [esp+4] = &string; ret 4 */
#define LIVE_KEYS 0xB51454       /* the live key table's entries: {scan code, modifiers, enabled} */
#define WIDGET_TEXT_ID 0x184
#define WIDGET_TEXT 0x1D8

typedef struct {
    DWORD capacity;
    WCHAR *chars;
    DWORD length;
    BYTE owns, unused[3];
    DWORD extra;
} GameString;

/* The calls that set a tooltip's title: "mov esi, [tooltip + 0x44]; call SET_TEXT_ID". */
static const DWORD title_sites[] = {
    0x4AAB86, 0x4AAC7A, 0x4AB09C, 0x4AB1A0, 0x4AB2CA, 0x4AB36B, 0x4AB40E, 0x4AB6DC, 0x4AB75E, 0x4ABA76,
};

#define KEY_FIRST_ABILITY 87     /* USE_BATTLE_GEAR_1; 2-4 follow */

static int title_slot(int text)
{
    int kind = op_selection_kind();
    if (text == FORCE_ATTACK_TITLE)
        return KEY_ATTACK_MOVE;
    if ((kind == 3 || kind == 4) && text == WAR_POST_TITLE && op_current_unit_type() == UNIT_SLAVEMASTER)
        return KEY_FIRST_ABILITY;
    if (kind == 3 || kind == 4)
        for (int i = 0; i < ABILITY_TITLE_COUNT; i++)
            if (ability_titles[i].text == text) {
                /* A passive ability's key only buys it. */
                int gear = ability_titles[i].passive_gear;
                if (gear != ABILITY_CLICKED && op_ability_bought(gear))
                    return -1;
                return KEY_FIRST_ABILITY + ability_titles[i].index;
            }
    for (int i = 0; i < HOTKEY_TITLE_COUNT; i++)
        if (hotkey_titles[i].text == text)
            return hotkey_titles[i].slot;
    return -1;
}

void __cdecl op_tooltip_title(int old_text, int text, BYTE *widget)
{
    if (text == -1 || text == old_text)
        return;
    int slot = title_slot(text);
    if (slot < 0)
        return;
    const int *key = (const int *)(LIVE_KEYS + slot * 12);
    char label[48];
    dik_format(key[0], (unsigned)key[1], 1, label, sizeof label);
    const GameString *title = (const GameString *)(widget + WIDGET_TEXT);
    if (!label[0] || !title->chars || !title->length || title->length > 200)
        return;

    static WCHAR chars[260];
    static GameString with_key;
    int n = 0;
    for (DWORD i = 0; i < title->length; i++)
        chars[n++] = title->chars[i];
    chars[n++] = ' ';
    chars[n++] = '(';
    for (const char *c = label; *c && n < 256; c++)
        chars[n++] = (WCHAR)(unsigned char)*c;
    chars[n++] = ')';
    chars[n] = 0;
    with_key.capacity = 260;
    with_key.chars = chars;
    with_key.length = (DWORD)n;
    with_key.owns = 0;
    with_key.extra = 0;

    DWORD set_text = SET_TEXT;
    __asm__ volatile("push %1\n\tcall *%2" : : "S"(widget), "D"(&with_key), "b"(set_text)
                     : "eax", "ecx", "edx", "memory", "cc");
    *(int *)(widget + WIDGET_TEXT_ID) = text;
}

DWORD op_set_text_id = SET_TEXT_ID;
extern void op_title_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* Replaces "call SET_TEXT_ID" for a title: the title, then the key appended. */
    ".globl _op_title_stub\n"
    "_op_title_stub:\n"
    "    push ecx\n"                            /* the new text id */
    "    push dword ptr [esi+0x184]\n"          /* the widget's text id before */
    "    call dword ptr [_op_set_text_id]\n"
    "    pushad\n"
    "    push esi\n"
    "    push dword ptr [esp+40]\n"
    "    push dword ptr [esp+40]\n"
    "    call _op_tooltip_title\n"
    "    add esp, 12\n"
    "    popad\n"
    "    add esp, 8\n"
    "    ret\n"
    ".att_syntax prefix\n");

void op_tooltips_install(void)
{
    if (!op_config.show_keys) {
        op_log("tooltips: keys not shown ([Interface] ShowKeys=0)");
        return;
    }
    int patched = 0, count = (int)(sizeof title_sites / sizeof title_sites[0]);
    for (int i = 0; i < count; i++)
        patched += op_patch_call(title_sites[i], SET_TEXT_ID, op_title_stub, "tooltip title");
    op_log("tooltips: %d of %d title sites patched, %d titles with keys", patched, count, HOTKEY_TITLE_COUNT);
}
