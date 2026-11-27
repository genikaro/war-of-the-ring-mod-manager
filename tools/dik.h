/*
 * DirectInput key codes (DIK_*), which War of the Ring stores for its hotkeys, with the names
 * Hotkeys.ini uses (DirectInput's, without DIK_) and the names shown to players. Shared by the
 * mod manager and the mods; header only, no C runtime.
 *
 * A key is a scan code: it names a key's position, not its letter, so Q is the key left of W on
 * any layout. Modifiers are the game's mask: LCtrl 1, RCtrl 2, LShift 4, RShift 8, LAlt 16,
 * RAlt 32; Ctrl, Shift and Alt are both sides (3, 12, 48).
 */
#pragma once

typedef struct {
    unsigned char code;
    const char *name, *label;
} DikKey;

static const DikKey dik_keys[] = {
    {1, "ESCAPE", "Esc"}, {2, "1", "1"}, {3, "2", "2"}, {4, "3", "3"}, {5, "4", "4"}, {6, "5", "5"},
    {7, "6", "6"}, {8, "7", "7"}, {9, "8", "8"}, {10, "9", "9"}, {11, "0", "0"}, {12, "MINUS", "-"},
    {13, "EQUALS", "="}, {14, "BACK", "Backspace"}, {15, "TAB", "Tab"}, {16, "Q", "Q"}, {17, "W", "W"},
    {18, "E", "E"}, {19, "R", "R"}, {20, "T", "T"}, {21, "Y", "Y"}, {22, "U", "U"}, {23, "I", "I"},
    {24, "O", "O"}, {25, "P", "P"}, {26, "LBRACKET", "["}, {27, "RBRACKET", "]"}, {28, "RETURN", "Enter"},
    {29, "LCONTROL", "Left Ctrl"}, {30, "A", "A"}, {31, "S", "S"}, {32, "D", "D"}, {33, "F", "F"},
    {34, "G", "G"}, {35, "H", "H"}, {36, "J", "J"}, {37, "K", "K"}, {38, "L", "L"}, {39, "SEMICOLON", ";"},
    {40, "APOSTROPHE", "'"}, {41, "GRAVE", "`"}, {42, "LSHIFT", "Left Shift"}, {43, "BACKSLASH", "\\"},
    {44, "Z", "Z"}, {45, "X", "X"}, {46, "C", "C"}, {47, "V", "V"}, {48, "B", "B"}, {49, "N", "N"},
    {50, "M", "M"}, {51, "COMMA", ","}, {52, "PERIOD", "."}, {53, "SLASH", "/"}, {54, "RSHIFT", "Right Shift"},
    {55, "MULTIPLY", "Num *"}, {56, "LMENU", "Left Alt"}, {57, "SPACE", "Space"}, {58, "CAPITAL", "Caps Lock"},
    {59, "F1", "F1"}, {60, "F2", "F2"}, {61, "F3", "F3"}, {62, "F4", "F4"}, {63, "F5", "F5"},
    {64, "F6", "F6"}, {65, "F7", "F7"}, {66, "F8", "F8"}, {67, "F9", "F9"}, {68, "F10", "F10"},
    {69, "NUMLOCK", "Num Lock"}, {70, "SCROLL", "Scroll Lock"}, {71, "NUMPAD7", "Num 7"},
    {72, "NUMPAD8", "Num 8"}, {73, "NUMPAD9", "Num 9"}, {74, "SUBTRACT", "Num -"}, {75, "NUMPAD4", "Num 4"},
    {76, "NUMPAD5", "Num 5"}, {77, "NUMPAD6", "Num 6"}, {78, "ADD", "Num +"}, {79, "NUMPAD1", "Num 1"},
    {80, "NUMPAD2", "Num 2"}, {81, "NUMPAD3", "Num 3"}, {82, "NUMPAD0", "Num 0"}, {83, "DECIMAL", "Num ."},
    {86, "OEM_102", "\\ (left of Z)"}, {87, "F11", "F11"}, {88, "F12", "F12"},
    {156, "NUMPADENTER", "Num Enter"}, {157, "RCONTROL", "Right Ctrl"}, {181, "DIVIDE", "Num /"},
    {183, "SYSRQ", "Print Screen"}, {184, "RMENU", "Right Alt"}, {197, "PAUSE", "Pause"},
    {199, "HOME", "Home"}, {200, "UP", "Up"}, {201, "PRIOR", "Page Up"}, {203, "LEFT", "Left"},
    {205, "RIGHT", "Right"}, {207, "END", "End"}, {208, "DOWN", "Down"}, {209, "NEXT", "Page Down"},
    {210, "INSERT", "Insert"}, {211, "DELETE", "Delete"}, {219, "LWIN", "Left Win"}, {220, "RWIN", "Right Win"},
    {221, "APPS", "Menu"},
};
#define DIK_KEY_COUNT ((int)(sizeof dik_keys / sizeof dik_keys[0]))

/* Both sides first, so a mask of 3 is written "Ctrl", not "LCtrl+RCtrl". */
static const struct {
    unsigned bits;
    const char *name;
} dik_mods[] = {
    {3, "Ctrl"}, {1, "LCtrl"}, {2, "RCtrl"}, {12, "Shift"}, {4, "LShift"}, {8, "RShift"},
    {48, "Alt"}, {16, "LAlt"}, {32, "RAlt"},
};
#define DIK_MOD_COUNT ((int)(sizeof dik_mods / sizeof dik_mods[0]))

static inline int dik_upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* The first len chars of s are name, ignoring case. */
static inline int dik_is(const char *s, int len, const char *name)
{
    int i = 0;
    for (; i < len && name[i]; i++)
        if (dik_upper((unsigned char)s[i]) != dik_upper((unsigned char)name[i]))
            return 0;
    return i == len && !name[i];
}

static inline const DikKey *dik_by_code(int code)
{
    for (int i = 0; i < DIK_KEY_COUNT; i++)
        if (dik_keys[i].code == code)
            return &dik_keys[i];
    return 0;
}

/*
 * "Ctrl+Q", "NUMPAD5", "" (no key). Spaces around the parts are ignored. Returns 1 and sets
 * *code (0 for no key) and *mods, or 0 when the text is not a key.
 */
static inline int dik_parse(const char *text, int *code, unsigned *mods)
{
    *code = 0;
    *mods = 0;
    const char *p = text;
    for (;;) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            return *mods == 0;   /* "" is no key; "Ctrl+" is not a key */
        const char *end = p;
        while (*end && *end != '+')
            end++;
        int len = (int)(end - p);
        while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t'))
            len--;
        if (*end == '+') {
            int found = 0;
            for (int i = 0; i < DIK_MOD_COUNT && !found; i++)
                if (dik_is(p, len, dik_mods[i].name)) {
                    *mods |= dik_mods[i].bits;
                    found = 1;
                }
            if (!found)
                return 0;
            p = end + 1;
            continue;
        }
        for (int i = 0; i < DIK_KEY_COUNT; i++)
            if (dik_is(p, len, dik_keys[i].name)) {
                *code = dik_keys[i].code;
                return 1;
            }
        return 0;
    }
}

/* Writes "Ctrl+Q" (names, for the .ini) or "Ctrl+Num 5" (labels, for players); "" for no key. */
static inline void dik_format(int code, unsigned mods, int labels, char *out, int cap)
{
    int n = 0;
    out[0] = 0;
    const DikKey *key = dik_by_code(code);
    if (!key)
        return;
    for (int i = 0; i < DIK_MOD_COUNT; i++)
        if ((mods & dik_mods[i].bits) == dik_mods[i].bits) {
            for (const char *s = dik_mods[i].name; *s && n < cap - 2; s++)
                out[n++] = *s;
            out[n++] = '+';
            mods &= ~dik_mods[i].bits;
        }
    for (const char *s = labels ? key->label : key->name; *s && n < cap - 1; s++)
        out[n++] = *s;
    out[n] = 0;
}

/* Two bindings can be pressed with the same keys: the same key, and modifiers that overlap. */
static inline int dik_same_press(int code_a, unsigned mods_a, int code_b, unsigned mods_b)
{
    return code_a && code_a == code_b && ((mods_a & mods_b) || mods_a == mods_b);
}
