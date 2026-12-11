#ifndef MCP_SCREEN_INPUT_H
#define MCP_SCREEN_INPUT_H

enum {
    KEY_ESCAPE = 27,
    KEY_LEFT = 256, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_HOME, KEY_END,
    KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_DELETE,
    KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8,
    KEY_F9, KEY_F10, KEY_F11, KEY_F12,
    KEY_INSERT, KEY_BACKTAB, KEY_UNINDENT, KEY_FIRST, KEY_LAST, KEY_SERIAL_PASTE,
    KEY_SHIFT = 0x400
};

struct mcp_key_reader { int pending, previous; };

int McpReadScreenKey(struct mcp_key_reader *reader);

#endif
