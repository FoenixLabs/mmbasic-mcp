#include "../Version.h"

struct long_string {
    MMINT *length;
    unsigned char *data;
    int capacity;
};

static struct long_string long_string(char *expression, int writable)
{
    int elements;
    MMINT *array = McpWholeArray(expression, T_INT, writable, &elements);
    return (struct long_string){array, (unsigned char *)(array + 1),
                                (elements - 1) * sizeof(*array)};
}

static int length_of(struct long_string value)
{
    MMINT length = *value.length;
    if (length < 0 || length > value.capacity) error("Invalid long string length");
    return length;
}

static int smaller(int a, int b)
{
    return a < b ? a : b;
}

static void require_capacity(struct long_string value, int length)
{
    if (length > value.capacity) error("Long string array too small");
}

static void store(struct long_string value, int offset, const void *source, int length)
{
    require_capacity(value, offset + length);
    memmove(value.data + offset, source, length);
    *value.length = offset + length;
}

static void print_long_string(char *p)
{
    getargs(&p, 5, ",;");
    int newline = !(argc && !(argc & 1) && *argv[argc - 1] == ';');
    if (!newline) argc--;

    int number = 0;
    if (argc == 3 && *argv[1] == ',') number = McpFileNumber(argv[0]);
    else if (argc != 1) error("Syntax");
    struct long_string value = long_string(argv[argc - 1], false);
    McpWriteBytes(number, value.data, length_of(value));
    if (newline) McpWriteBytes(number, (const unsigned char *)"\r\n", 2);
}

enum operation {
    APPEND, CLEAR, COPY, CONCAT, LCASE, LEFT, LOAD, MID, REPLACE, RESIZE,
    RIGHT, SETBYTE, TRIM, UCASE, BASE64_ENCODE, BASE64_DECODE
};

static const char base64_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int base64_value(unsigned char byte)
{
    if (byte >= 'A' && byte <= 'Z') return byte - 'A';
    if (byte >= 'a' && byte <= 'z') return byte - 'a' + 26;
    if (byte >= '0' && byte <= '9') return byte - '0' + 52;
    if (byte == '+') return 62;
    if (byte == '/') return 63;
    return -1;
}

static void encode_base64(struct long_string source, struct long_string dest)
{
    int length = length_of(source);
    int groups = (length + 2) / 3;
    require_capacity(dest, groups * 4);
    // Encode from the end so source and destination can be the same array.
    for (int group = groups - 1; group >= 0; group--) {
        int i = group * 3, j = group * 4;
        int bytes = smaller(3, length - i);
        unsigned int value = (unsigned int)source.data[i] << 16;
        if (bytes >= 2) value |= (unsigned int)source.data[i + 1] << 8;
        if (bytes == 3) value |= source.data[i + 2];
        dest.data[j] = base64_alphabet[value >> 18];
        dest.data[j + 1] = base64_alphabet[(value >> 12) & 63];
        dest.data[j + 2] = bytes >= 2 ? base64_alphabet[(value >> 6) & 63] : '=';
        dest.data[j + 3] = bytes == 3 ? base64_alphabet[value & 63] : '=';
    }
    *dest.length = groups * 4;
}

static void decode_base64(struct long_string source, struct long_string dest)
{
    int length = length_of(source);
    if (length % 4) error("Invalid Base64 length");
    int digits = length;
    while (digits > 0 && length - digits < 2 && source.data[digits - 1] == '=') digits--;
    for (int i = 0; i < digits; i++)
        if (base64_value(source.data[i]) < 0) error("Invalid Base64 data");
    int bytes = length / 4 * 3 - (length - digits);
    require_capacity(dest, bytes);
    // All input is checked before changing the destination, even in-place.
    for (int i = 0, j = 0; i < length; i += 4, j += 3) {
        unsigned int value = 0;
        for (int k = 0; k < 4; k++)
            value = (value << 6) | (i + k < digits ? base64_value(source.data[i + k]) : 0);
        dest.data[j] = value >> 16;
        if (j + 1 < bytes) dest.data[j + 1] = value >> 8;
        if (j + 2 < bytes) dest.data[j + 2] = value;
    }
    *dest.length = bytes;
}

static void copy_long_string(enum operation op, char **argv, int argc)
{
    int position = 1, count = INT_MAX;
    if (op == MID) {
        position = getint(argv[4], 1, INT_MAX);
        if (argc == 7) count = getint(argv[6], 0, INT_MAX);
    } else if (op == LEFT || op == RIGHT) {
        count = getint(argv[4], 0, INT_MAX);
    }
    struct long_string dest = long_string(argv[0], true);
    struct long_string source = long_string(argv[2], false);
    int length = length_of(source);
    if (position - 1 > length) error("Position outside long string");
    count = smaller(count, length - (position - 1));
    int offset = op == RIGHT ? length - count : position - 1;
    store(dest, op == CONCAT ? length_of(dest) : 0, source.data + offset, count);
}

static void edit_with_string(enum operation op, char **argv)
{
    char *text = argv[op == LOAD ? 4 : 2];
    int number = op == LOAD ? getint(argv[2], 0, INT_MAX)
                           : op == REPLACE ? getint(argv[4], 1, INT_MAX) : 0;
    const unsigned char *source = (const unsigned char *)getstring(text);
    struct long_string dest = long_string(argv[0], true);
    int length = *source++;
    if (op == REPLACE) {
        int offset = number - 1;
        if (offset > length_of(dest) - length) error("Replacement exceeds long string length");
        memmove(dest.data + offset, source, length);
    } else if (op == LOAD) {
        store(dest, 0, source, smaller(number, length));
    } else {
        store(dest, length_of(dest), source, length);
    }
}

static void change_long_string(enum operation op, char **argv, int argc)
{
    int argument = argc >= 3 ? getint(argv[2], 0, INT_MAX) : 0;
    int byte = op == SETBYTE ? getint(argv[4], 0, 255) : 0;
    struct long_string dest = long_string(argv[0], true);
    switch (op) {
        case CLEAR:
            *dest.length = 0;
            break;
        case RESIZE:
            require_capacity(dest, argument);
            *dest.length = argument;
            break;
        case SETBYTE:
            if (argument < OptionBase || argument - OptionBase >= dest.capacity)
                error("Byte index outside long string array");
            dest.data[argument - OptionBase] = byte;
            break;
        case TRIM: {
            int length = length_of(dest);
            if (argument < 1 || argument > length) error("Trim count outside long string");
            store(dest, 0, dest.data + argument, length - argument);
            break;
        }
        case LCASE:
        case UCASE: {
            int length = length_of(dest);
            for (int i = 0; i < length; i++)
                dest.data[i] = op == LCASE ? tolower(dest.data[i]) : toupper(dest.data[i]);
            break;
        }
        default:
            error("Invalid LONGSTRING option");
    }
}

void cmd_long_string(void)
{
    char *p = checkstring(cmdline, "PRINT");
    if (p) {
        print_long_string(p);
        return;
    }

    static const struct {
        char *word;
        enum operation op;
        int arguments;
    } operations[] = {
        {"APPEND", APPEND, 3}, {"CLEAR", CLEAR, 1}, {"CONCAT", CONCAT, 3},
        {"COPY", COPY, 3}, {"LCASE", LCASE, 1}, {"LEFT", LEFT, 5},
        {"LOAD", LOAD, 5}, {"MID", MID, 7}, {"REPLACE", REPLACE, 5},
        {"RESIZE", RESIZE, 3}, {"RIGHT", RIGHT, 5}, {"SETBYTE", SETBYTE, 5},
        {"TRIM", TRIM, 3}, {"UCASE", UCASE, 1},
        {"BASE64 ENCODE", BASE64_ENCODE, 3}, {"BASE64 DECODE", BASE64_DECODE, 3}
    };
    for (size_t i = 0; i < sizeof(operations) / sizeof(*operations); i++) {
        p = checkstring(cmdline, operations[i].word);
        if (!p) continue;
        getargs(&p, 7, ",");
        enum operation op = operations[i].op;
        if (argc != operations[i].arguments && !(op == MID && argc == 5))
            error("Wrong number of LONGSTRING arguments");
        switch (op) {
            case COPY:
            case CONCAT:
            case LEFT:
            case MID:
            case RIGHT:
                copy_long_string(op, argv, argc);
                break;
            case APPEND:
            case LOAD:
            case REPLACE:
                edit_with_string(op, argv);
                break;
            case BASE64_ENCODE:
            case BASE64_DECODE: {
                struct long_string source = long_string(argv[0], false);
                struct long_string dest = long_string(argv[2], true);
                if (op == BASE64_ENCODE) encode_base64(source, dest);
                else decode_base64(source, dest);
                break;
            }
            default:
                change_long_string(op, argv, argc);
                break;
        }
        return;
    }
    error("Invalid LONGSTRING option");
}

void cmd_lmid(void)
{
    // The command token contains the opening parenthesis.
    char arguments[STRINGSIZE];
    arguments[0] = '(';
    size_t size = strlen(cmdline) + 1;
    if (size >= sizeof(arguments)) error("Line is too long");
    memcpy(arguments + 1, cmdline, size);
    char *p = arguments, *value_expression = getclosebracket(p) + 1;
    skipspace(value_expression);
    if (*value_expression++ != tokenEQUAL) error("Expected assignment");
    getargs(&p, 5, "(,");
    if (argc != 3 && argc != 5) error("Syntax");
    int position = getint(argv[2], 1, INT_MAX);
    int remove = argc == 5 ? getint(argv[4], 0, INT_MAX) : -1;
    const unsigned char *source = (const unsigned char *)getstring(value_expression);
    struct long_string dest = long_string(argv[0], true);
    int old_length = length_of(dest), offset = position - 1;
    int insert = *source++;
    if (remove < 0) remove = insert;
    if (offset > old_length || remove > old_length - offset) error("Selection exceeds long string length");
    int new_length = old_length - remove + insert;
    require_capacity(dest, new_length);
    memmove(dest.data + offset + insert, dest.data + offset + remove, old_length - offset - remove);
    memcpy(dest.data + offset, source, insert);
    *dest.length = new_length;
}

void fun_llen(void)
{
    getargs(&ep, 1, ",");
    if (argc != 1) error("Syntax");
    iret = length_of(long_string(argv[0], false));
    targ = T_INT;
}

void fun_lgetbyte(void)
{
    getargs(&ep, 3, ",");
    if (argc != 3) error("Syntax");
    int index = getint(argv[2], 0, INT_MAX);
    struct long_string value = long_string(argv[0], false);
    if (index < OptionBase || index - OptionBase >= value.capacity)
        error("Byte index outside long string array");
    iret = value.data[index - OptionBase];
    targ = T_INT;
}

void fun_lgetstr(void)
{
    getargs(&ep, 5, ",");
    if (argc != 5) error("Syntax");
    int start = getint(argv[2], 1, INT_MAX) - 1;
    int count = getint(argv[4], 1, MAXSTRLEN);
    struct long_string value = long_string(argv[0], false);
    if (start > value.capacity) error("Position outside long string array");
    int length = length_of(value);
    count = start < length ? smaller(count, length - start) : 0;
    sret = GetTempStrMemory();
    sret[0] = count;
    memcpy(sret + 1, value.data + start, count);
    targ = T_STR;
}

void fun_lcompare(void)
{
    getargs(&ep, 3, ",");
    if (argc != 3) error("Syntax");
    struct long_string left = long_string(argv[0], false);
    struct long_string right = long_string(argv[2], false);
    int n = length_of(left), m = length_of(right);
    int order = memcmp(left.data, right.data, smaller(n, m));
    if (!order) order = n - m;
    iret = (order > 0) - (order < 0);
    targ = T_INT;
}

void fun_linstr(void)
{
    getargs(&ep, 5, ",");
    if (argc != 3 && argc != 5) error("Syntax");
    MMINT start = argc == 5 && *argv[4] ? getinteger(argv[4]) : 1;
    const unsigned char *needle = (const unsigned char *)getstring(argv[2]);
    struct long_string value = long_string(argv[0], false);
    int size = length_of(value), length = *needle++;
    iret = 0;
    targ = T_INT;
    if (!length || start < 1 || start > size - length + 1) return;

    const unsigned char *p = value.data + start - 1;
    const unsigned char *last = value.data + size - length;
    while (p <= last) {
        p = memchr(p, *needle, last - p + 1);
        if (!p) break;
        if (!memcmp(p, needle, length)) {
            iret = p - value.data + 1;
            return;
        }
        p++;
    }
}

void fun_linput(void)
{
    getargs(&ep, 5, ",");
    if (argc != 5) error("Syntax");
    int number = McpFileNumber(argv[2]);
    int count = getint(argv[4], 0, INT_MAX);
    struct long_string dest = long_string(argv[0], true);
    require_capacity(dest, count);
    McpReadBytes(number, dest.data, count, dest.length);
    iret = *dest.length;
    targ = T_INT;
}
