#include "../Version.h"

enum { TICK_SLOTS = 4 };

static struct tick_slot {
    char *handler;
    uint32_t period, due;
} slots[TICK_SLOTS];

static struct {
    char *line;
    int local, gosub, for_loop, do_loop;
} saved;

static struct {
    const char *statement;
    uint32_t start, duration;
} paused;

static char return_command[2];

void McpClearTicks(void)
{
    memset(slots, 0, sizeof(slots));
    paused.statement = NULL;
    McpNetClearHandlers();
}

void McpUnwindTick(void)
{
    if (!InterruptReturn) return;
    McpNetUnwindInterrupt();
    while (LocalIndex > saved.local) ClearVars(LocalIndex--);
    gosubindex = saved.gosub;
    forindex = saved.for_loop;
    doindex = saved.do_loop;
    TempMemoryIsChanged = true;
    CurrentLinePtr = saved.line;
    nextstmt = InterruptReturn;
    InterruptReturn = NULL;
}

void cmd_ireturn(void)
{
    checkend(cmdline);
    if (!InterruptReturn) error("Not in interrupt");
    McpUnwindTick();
}

char *McpInterruptHandler(char *name)
{
    if (!isnamestart((unsigned char)*name)) return findline(getint(name, 1, MAXLINENBR), true);
    char *end = name;
    while (isnamechar((unsigned char)*end)) end++;
    checkend(end);
    int subroutine = FindSubFun(name, false);
    if (subroutine < 0) return findlabel(name);

    char *definition = subfun[subroutine] + 1;
    skipspace(definition);
    while (isnamechar((unsigned char)*definition)) definition++;
    skipspace(definition);
    if (*definition == '(') {
        definition++;
        skipspace(definition);
        if (*definition++ != ')') error("Interrupt SUB must take no arguments");
    }
    checkend(definition);
    return subfun[subroutine];
}

void cmd_settick(void)
{
    getargs(&cmdline, 5, ",");
    if (argc != 3 && argc != 5) error("Syntax");
    int milliseconds = getint(argv[0], 0, INT_MAX);
    int index = argc == 5 ? getint(argv[4], 1, TICK_SLOTS) - 1 : 0;
    if (milliseconds == 0) {
        slots[index].handler = NULL;
        return;
    }
    char *handler = McpInterruptHandler(argv[2]);
    uint32_t period = ((uint64_t)milliseconds * MCP_TICKS_PER_SECOND + 999) / 1000;
    slots[index] = (struct tick_slot){handler, period, McpClockTicks() + period};
}

static int dispatch(char *handler, char *resume)
{
    if (*handler == cmdSUB && gosubindex >= MAXGOSUB) error("Too many nested SUBs");
    saved.line = CurrentLinePtr;
    saved.local = LocalIndex++;
    saved.gosub = gosubindex;
    saved.for_loop = forindex;
    saved.do_loop = doindex;
    InterruptReturn = resume;
    if (*handler == cmdSUB) {
        return_command[0] = cmdIRET;
        errorstack[gosubindex] = CurrentLinePtr;
        gosubstack[gosubindex++] = return_command;
        LocalIndex++;
        skipelement(handler);
    }
    nextstmt = handler;
    return true;
}

static int poll_interrupts(char *resume)
{
    if (!CurrentLinePtr || InterruptReturn) return false;
    char *audio_handler = McpAudioTakeCompletion();
    if (audio_handler) return dispatch(audio_handler, resume);
    char *socket_handler = McpNetTakeInterrupt(resume);
    if (socket_handler) return dispatch(socket_handler, resume);
    for (int i = 0; i < TICK_SLOTS; i++) {
        struct tick_slot *tick = &slots[i];
        if (!tick->handler) continue;
        uint32_t now = McpClockTicks();
        if ((int32_t)(now - tick->due) < 0) continue;

        tick->due = now + tick->period - (now - tick->due) % tick->period;
        return dispatch(tick->handler, resume);
    }
    return false;
}

int check_interrupt(void)
{
    McpGraphicsFlush();
    return poll_interrupts(nextstmt);
}

void cmd_pause(void)
{
    /* Only a statement in program memory can be resumed after dispatch.
       A THEN/ELSE command may instead be held in a temporary argument buffer. */
    char *statement = cmdline;
    uintptr_t address = (uintptr_t)statement;
    uintptr_t start = (uintptr_t)ProgMemory;
    if (InterruptReturn || address <= start || address >= start + PROG_FLASH_SIZE) {
        statement = NULL;
    } else {
        while (statement[-1] == ' ') statement--;
        statement--;
    }

    uint32_t start_tick, duration;
    if (statement && statement == paused.statement) {
        start_tick = paused.start;
        duration = paused.duration;
        paused.statement = NULL;
    } else {
        int type = T_NOTYPE;
        void *value = DoExpression(cmdline, &type);
        if (type & T_STR) error("Expected a number");
        if (type == T_INT) {
            MMINT milliseconds = *(MMINT *)value;
            if (milliseconds < 0) error("Invalid delay");
            duration = ((uint64_t)milliseconds * MCP_TICKS_PER_SECOND + 999) / 1000;
        } else {
            MMFLOAT milliseconds = *(MMFLOAT *)value;
            if (!(milliseconds >= 0.0f && milliseconds < 0x1p31f)) error("Invalid delay");
            if (milliseconds < 1.0f) {
                duration = milliseconds > 0.0f;
            } else {
                // A binary32 value of at least 1 ms has at most 23 fractional bits.
                // Keep those bits so small positive remainders still round up a tick.
                uint32_t whole = (uint32_t)milliseconds;
                uint32_t fraction = (uint32_t)((milliseconds - (MMFLOAT)whole) * 0x1p23f);
                uint64_t units = ((uint64_t)whole << 23) | fraction;
                const uint64_t units_per_second = UINT64_C(1000) << 23;
                duration = (units * MCP_TICKS_PER_SECOND + units_per_second - 1) / units_per_second;
            }
        }
        start_tick = McpClockTicks();
    }
    while (McpClockTicks() - start_tick < duration) {
        CheckAbort();
        if (statement && poll_interrupts(statement)) {
            paused.statement = statement;
            paused.start = start_tick;
            paused.duration = duration;
            return;
        }
    }
}
