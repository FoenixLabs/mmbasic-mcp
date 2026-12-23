#include <mcp.h>

#include "../Version.h"
#include "EditorScreen.h"
#include "Serial.h"

enum {
    MCP_READ_BYTE = 0x11,
    MCP_WRITE_BYTE = 0x14,
    MCP_CHANNEL_STATUS = 0x17,
    MCP_CHANNEL_CONTROL = 0x18,
    MCP_JIFFIES = 0x50,
    MCP_TEXT_REGION = 0x6a,
    MCP_SET_CURSOR = 0x6d,
    MCP_TEXT_CURSOR = 0x6e,
    MCP_TEXT_SIZES = 0x72,
    TEXT_SCREEN = 0,
    CONSOLE = 0,
    CONSOLE_READABLE = 0x04,
    CONSOLE_ANSI_ON = 0x01,
    CONSOLE_ECHO_OFF = 0x04
};

const int McpGeneration = MCP_GENERATION;

struct option_s Option = {
    .Tab = 4,
    .Height = 24,
    .Width = 80,
    .ProgFlashSize = PROG_FLASH_SIZE
};
int MMCharPos = 1;
int WatchdogSet, IgnorePIN;
char *InterruptReturn;
char *StartEditPoint;
int StartEditChar;
unsigned char *CFunctionFlash, *CFunctionLibrary;
char **FontTable;

static unsigned char keys[128];
static unsigned int key_head, key_count;
static int last_console_key;
static uint32_t last_tick;
static uint64_t ticks;
static MMUINT timer_offset;
static char command_line[STRINGSIZE];

uint32_t McpClockTicks(void)
{
    return mcp_trap(MCP_JIFFIES, 0, 0, 0);
}

static MMUINT elapsed_milliseconds(void)
{
    uint32_t now = McpClockTicks();
    ticks += now - last_tick;
    last_tick = now;
    return ticks * 1000 / MCP_TICKS_PER_SECOND;
}

static int read_console_key(void)
{
    int status = (int16_t)mcp_trap(MCP_CHANNEL_STATUS, CONSOLE, 0, 0);
    if (status < 0 || !(status & CONSOLE_READABLE)) return -1;
    return (int16_t)mcp_trap(MCP_READ_BYTE, CONSOLE, 0, 0);
}

void CheckAbort(void)
{
    if (McpKeyboardRaw()) {
        int key = McpKeyboardPoll();
        if (key == BREAK_KEY) {
            key_count = 0;
            last_console_key = 0;
            McpFileManagerInterrupt();
            longjmp(mark, 1);
        }
    } else {
        /* Drain available console bytes together so multi-byte ANSI sequences
           (e.g. ESC [ A) stay intact and never lose trailing bytes. */
        for (int n = 0; n < 8; n++) {
            int key = read_console_key();
            if (key < 0) break;
            if (key == BREAK_KEY) {
                key_count = 0;
                last_console_key = 0;
                McpFileManagerInterrupt();
                longjmp(mark, 1);
            }
            if (key > 0 && key_count < sizeof(keys)) {
                keys[(key_head + key_count) % sizeof(keys)] = (unsigned char)key;
                key_count++;
            }
            if (key_count >= sizeof(keys)) break;
        }
    }
    McpSerialPoll();
    McpAudioPoll();
    McpNetPoll();
}

static int take_queued_key(void)
{
    if (!key_count) return -1;
    int key = keys[key_head];
    key_head = (key_head + 1) % sizeof(keys);
    key_count--;
    return key;
}

int MMInkey(void)
{
    CheckAbort();
    return take_queued_key();
}

unsigned int McpQueuedKeys(void)
{
    CheckAbort();
    return key_count;
}

void McpUnreadConsoleKey(unsigned char key)
{
    if (key_count == sizeof(keys)) return;
    key_head = (key_head + sizeof(keys) - 1) % sizeof(keys);
    keys[key_head] = key;
    key_count++;
}

int McpPollEditorKey(void)
{
    if (McpKeyboardRaw()) McpKeyboardSetRaw(false);
    McpAudioPoll();
    return key_count ? take_queued_key() : read_console_key();
}

int MMgetchar(void)
{
    if (McpKeyboardRaw()) error("Select OPTION KEYBOARD CONSOLE for text input");
    for (;;) {
        int key = MMInkey();
        if (key < 0) continue;
        int previous = last_console_key;
        last_console_key = key;
        if (key == '\n' && previous == '\r') continue;
        return key == '\n' ? '\r' : key;
    }
}

char MMputchar(char c)
{
    mcp_trap(MCP_WRITE_BYTE, CONSOLE, (unsigned char)c, 0);
    if (c == '\r' || c == '\n') MMCharPos = 1;
    else if (c == '\b' && MMCharPos > 1) MMCharPos--;
    else if (c >= ' ' && c < 127) MMCharPos++;
    return c;
}

static void set_console_colours(int foreground, int background)
{
    char sgr[10];
    if (foreground >= 0) {
        int code = foreground < 8 ? 30 + foreground : 90 + (foreground - 8);
        snprintf(sgr, sizeof(sgr), "\033[%dm", code);
        MMPrintString(sgr);
    }
    if (background >= 0) {
        int code = background < 8 ? 40 + background : 100 + (background - 8);
        snprintf(sgr, sizeof(sgr), "\033[%dm", code);
        MMPrintString(sgr);
    }
}

void cmd_colour(void)
{
    getargs(&cmdline, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");
    int foreground = getint(argv[0], 0, 15);
    int background = argc == 3 ? getint(argv[2], 0, 15) : -1;
    mcp_trap(MCP_CHANNEL_CONTROL, CONSOLE, CONSOLE_ANSI_ON, 0);
    set_console_colours(foreground, background);
}

void cmd_cls(void)
{
    if (McpGraphicsClear(cmdline)) return;
    int background = -1;
    if (*cmdline && *cmdline != '\'') background = getint(cmdline, 0, 15);
    mcp_trap(MCP_CHANNEL_CONTROL, CONSOLE, CONSOLE_ANSI_ON, 0);
    set_console_colours(-1, background);

    /* Let MCP fill the console with its current attributes and home its cursor. */
    MMPrintString("\033[2J\033[H");
    MMCharPos = 1;
}

void cmd_quit(void)
{
    checkend(cmdline);
    McpGraphicsStop();
    McpAudioStop();
    CloseAllFiles();
    McpRestoreConsoleFont();
    exit(EXIT_SUCCESS);
}

void cmd_timer(void)
{
    if (*cmdline != tokenEQUAL) error("Syntax");
    int value = getint(cmdline + 1, INT_MIN, INT_MAX);
    timer_offset = (MMUINT)value - elapsed_milliseconds();
}

void fun_timer(void)
{
    iret = (MMINT)(elapsed_milliseconds() + timer_offset);
    targ = T_INT;
}

void fun_device(void)
{
    sret = GetTempStrMemory();
    strcpy(sret, MCP_PORT);
    CtoM(sret);
    targ = T_STR;
}

void fun_cmdline(void)
{
    sret = GetTempStrMemory();
    Mstrcpy(sret, command_line);
    targ = T_STR;
}

void McpSetCommandLine(char *arguments)
{
    Mstrcpy(command_line, arguments);
}

struct text_pair { int16_t x, y; };

void cmd_cursor(void)
{
    getargs(&cmdline, 3, ",");
    if (argc != 3) error("Syntax");
    long long x = getinteger(argv[0]);
    long long y = getinteger(argv[2]);
    struct { struct text_pair origin, size; } region = {0};
    if ((int16_t)mcp_trap(MCP_TEXT_REGION, TEXT_SCREEN, (uintptr_t)&region, 0) < 0)
        error("Cannot read MCP console region");
    if (x < 0 || y < 0 || x >= region.size.x || y >= region.size.y) return;
    if ((int16_t)mcp_trap(MCP_SET_CURSOR, TEXT_SCREEN, (uint32_t)x, (uint32_t)y) < 0)
        error("Cannot position MCP cursor");
    MMCharPos = (int)x + 1;
}

static struct text_pair pixel_size(void)
{
    struct text_pair cells = {0}, pixels = {0};
    if ((int16_t)mcp_trap(MCP_TEXT_SIZES, TEXT_SCREEN, (uintptr_t)&cells, (uintptr_t)&pixels) < 0)
        error("Cannot read MCP display size");
    return pixels;
}

static struct text_pair cursor_position(void)
{
    struct text_pair position = {0};
    if ((int16_t)mcp_trap(MCP_TEXT_CURSOR, TEXT_SCREEN, (uintptr_t)&position, 0) < 0)
        error("Cannot read MCP cursor position");
    return position;
}

void fun_hres(void) { int w, h; iret = McpGraphicsSize(&w, &h) ? w : pixel_size().x; targ = T_INT; }
void fun_vres(void) { int w, h; iret = McpGraphicsSize(&w, &h) ? h : pixel_size().y; targ = T_INT; }
void fun_hpos(void) { iret = cursor_position().x * MCP_GLYPH_WIDTH; targ = T_INT; }
void fun_vpos(void) { iret = cursor_position().y * MCP_GLYPH_HEIGHT; targ = T_INT; }
void fun_fontwidth(void) { iret = MCP_GLYPH_WIDTH; targ = T_INT; }
void fun_fontheight(void) { iret = MCP_GLYPH_HEIGHT; targ = T_INT; }

int main(int argc, char **argv)
{
    McpInitFloatMath(MCP_GENERATION);
    McpSerialInit(MCP_GENERATION);
    mcp_trap(MCP_CHANNEL_CONTROL, CONSOLE, CONSOLE_ECHO_OFF, 0);
    last_tick = McpClockTicks();
    MMPrintString(MES_SIGNON);
    MMPrintString(MCP_PORT "\r\n");
    MMPrintString(COPYRIGHT
                  "Copyright 2026-2027 Jesus Garcia\r\n");

    if (setjmp(mark)) {
        McpResetErrorTarget();
        McpGraphicsStop();
        McpAudioStop();
        McpNetCloseAll();
        McpCloseProgramFile();
        McpDiscardChainRecordTypes();
        McpCancelCopy();
        McpUnwindTick();
        uintptr_t next = (uintptr_t)nextstmt;
        uintptr_t start = (uintptr_t)ProgMemory;
        ContinuePoint = next >= start && next < start + PROG_FLASH_SIZE
                      ? nextstmt : NULL;
    } else {
        m_alloc(M_VAR, 0);
        cmdCFUN = cmdCSUB = 0xff;
        InitBasic();
        cmdIRET = GetCommandValue("IReturn");
        size_t length = 0;
        for (int i = 1; i < argc; i++) {
            if (i > 1 && length < MAXSTRLEN) command_line[++length] = ' ';
            size_t count = strnlen(argv[i], MAXSTRLEN - length);
            memcpy(command_line + length + 1, argv[i], count);
            length += count;
        }
        command_line[0] = length;
        if (argc >= 2) {
            McpLoadProgram(argv[1]);
            PrepareProgram(true);
            ExecuteProgram((char *)ProgMemory);
            McpGraphicsEndProgram();
            McpAudioEndProgram();
            McpNetEndProgram();
        }
    }

    for (;;) {
        if (McpKeyboardRaw()) McpKeyboardSetRaw(false);
        LocalIndex = 0;
        ClearTempMemory();
        CurrentLinePtr = NULL;
        nextstmt = NULL;
        if (McpResumeFileManager()) {
            ExecuteProgram(nextstmt);
            McpGraphicsEndProgram();
            McpAudioEndProgram();
            McpNetEndProgram();
            continue;
        }
        if (MMCharPos > 1) MMPrintString("\r\n");
        MMPrintString("> ");
        MMgetline(0, inpbuf);
        if (*inpbuf) {
            tokenise(true);
            ExecuteProgram(tknbuf);
            McpGraphicsEndProgram();
            McpAudioEndProgram();
            McpNetEndProgram();
        }
    }
}

/* Language and listing options shared with this version of desktop MMBasic. */
void cmd_option(void)
{
    char *value;
    if ((value = checkstring(cmdline, "KEYBOARD"))) {
        char *tail;
        if ((tail = checkstring(value, "RAW"))) {
            checkend(tail);
            if (!CurrentLinePtr) error("OPTION KEYBOARD RAW requires a program");
            McpKeyboardSetRaw(true);
            key_count = 0;
        } else if ((tail = checkstring(value, "CONSOLE"))) {
            checkend(tail);
            McpKeyboardSetRaw(false);
        } else error("Expected RAW or CONSOLE");
        return;
    }
    if ((value = checkstring(cmdline, "BASE"))) {
        int base = getint(value, 0, 1);
        if (DimUsed && base != OptionBase) error("Must be before DIM or LOCAL");
        OptionBase = base;
        return;
    }
    if ((value = checkstring(cmdline, "EXPLICIT"))) {
        checkend(value);
        OptionExplicit = true;
        return;
    }
    if ((value = checkstring(cmdline, "DEFAULT"))) {
        char *tail;
        if ((tail = checkstring(value, "INTEGER"))) DefaultType = T_INT;
        else if ((tail = checkstring(value, "FLOAT"))) DefaultType = T_NBR;
        else if ((tail = checkstring(value, "STRING"))) DefaultType = T_STR;
        else if ((tail = checkstring(value, "NONE"))) DefaultType = T_NOTYPE;
        else error("Invalid option");
        checkend(tail);
        return;
    }
    if ((value = checkstring(cmdline, "CASE"))) {
        char *tail;
        if ((tail = checkstring(value, "LOWER"))) Option.Listcase = CONFIG_LOWER;
        else if ((tail = checkstring(value, "UPPER"))) Option.Listcase = CONFIG_UPPER;
        else if ((tail = checkstring(value, "TITLE"))) Option.Listcase = CONFIG_TITLE;
        else error("Invalid option");
        checkend(tail);
        return;
    }
    if ((value = checkstring(cmdline, "TAB"))) {
        int tab = getint(value, 2, 8);
        if (tab != 2 && tab != 4 && tab != 8) error("Invalid tab width");
        Option.Tab = tab;
        return;
    }
    error("Invalid option");
}
