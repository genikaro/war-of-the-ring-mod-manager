/* Ability names (GameConsole text ids), the ability's place, and for a passive ability its
 * BattleGear id (255 for one that is clicked). The place 0-3 is the button in action slots 0-3
 * and the key USE_BATTLE_GEAR_1-4 (hotkey slots 87-90); it is the BattleGear record's
 * SpecificIndex, which the game matches against the button's index (0x43A85D). The key buys an
 * ability not yet bought, and once bought uses it only when its spell is clicked (UsageType 1 or
 * 2, 0x49D343); so a passive ability has a key only until the player buys it. Made once from the
 * game's BattleGear, Spells and GameConsole tables as converted by War of the Ring Reforged;
 * Places of Power (index 100) are left out. One id, 7300, is also a research's title: tooltips.c
 * uses this table only while units are selected. */
#pragma once

#define ABILITY_CLICKED 255
static const struct {
    unsigned short text;
    unsigned char index, passive_gear;
} ability_titles[] = {
    {7000, 0, 255}, {7010, 1, 4}, {7020, 0, 255}, {7040, 0, 255}, {7050, 2, 1}, {7060, 3, 26},
    {7070, 0, 255}, {7090, 0, 255}, {7095, 0, 255}, {7100, 1, 255}, {7110, 0, 255}, {7120, 1, 255},
    {7130, 2, 255}, {7140, 0, 255}, {7150, 0, 255}, {7160, 2, 12}, {7170, 2, 10}, {7180, 0, 255},
    {7190, 1, 255}, {7200, 2, 255}, {7210, 1, 255}, {7220, 1, 25}, {7230, 0, 255}, {7240, 0, 255},
    {7250, 3, 255}, {7260, 1, 255}, {7270, 2, 255}, {7280, 1, 255}, {7290, 0, 255}, {7300, 0, 255},
    {7310, 0, 255}, {7320, 0, 255}, {7340, 0, 255}, {7350, 1, 38}, {7360, 2, 255}, {7370, 0, 255},
    {7380, 1, 255}, {7390, 2, 255}, {7400, 1, 255}, {7405, 2, 39}, {7410, 0, 255}, {7420, 2, 8},
    {7430, 0, 255}, {7440, 1, 255}, {7450, 3, 255}, {7460, 0, 255}, {7470, 1, 255}, {7480, 2, 255},
    {7490, 0, 255}, {7500, 3, 53}, {7510, 2, 52}, {8542, 2, 44}, {8550, 1, 50},
};
#define ABILITY_TITLE_COUNT ((int)(sizeof ability_titles / sizeof ability_titles[0]))
