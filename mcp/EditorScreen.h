#ifndef MCP_EDITOR_SCREEN_H
#define MCP_EDITOR_SCREEN_H

#include <stdint.h>

enum {
    MCP_GLYPH_WIDTH = 8,
    MCP_GLYPH_HEIGHT = 16,
    EDITOR_SCREEN_COLUMNS = 160,
    EDITOR_SCREEN_ROWS = 64
};

struct editor_screen_size {
    int columns, rows;
};

struct editor_screen_size McpEditorScreenSize(void);
void McpEditorScreenOpen(struct editor_screen_size size);
void McpEditorScreenClose(void);
void McpEditorScreenHideCursor(void);
void McpEditorScreenRow(int row, const char *text, const uint8_t *colours);
void McpEditorScreenCursor(int x, int y);

#endif
