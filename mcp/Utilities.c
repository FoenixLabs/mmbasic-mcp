#include "../Version.h"
#include "../MMBasic/Bytecode.h"

void cmd_inc(void)
{
    getargs(&cmdline, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");
    char *amount = argc == 3 ? argv[2] : NULL;
    void *data;
#if defined(MCP_BYTECODE)
    char *end;
    data = McpBytecodeTarget(cmdline, amount ? ',' : 0, &end);
    if (data) {
        // Numeric bytecode is keyed to the program bytes, not the argument copy.
        if (amount) amount = end + 1;
    } else
#endif
    {
        checkend(skipvar(argv[0], false));
        data = findvar(argv[0], V_FIND);
    }
    int type = FoundType;
    if (type & T_CONST) error("Cannot change a constant");

    if (type & T_STR) {
        if (argc != 3) error("Expected a string to append");
        unsigned int capacity = FoundSize;
        const unsigned char *suffix = (const unsigned char *)getstring(argv[2]);
        unsigned char *value = data;
        unsigned int length = value[0], added = suffix[0];
        if (length + added > capacity) error("String too long");
        memmove(value + length + 1, suffix + 1, added);
        value[0] = length + added;
    } else if (type & T_INT) {
        MMINT increment = amount ? getinteger(amount) : 1;
        MMINT result;
        if (__builtin_add_overflow(*(MMINT *)data, increment, &result))
            error("Integer overflow");
        *(MMINT *)data = result;
    } else {
        MMFLOAT increment = amount ? getnumber(amount) : 1;
        *(MMFLOAT *)data += increment;
    }
}

void fun_atan2(void)
{
    getargs(&ep, 3, ",");
    if (argc != 3) error("Syntax");
    MMFLOAT y = getnumber(argv[0]);
    MMFLOAT x = getnumber(argv[2]);
    fret = atan2f(y, x);
    targ = T_NBR;
}

void fun_choice(void)
{
    getargs(&ep, 5, ",");
    if (argc != 5 || !*argv[2] || !*argv[4]) error("Syntax");

    char *branch = getnumber(argv[0]) != 0 ? argv[2] : argv[4];
    MMINT integer;
    MMFLOAT number;
    char *string;
    int type = T_NOTYPE;
    checkend(evaluate(branch, &number, &integer, &string, &type, false));
    if (type & T_STR) {
        sret = GetTempStrMemory();
        Mstrcpy(sret, string);
    } else if (type & T_INT) {
        iret = integer;
    } else {
        fret = number;
    }
    targ = TypeMask(type);
}

static const unsigned char *field_end(const unsigned char *start, const unsigned char *end,
                                      const unsigned char *delimiters, const unsigned char *quotes)
{
    int quote = -1;
    while (start < end) {
        int byte = *start;
        if (quote < 0) {
            if (memchr(delimiters + 1, byte, delimiters[0])) break;
            if (memchr(quotes + 1, byte, quotes[0])) quote = byte;
        } else if (byte == quote) {
            quote = -1;
        }
        start++;
    }
    return start;
}

void fun_field(void)
{
    getargs(&ep, 7, ",");
    if (argc != 3 && argc != 5 && argc != 7) error("Syntax");
    const unsigned char *text = (const unsigned char *)getstring(argv[0]);
    int field = getint(argv[2], 1, MAXSTRLEN);
    const unsigned char *delimiters = (const unsigned char *)"\1,";
    const unsigned char *quotes = (const unsigned char *)"\0";
    if (argc >= 5 && *argv[4]) delimiters = (const unsigned char *)getstring(argv[4]);
    if (argc == 7) quotes = (const unsigned char *)getstring(argv[6]);

    const unsigned char *start = text + 1, *end = start + text[0];
    while (--field && start < end) {
        start = field_end(start, end, delimiters, quotes);
        if (start < end) start++;
    }
    const unsigned char *stop = field_end(start, end, delimiters, quotes);
    while (start < stop && *start == ' ') start++;
    while (stop > start && stop[-1] == ' ') stop--;
    char *result = GetTempStrMemory();
    result[0] = stop - start;
    memcpy(result + 1, start, stop - start);
    sret = result;
    targ = T_STR;
}

void fun_format(void)
{
    getargs(&ep, 3, ",");
    if (argc != 1 && argc != 3) error("Syntax");
    int type = T_NOTYPE;
    void *value = DoExpression(argv[0], &type);
    if (type & T_STR) error("Expected a number");
    MMINT integer = type == T_INT ? *(MMINT *)value : 0;
    MMFLOAT real = type == T_NBR ? *(MMFLOAT *)value : 0.0f;
    char format_text[STRINGSIZE];
    const char *format = "%g";
    if (argc == 3) {
        const char *text = getstring(argv[2]);
        unsigned int length = (unsigned char)text[0];
        if (memchr(text + 1, 0, length)) error("Invalid format specification");
        memcpy(format_text, text + 1, length);
        format_text[length] = 0;
        format = format_text;
    }
    char *result = GetTempStrMemory();
    McpFormatNumber(result, format, integer, real, type == T_INT);
    sret = CtoM(result);
    targ = T_STR;
}

void fun_info(void)
{
    static const struct {
        const char *name;
        void (*read)(void);
    } keys[] = {
        {"DEVICE", fun_device}, {"VERSION", fun_version}, {"DIRECTORY", fun_cwd},
        {"ERRNO", fun_errno}, {"ERRMSG", fun_errmsg}, {"FONTWIDTH", fun_fontwidth},
        {"FONTHEIGHT", fun_fontheight}, {"HPOS", fun_hpos}, {"VPOS", fun_vpos},
        {"HRES", fun_hres}, {"VRES", fun_vres},
        {"SOUND", fun_audio_sound}, {"TRACK", fun_audio_track},
        {"SPRITE OVERFLOW", fun_gfxoverflow}, {"GRAPHICS DMA", fun_gfxaccel},
        {"MAX PAGES", fun_gfxmaxpages}
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        char *tail = checkstring(ep, (char *)keys[i].name);
        if (!tail) continue;
        checkend(tail);
        keys[i].read();
        if (keys[i].read == fun_cwd && sret[0] && sret[(unsigned char)sret[0]] != '/') {
            unsigned int length = (unsigned char)sret[0];
            if (length == MAXSTRLEN) error("Current directory name is too long");
            sret[length + 1] = '/';
            sret[0] = length + 1;
        }
        return;
    }
    char *path;
    if ((path = checkstring(ep, "SAMPLE PLAYING"))) {
        fun_sample_playing(path);
        return;
    } else if ((path = checkstring(ep, "FILESIZE"))) {
        long long size = McpFileSize(getCstring(path));
        if (size > INT32_MAX) error("File size exceeds INTEGER range");
        iret = size;
    } else if ((path = checkstring(ep, "EXISTS FILE"))) {
        iret = McpFileSize(getCstring(path)) >= 0;
    } else if ((path = checkstring(ep, "EXISTS DIR"))) {
        iret = McpFileSize(getCstring(path)) == -2;
    } else {
        error("Unsupported MM.INFO key");
    }
    targ = T_INT;
}
