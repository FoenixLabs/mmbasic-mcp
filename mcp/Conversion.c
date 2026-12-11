#include <strings.h>

#include "../Version.h"

enum number_kind { SIGNED, UNSIGNED, REAL };

static const struct binary_type {
    const char *name;
    unsigned int bytes;
    enum number_kind kind;
} types[] = {
    {"INT8", 1, SIGNED}, {"INT16", 2, SIGNED}, {"INT32", 4, SIGNED}, {"INT64", 8, SIGNED},
    {"UINT8", 1, UNSIGNED}, {"UINT16", 2, UNSIGNED}, {"UINT32", 4, UNSIGNED}, {"UINT64", 8, UNSIGNED},
    {"SINGLE", 4, REAL}
};

static const struct binary_type *binary_type(const char *name)
{
    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        if (!strcasecmp(name, types[i].name)) return &types[i];
    }
    error("Invalid binary type");
    return NULL;
}

static int byte_order(int argc, char **argv)
{
    if (argc == 3) return false;
    if (argc != 5 || strcasecmp(argv[4], "BIG")) error("Syntax");
    return true;
}

void fun_bin2str(void)
{
    getargs(&ep, 5, ",");
    int big = byte_order(argc, argv);
    const struct binary_type *type = binary_type(argv[0]);
    uint64_t bits;
    if (type->kind == REAL) {
        int value_type = T_NOTYPE;
        void *value = DoExpression(argv[2], &value_type);
        if (value_type & T_STR) error("Expected a number");
        MMFLOAT single = value_type & T_INT ? (MMFLOAT)*(MMINT *)value : *(MMFLOAT *)value;
        uint32_t single_bits;
        memcpy(&single_bits, &single, sizeof(single_bits));
        bits = single_bits;
    } else {
        MMINT value = getinteger(argv[2]);
        unsigned int width = 8 * type->bytes;
        if (type->kind == SIGNED) {
            if (width < 32) {
                MMINT limit = 1 << (width - 1);
                if (value < -limit || value >= limit) error("Overflow");
            }
            bits = (uint64_t)(int64_t)value;
        } else {
            bits = (MMUINT)value;
            if (width < 32 && bits >= (1u << width)) error("Overflow");
        }
    }
    char *result = GetTempStrMemory();
    result[0] = type->bytes;
    for (unsigned int i = 0; i < type->bytes; i++, bits >>= 8)
        result[big ? type->bytes - i : i + 1] = bits & 0xff;
    sret = result;
    targ = T_STR;
}

void fun_str2bin(void)
{
    getargs(&ep, 5, ",");
    int big = byte_order(argc, argv);
    const struct binary_type *type = binary_type(argv[0]);
    const unsigned char *text = (const unsigned char *)getstring(argv[2]);
    if (text[0] != type->bytes) error("String length");
    uint64_t bits = 0;
    for (unsigned int i = 0; i < type->bytes; i++)
        bits = (bits << 8) | text[big ? i + 1 : type->bytes - i];
    if (type->kind == REAL) {
        uint32_t single_bits = (uint32_t)bits;
        memcpy(&fret, &single_bits, sizeof(single_bits));
        targ = T_NBR;
    } else {
        unsigned int width = 8 * type->bytes;
        if (type->kind == SIGNED) {
            if (width < 64 && (bits >> (width - 1))) bits |= UINT64_MAX << width;
            int64_t value = (int64_t)bits;
            if (value < INT32_MIN || value > INT32_MAX) error("Overflow");
        } else if (bits > UINT32_MAX) {
            error("Overflow");
        }
        iret = (MMINT)(MMUINT)bits;
        targ = T_INT;
    }
}

void fun_rgb(void)
{
    static const struct { const char *name; uint32_t value; } colours[] = {
        {"BLACK", 0x000000}, {"BLUE", 0x0000ff}, {"GREEN", 0x00ff00},
        {"CYAN", 0x00ffff}, {"RED", 0xff0000}, {"MAGENTA", 0xff00ff},
        {"YELLOW", 0xffff00}, {"BROWN", 0xff8000}, {"GRAY", 0x808080},
        {"WHITE", 0xffffff}
    };
    getargs(&ep, 5, ",");
    if (argc == 5) {
        uint32_t red = getint(argv[0], 0, 255);
        uint32_t green = getint(argv[2], 0, 255);
        uint32_t blue = getint(argv[4], 0, 255);
        iret = (red << 16) | (green << 8) | blue;
    } else if (argc == 1) {
        size_t index = 0, count = sizeof(colours) / sizeof(colours[0]);
        while (index < count && strcasecmp(argv[0], colours[index].name)) index++;
        if (index == count) error("Invalid colour: $", argv[0]);
        iret = colours[index].value;
    } else {
        error("Syntax");
    }
    targ = T_INT;
}

static void onewire_crc(uint16_t polynomial, int maximum)
{
    getargs(&ep, 2 * MAX_ARG_COUNT - 1, ",");
    if (argc < 3 || !(argc & 1)) error("Argument count");
    int length = getint(argv[0], 1, 255);
    if (length != (argc - 1) / 2) error("Argument count");
    uint16_t crc = 0;
    for (int i = 0; i < length; i++) {
        crc ^= (uint8_t)getint(argv[2 + 2 * i], 0, maximum);
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ ((crc & 1) ? polynomial : 0);
    }
    fret = crc;
    targ = T_NBR;
}

void fun_owcrc8(void) { onewire_crc(0x8c, UINT8_MAX); }
void fun_owcrc16(void) { onewire_crc(0xa001, UINT16_MAX); }
