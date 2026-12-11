#include "../Version.h"
#include "EditorScreen.h"

#define VICKY_MASTER (*(volatile uint32_t *)0xFEC80000u)
#define VICKY_BORDER (*(volatile uint32_t *)0xFEC80004u)
#define VICKY_CURSOR_CONTROL (*(volatile uint32_t *)0xFEC80010u)
#define VICKY_CURSOR_POSITION (*(volatile uint32_t *)0xFEC80014u)
#define VICKY_CHARACTERS ((volatile uint8_t *)0xFECA0000u)
#define VICKY_COLOURS ((volatile uint8_t *)0xFECA8000u)

enum {
    TEXT_ENABLED = 1u << 0,
    GRAPHICS_ENABLED = 1u << 2,
    MODE_1024 = 1u << 8,
    TEXT_DOUBLE = 1u << 10,
    SYNC_DISABLED = 1u << 12,
    MEMTEXT_ENABLED = 1u << 14,
    TOSGRAPH_ENABLED = 1u << 20,
    BORDER_ENABLED = 1u << 0,
    BORDER_SCROLL_MASK = 7u << 4,
    CURSOR_ENABLED = 1u << 0,
    CURSOR_BLINK_30 = 1u << 1,
    CURSOR_RATE_MASK = 3u << 1,
    CURSOR_GLYPH_MASK = 0xffu << 16
};

struct screen_cell { uint8_t character, colour; };
static struct screen_cell saved[EDITOR_SCREEN_ROWS][EDITOR_SCREEN_COLUMNS];
static struct screen_cell shown[EDITOR_SCREEN_ROWS][EDITOR_SCREEN_COLUMNS];
static struct editor_screen_size bounds;
static uint32_t saved_cursor_control, saved_cursor_position;

struct editor_screen_size McpEditorScreenSize(void)
{
    /* K25 VICKY III channel B and A2560Me VICKY II share this layout. */
    uint32_t mode = VICKY_MASTER;
    uint32_t border = VICKY_BORDER;
    const uint32_t other_modes = GRAPHICS_ENABLED | TEXT_DOUBLE |
                                 SYNC_DISABLED | MEMTEXT_ENABLED | TOSGRAPH_ENABLED;
    if (!(mode & TEXT_ENABLED) || (mode & other_modes) ||
        (border & BORDER_SCROLL_MASK))
        error("Requires MCP block text screen");

    int x_border = border & BORDER_ENABLED ? (border >> 8) & 63 : 0;
    int y_border = border & BORDER_ENABLED ? (border >> 16) & 63 : 0;
    int height = mode & MODE_1024 ? 1024 : 960;
    return (struct editor_screen_size){(1280 - 2 * x_border) / MCP_GLYPH_WIDTH,
                                       (height - 2 * y_border) / MCP_GLYPH_HEIGHT};
}

void McpEditorScreenOpen(struct editor_screen_size size)
{
    bounds = size;
    saved_cursor_control = VICKY_CURSOR_CONTROL;
    saved_cursor_position = VICKY_CURSOR_POSITION;
    VICKY_CURSOR_CONTROL = saved_cursor_control & ~CURSOR_ENABLED;
    for (int y = 0; y < bounds.rows; y++) {
        for (int x = 0; x < bounds.columns; x++) {
            int offset = y * EDITOR_SCREEN_COLUMNS + x;
            saved[y][x].character = VICKY_CHARACTERS[offset];
            saved[y][x].colour = VICKY_COLOURS[offset];
            shown[y][x] = saved[y][x];
        }
    }
}

void McpEditorScreenRow(int row, const char *text, const uint8_t *colours)
{
    int start = row * EDITOR_SCREEN_COLUMNS;
    for (int x = 0; x < bounds.columns; x++) {
        /* The character and colour planes accept byte writes only. */
        if (shown[row][x].character != (uint8_t)text[x]) {
            VICKY_CHARACTERS[start + x] = text[x];
            shown[row][x].character = text[x];
        }
        if (shown[row][x].colour != colours[x]) {
            VICKY_COLOURS[start + x] = colours[x];
            shown[row][x].colour = colours[x];
        }
    }
}

void McpEditorScreenCursor(int x, int y)
{
    VICKY_CURSOR_POSITION = ((uint32_t)y << 16) | (uint32_t)x;
    VICKY_CURSOR_CONTROL = (saved_cursor_control & ~(CURSOR_GLYPH_MASK | CURSOR_RATE_MASK)) |
                           ((uint32_t)'_' << 16) | CURSOR_BLINK_30 | CURSOR_ENABLED;
}

void McpEditorScreenHideCursor(void)
{
    VICKY_CURSOR_CONTROL = saved_cursor_control & ~CURSOR_ENABLED;
}

void McpEditorScreenClose(void)
{
    VICKY_CURSOR_CONTROL = saved_cursor_control & ~CURSOR_ENABLED;
    for (int y = 0; y < bounds.rows; y++) {
        char characters[EDITOR_SCREEN_COLUMNS];
        uint8_t colours[EDITOR_SCREEN_COLUMNS];
        for (int x = 0; x < bounds.columns; x++) {
            characters[x] = saved[y][x].character;
            colours[x] = saved[y][x].colour;
        }
        McpEditorScreenRow(y, characters, colours);
    }
    VICKY_CURSOR_POSITION = saved_cursor_position;
    VICKY_CURSOR_CONTROL = saved_cursor_control;
}
