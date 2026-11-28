/* The hotkey slot of the key that does what an action panel button does, by the button's id:
 * a unit (Units.lqr) it trains or summons, or a technique (Techniques.lqr) it researches; 255 is
 * none. A research key passes the first level of its chain; key_letters.c follows the chain for
 * the later levels. Made once from a scan of the key registrations in Rings.exe 1.01.0011
 * (0x468D80-0x46C800): each key's callback is "push id; call 0x467886" (train) or
 * "push id; call 0x4679D6" (research); see HOTKEYS.md. The Citadel's worker key (slot 210,
 * callback 0x467780) picks the worker by race, so units 0x25-0x27 have it by hand. */
#pragma once

#define UNIT_KEY_COUNT 54
static const unsigned char unit_keys[UNIT_KEY_COUNT] = {
    255, 129, 206, 255, 207, 255, 255, 195, 204, 203, 255, 215, 211, 255, 214, 212, 213, 255, 255,
    255, 208, 115, 116, 255, 255, 241, 255, 122, 124, 123, 125, 255, 128, 255, 117, 130, 131, 210,
    210, 210, 97, 255, 255, 255, 255, 255, 255, 205, 202, 98, 99, 121, 240, 209,
};

#define TECHNIQUE_KEY_COUNT 70
static const unsigned char technique_keys[TECHNIQUE_KEY_COUNT] = {
    237, 217, 255, 255, 227, 255, 255, 218, 255, 255, 226, 225, 219, 255, 238, 228, 255, 255, 232,
    144, 230, 229, 231, 255, 134, 255, 233, 255, 255, 234, 255, 255, 221, 132, 255, 255, 133, 255,
    255, 139, 135, 136, 137, 255, 255, 149, 255, 255, 150, 255, 255, 151, 239, 255, 157, 255, 255,
    140, 255, 255, 141, 255, 255, 159, 142, 194, 145, 235, 148, 143,
};

/* The hotkey slot of the worker key that builds each building (Buildings.lqr id), for the worker
 * build page: each BUILD_* key's callback is "push id; pop eax; call 0x4AFB39", as a click on the
 * page's button is. */
#define BUILDING_KEY_COUNT 35
static const unsigned char building_keys[BUILDING_KEY_COUNT] = {
    255, 255, 188, 190, 191, 193, 192, 197, 201, 198, 196, 200, 189, 108, 180, 120, 177, 185, 178,
    186, 187, 183, 179, 181, 184, 255, 255, 255, 255, 255, 255, 255, 255, 199, 182,
};
