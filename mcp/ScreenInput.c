#include <stdbool.h>

#include "../Version.h"
#include "ScreenInput.h"

static int console_key(void)
{
    int key;
    do key = McpPollEditorKey(); while (key < 0);
    return key;
}

static int escape_byte(void)
{
    uint32_t start = McpClockTicks();
    int key;
    do key = McpPollEditorKey(); while (key < 0 && McpClockTicks() - start < 3);
    return key;
}

static int tilde_key(unsigned number, unsigned modifier)
{
    /* Gen2's keyboard uses modifier;key (2 = Shift, 4 = Ctrl).
       Gen1 and serial terminals send key;modifier. */
    if (number == 2 && (modifier == 3 || (modifier >= 13 && modifier <= 15))) {
        number = modifier;
        modifier = 2;
    } else if (number == 4 && (modifier == 1 || modifier == 4)) {
        number = modifier;
        modifier = 5;
    }
    switch (number) {
    case 1: case 7: return modifier == 5 ? KEY_FIRST : KEY_HOME;
    case 2: return KEY_INSERT;
    case 3: return modifier == 2 ? KEY_UNINDENT : KEY_DELETE;
    case 4: case 8: return modifier == 5 ? KEY_LAST : KEY_END;
    case 5: return KEY_PAGE_UP;
    case 6: return KEY_PAGE_DOWN;
    case 11: return KEY_F1;
    case 12: return KEY_F2;
    case 13: return modifier == 2 ? KEY_F6 : KEY_F3;
    case 14: return modifier == 2 ? KEY_F7 : KEY_F4;
    case 15: return modifier == 2 ? KEY_F8 : KEY_F5;
    case 17: return KEY_F6;
    case 18: return KEY_F7;
    case 19: return KEY_F8;
    case 20: return KEY_F9;
    case 21: return KEY_F10;
    case 23: return KEY_F11;
    case 24: return KEY_F12;
    case 200: return KEY_SERIAL_PASTE;
    default: return 0;
    }
}

/* MCP presents translated keys as console bytes. Accept the SS3 and CSI
   spellings used by the local console and serial terminals. */
int McpReadScreenKey(struct mcp_key_reader *reader)
{
    int key = reader->pending < 0 ? console_key() : reader->pending;
    reader->pending = -1;
    if (key == '\n' && reader->previous == '\r') key = console_key();
    reader->previous = key;
    if (key != KEY_ESCAPE) return key;

    key = escape_byte();
    if (key != '[' && key != 'O') {
        if (key != KEY_ESCAPE) reader->pending = key;
        return KEY_ESCAPE;
    }

    bool ss3 = key == 'O';
    unsigned number = 0, modifier = 0;
    bool modified = false;
    for (int i = 0; i < 12; i++) {
        key = escape_byte();
        if (key < 0) return 0;
        if (isdigit(key)) {
            unsigned *parameter = modified ? &modifier : &number;
            *parameter = *parameter * 10 + (key - '0');
            continue;
        }
        if (key == ';' && !modified) {
            modified = true;
            continue;
        }
        int shift = modifier == 2 || (!modifier && number == 2) ? KEY_SHIFT : 0;
        switch (key) {
        case 'A': return KEY_UP | shift;
        case 'B': return KEY_DOWN | shift;
        case 'C': return KEY_RIGHT | shift;
        case 'D': return KEY_LEFT | shift;
        case 'H': return modifier == 5 ? KEY_FIRST : KEY_HOME;
        case 'F': return modifier == 5 ? KEY_LAST : KEY_END;
        case 'P': return ss3 || modified ? KEY_F1 : 0;
        case 'Q': return ss3 || modified ? KEY_F2 : 0;
        case 'R': return modifier == 2 ? KEY_F6 : ss3 ? KEY_F3 : 0;
        case 'S': return modifier == 2 ? KEY_F7 : ss3 ? KEY_F4 : 0;
        case 'Z': return KEY_BACKTAB;
        case '~': return tilde_key(number, modifier);
        default: return 0;
        }
    }
    return 0;
}

