#include <mcp.h>

#include "../Version.h"
#include "EditorScreen.h"

enum {
    MCP_RESET_TEXT_SCREEN = 0x60,
    MCP_SET_TEXT_COLOUR = 0x6b,
    MCP_GET_TEXT_COLOUR = 0x6c,
    SCREEN = 0,
    DEFAULT_FONT = 1,
    MAX_FONT = 16,
    GLYPH_WIDTH = MCP_GLYPH_WIDTH,
    GLYPH_HEIGHT = MCP_GLYPH_HEIGHT,
    GLYPH_COUNT = 256
};

#define VICKY_FONT ((volatile uint8_t *)0xFEC88000u)

struct font_data {
    unsigned int first, count;
    uint8_t bitmap[GLYPH_COUNT * GLYPH_HEIGHT];
};

static struct font_data font;
static int custom_font;

static int definition_number(char *p)
{
    skipspace(p);
    if (*p == '#') p++;
    skipspace(p);
    if (!isdigit((unsigned char)*p)) error("Expected a font number");
    char *end;
    long number = strtol(p, &end, 10);
    checkend(end);
    if (number <= DEFAULT_FONT || number > MAX_FONT) error("Invalid custom font number");
    return (int)number;
}

static uint32_t font_word(char **text)
{
    char *p = *text;
    uint32_t value = 0;
    for (int i = 0; i < 8; i++, p++) {
        int c = toupper((unsigned char)*p);
        if (!isxdigit(c)) error("Invalid font hex word");
        value = (value << 4) | (unsigned int)(c <= '9' ? c - '0' : c - 'A' + 10);
    }
    if (*p && *p != '\'' && *p != ' ') error("Invalid font hex word");
    skipspace(p);
    *text = p;
    return value;
}

/* MMBasic font words pack the first byte in the least significant octet.
   Decode them explicitly because the Foenix CPUs are big-endian. */
static char *read_definition(char *p)
{
    int end = GetCommandValue("End DefineFont");
    size_t bytes = 0;
    int got_header = false;
    skipelement(p);
    while (*++p == T_NEWLINE) {
        p++;
        if (*p == T_LINENBR) p += 3;
        skipspace(p);
        if ((unsigned char)*p == end) {
            checkend(++p);
            if (!got_header || bytes != font.count * GLYPH_HEIGHT)
                error("Incorrect font data length");
            skipelement(p);
            return p;
        }

        while (*p && *p != '\'') {
            uint32_t word = font_word(&p);
            if (!got_header) {
                if ((word & 0xff) != GLYPH_WIDTH || ((word >> 8) & 0xff) != GLYPH_HEIGHT)
                    error("MCP text fonts must be 8x16");
                font.first = (word >> 16) & 0xff;
                font.count = word >> 24;
                if (!font.count || font.first + font.count > GLYPH_COUNT)
                    error("Invalid font character range");
                got_header = true;
            } else {
                if (bytes + 4 > font.count * GLYPH_HEIGHT) error("Too much font data");
                for (int i = 0; i < 4; i++, word >>= 8) font.bitmap[bytes++] = word & 0xff;
            }
        }
        skipelement(p);
    }
    error("Missing END DEFINEFONT");
    return NULL;
}

void cmd_end_definefont(void)
{
    error("END DEFINEFONT without DEFINEFONT");
}

void cmd_definefont(void)
{
    if (!CurrentLinePtr) error("DEFINEFONT requires a program block");
    definition_number(cmdline);
    nextstmt = read_definition(nextstmt);
}

void McpRestoreConsoleFont(void)
{
    if (!custom_font) return;

    /* Gen1's font RAM is write-only. Let MCP restore its own built-in glyphs. */
    uint8_t foreground = 15, background = 8;
    mcp_trap(MCP_GET_TEXT_COLOUR, SCREEN, (uintptr_t)&foreground, (uintptr_t)&background);
    if ((int16_t)mcp_trap(MCP_RESET_TEXT_SCREEN, SCREEN, 0, 0) < 0)
        error("Cannot restore MCP console font");
    mcp_trap(MCP_SET_TEXT_COLOUR, SCREEN, foreground, background);
    MMCharPos = 1;
    custom_font = false;
}

void cmd_font(void)
{
    getargs(&cmdline, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");
    char *argument = argv[0];
    if (*argument == '#') argument++;
    int number = getint(argument, DEFAULT_FONT, MAX_FONT);
    if (argc == 3 && getinteger(argv[2]) != 1) error("MCP text fonts have scale 1");
    if (number == DEFAULT_FONT) {
        McpRestoreConsoleFont();
        return;
    }

    /* Check the screen before touching its font plane. */
    McpEditorScreenSize();
    int definition = GetCommandValue("DefineFont");
    char *p = (char *)ProgMemory;
    for (;;) {
        p = GetNextCommand(p, NULL, NULL);
        if (!*p) {
            error("Font #% is not defined", number);
            return;
        }
        if ((unsigned char)*p == definition && definition_number(p + 1) == number) break;
        skipelement(p);
    }

    read_definition(p + 1);
    McpRestoreConsoleFont();
    for (size_t i = 0; i < font.count * GLYPH_HEIGHT; i++)
        VICKY_FONT[font.first * GLYPH_HEIGHT + i] = font.bitmap[i];
    custom_font = true;
}
