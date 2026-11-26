/*
 * Any resolution, defaulting to the desktop's.
 *
 * Rings.exe 1.01 only knows display modes by index (2..9), each with a fixed size: 640x480
 * up to 1600x1200 in the original, or a fixed list of widescreen sizes in community-patched
 * executables. Two functions decide everything:
 *
 *   MODE_SIZE (0x5A64E0)      mode index (eax) -> width (*edi) and height (*esi). Used to
 *                             list the adapter's supported modes, to size the back buffer
 *                             and to answer "how big is the screen".
 *   MODE_FROM_INI (0x5A65C7)  Rings.ini Width/Height -> mode index (*eax); a size it does
 *                             not know becomes index 4.
 *
 * The patch makes every fullscreen index (2..9) mean the configured size, and makes the ini
 * lookup always answer index 2, so the game enumerates, validates and creates the device at
 * that size. The in-game resolution list then has the one entry.
 */
#include "one_patch.h"

#define MODE_SIZE        0x5A64E0
#define MODE_SIZE_TABLE  0x5A64E9   /* jmp [eax*4+table], right after the 9 bytes we replace */
#define MODE_SIZE_NONE   0x5A6598   /* index out of range: width = height = 0 */
#define MODE_FROM_INI    0x5A65C7

int op_resolution_width, op_resolution_height;
DWORD op_mode_size_table = MODE_SIZE_TABLE, op_mode_size_none = MODE_SIZE_NONE;
extern void op_mode_size_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    ".globl _op_mode_size_stub\n"
    "_op_mode_size_stub:\n"
    "    cmp eax, 2\n"
    "    jb 1f\n"
    "    cmp eax, 9\n"
    "    ja 1f\n"
    "    mov ecx, dword ptr [_op_resolution_width]\n"
    "    mov dword ptr [edi], ecx\n"
    "    mov ecx, dword ptr [_op_resolution_height]\n"
    "    mov dword ptr [esi], ecx\n"
    "    ret\n"
    "1:  cmp eax, 9\n"                                  /* the replaced instructions */
    "    ja 2f\n"
    "    jmp dword ptr [_op_mode_size_table]\n"
    "2:  jmp dword ptr [_op_mode_size_none]\n"
    ".att_syntax prefix\n");

void op_resolution_install(void)
{
    int width = op_config.width, height = op_config.height;
    if (width <= 0 || height <= 0) {
        DEVMODEA mode = {0};
        mode.dmSize = sizeof mode;
        if (!EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &mode)) {
            op_log("resolution: could not read the desktop's size; left as the game has it");
            return;
        }
        width = mode.dmPelsWidth;
        height = mode.dmPelsHeight;
    }
    op_resolution_width = width;
    op_resolution_height = height;

    static const BYTE mode_size_code[9] = {0x83, 0xF8, 0x09, 0x0F, 0x87, 0xAF, 0x00, 0x00, 0x00};
    static const BYTE from_ini_code[7] = {0x83, 0x08, 0xFF, 0x81, 0xFA, 0x80, 0x02};
    static const BYTE from_ini_index2[7] = {0xC7, 0x00, 0x02, 0x00, 0x00, 0x00, 0xC3}; /* mov [eax],2; ret */

    int ok = op_patch_jump(MODE_SIZE, mode_size_code, sizeof mode_size_code, op_mode_size_stub,
                           "mode size") &&
             op_patch_bytes(MODE_FROM_INI, from_ini_code, from_ini_index2, sizeof from_ini_code,
                            "mode from ini");
    op_log("resolution: %dx%d%s", width, height, ok ? "" : " NOT applied");
}
