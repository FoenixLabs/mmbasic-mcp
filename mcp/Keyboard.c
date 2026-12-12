/* Held-key input using Foenix/MCP's normalized make and break codes. */
#include <mcp.h>

#include "../Version.h"

enum { MCP_KBD_SCANCODE = 0x53, KEY_SLOTS = 6, SCAN_BREAK = 0x80 };

static bool raw_keyboard;
static bool held[128];
static unsigned char locks;

static const unsigned char key_code[128] = {
    [0x01] = 27, [0x02] = '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', 8, 9,
    [0x10] = 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', 13,
    [0x1e] = 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    [0x2b] = '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
    [0x37] = '*', [0x39] = ' ',
    [0x3b] = 145, 146, 147, 148, 149, 150, 151, 152, 153, 154,
    [0x47] = '7', '8', '9', '-', '4', '5', '6', '+', '1', '2', '3', '0', '.',
    [0x57] = 155, 156,
    [0x62] = 132, 134, 136, 127, 135, 137,
    [0x68] = 128, 130, 129, 131, '/', 13
};

static const unsigned char modifier_keys[] = {0x38, 0x1d, 0x5b, 0x2a, 0x5c, 0x5e, 0x5d, 0x36};

bool McpKeyboardRaw(void) { return raw_keyboard; }

void McpKeyboardSetRaw(bool enable)
{
    if (raw_keyboard == enable) return;
    memset(held, 0, sizeof held);
    locks = 0;
    raw_keyboard = enable;
}

int McpKeyboardPoll(void)
{
    for (unsigned remaining = 32; remaining; remaining--) {
        uint32_t event = mcp_trap(MCP_KBD_SCANCODE, 0, 0, 0);
        if (!event) break;
        if (event >= UINT16_MAX) error("MCP keyboard scan codes unavailable");
        unsigned scan = event & 0x7f;
        held[scan] = !(event & SCAN_BREAK);
        unsigned status = event >> 8;
        locks = ((status & 4) >> 2) | (status & 2) | ((status & 1) << 2);
        if (scan == 0x2e && held[scan] && (held[0x1d] || held[0x5e])) return BREAK_KEY;
    }
    return -1;
}

int32_t McpKeydownSlot(int slot)
{
    if (slot < 0 || slot > 8) error("% is invalid (valid is % to %)", slot, 0, 8);
    if (!raw_keyboard) error("Select OPTION KEYBOARD RAW for KEYDOWN");
    CheckAbort();
    if (slot == 8) return locks;
    if (slot == 7) {
        MMINT mask = 0;
        for (unsigned n = 0; n < sizeof modifier_keys; n++)
            if (held[modifier_keys[n]]) mask |= 1 << n;
        return mask;
    }

    int count = 0;
    for (unsigned scan = 1; scan < sizeof key_code && count < KEY_SLOTS; scan++) {
        if (!held[scan] || !key_code[scan]) continue;
        if (++count == slot) return key_code[scan];
    }
    return slot ? 0 : count;
}

void fun_keydown(void)
{
    int slot = getint(ep, 0, 8);
    iret = McpKeydownSlot(slot);
    targ = T_INT;
}
