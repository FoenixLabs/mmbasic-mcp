#include "../Version.h"
#include "FloatFormat.h"

enum { DECIMAL_BASE = 10000, DECIMAL_WORDS = 30 };

struct decimal {
    // Even (2^24 - 1) * 5^149 fits in 120 decimal digits.
    char digits[4 * DECIMAL_WORDS];
    int length, point;
    bool negative;
    const char *special;
};

static void put_digits(struct decimal *value, uint32_t word, int minimum)
{
    char reversed[10];
    int length = 0;
    do {
        reversed[length++] = '0' + word % 10;
        word /= 10;
    } while (word || length < minimum);
    while (length) value->digits[value->length++] = reversed[--length];
}

static void read_integer(struct decimal *value, int32_t integer)
{
    value->length = 0;
    value->special = NULL;
    value->negative = integer < 0;
    uint32_t magnitude = integer;
    put_digits(value, value->negative ? 0u - magnitude : magnitude, 1);
    value->point = value->length;
}

static void read_float(struct decimal *value, float real)
{
    value->length = 0;
    value->special = NULL;
    uint32_t bits;
    memcpy(&bits, &real, sizeof(bits));
    value->negative = (bits >> 31) != 0;
    uint32_t mantissa = bits & 0x7fffffu;
    int biased = (bits >> 23) & 255;
    if (biased == 255) {
        value->special = mantissa ? "nan" : "inf";
        return;
    }
    if (biased) mantissa |= 0x800000u;
    int exponent = biased ? biased - 150 : -149;
    if (!mantissa) {
        put_digits(value, 0, 1);
        value->point = 1;
        return;
    }

    // Cancel denominator powers of two before converting to a finite decimal.
    if (exponent < 0) {
        int remove = __builtin_ctz(mantissa);
        if (remove > -exponent) remove = -exponent;
        mantissa >>= remove;
        exponent += remove;
    }
    if (exponent >= 0 && exponent < 32 && mantissa <= (UINT32_MAX >> exponent)) {
        put_digits(value, mantissa << exponent, 1);
        value->point = value->length;
        return;
    }

    // For m / 2^k, form m * 5^k and move the decimal point k places left.
    // A base-10000 word times 5^8 or 2^16, plus carry, fits in uint32_t.
    static const uint32_t powers_of_five[] = {1, 5, 25, 125, 625, 3125, 15625, 78125, 390625};
    uint16_t words[DECIMAL_WORDS];
    int count = 0, places = exponent < 0 ? -exponent : 0;
    do {
        words[count++] = mantissa % DECIMAL_BASE;
        mantissa /= DECIMAL_BASE;
    } while (mantissa);
    for (int remaining = places ? places : exponent; remaining;) {
        int step = places ? 8 : 16;
        if (step > remaining) step = remaining;
        uint32_t factor = places ? powers_of_five[step] : (1u << step);
        uint32_t carry = 0;
        for (int i = 0; i < count; i++) {
            uint32_t product = words[i] * factor + carry;
            words[i] = product % DECIMAL_BASE;
            carry = product / DECIMAL_BASE;
        }
        while (carry) {
            words[count++] = carry % DECIMAL_BASE;
            carry /= DECIMAL_BASE;
        }
        remaining -= step;
    }
    put_digits(value, words[--count], 1);
    while (count) put_digits(value, words[--count], 4);
    value->point = value->length - places;
}

static void trim_zeros(struct decimal *value)
{
    while (value->length > 1 && value->digits[value->length - 1] == '0')
        value->length--;
}

static void round_digits(struct decimal *value, int keep, bool ties_even)
{
    trim_zeros(value);
    if (keep >= value->length) return;
    bool round_up = false;
    if (keep >= 0) {
        char next = value->digits[keep];
        bool odd = keep && ((value->digits[keep - 1] - '0') & 1);
        round_up = next > '5' || (next == '5' && (!ties_even || keep + 1 < value->length || odd));
        if (round_up) {
            for (int i = keep - 1; i >= 0; i--) {
                if (value->digits[i] == '9') {
                    value->digits[i] = '0';
                } else {
                    value->digits[i]++;
                    value->length = keep;
                    trim_zeros(value);
                    return;
                }
            }
            value->point++;
        }
    }
    if (round_up || keep <= 0) {
        value->digits[0] = round_up ? '1' : '0';
        value->length = 1;
        if (!round_up) value->point = 1;
    } else {
        value->length = keep;
        trim_zeros(value);
    }
}

static int integer_digits(int point) { return point > 0 ? point : 1; }

static char *write_number(char *out, const struct decimal *value, int point, int places, char exponent)
{
    if (point <= 0) *out++ = '0';
    for (int i = 0; i < point; i++)
        *out++ = i < value->length ? value->digits[i] : '0';
    if (places) *out++ = '.';
    for (int i = point; i < point + places; i++)
        *out++ = i >= 0 && i < value->length ? value->digits[i] : '0';
    if (exponent) {
        int power = value->point - 1;
        *out++ = exponent;
        *out++ = power < 0 ? '-' : '+';
        power = abs(power);
        *out++ = '0' + power / 10;
        *out++ = '0' + power % 10;
    }
    return out;
}

static void format_str(char *out, struct decimal *value, int width, int places, unsigned char pad)
{
    if (value->special) {
        if (value->negative && value->special[0] == 'i') *out++ = '-';
        strcpy(out, value->special);
        return;
    }
    if (value->digits[0] == '0') value->negative = false;
    bool automatic = places == STR_AUTO_PRECISION;
    bool scientific = places < 0 || (automatic && (value->point <= -4 || value->point >= 7));
    int point = scientific ? 1 : value->point;
    if (automatic) {
        round_digits(value, STR_SIG_DIGITS + 1, false);
        point = scientific ? 1 : value->point;
        places = value->length > point ? value->length - point : 0;
    } else {
        places = abs(places);
        round_digits(value, point + places, false);
        point = scientific ? 1 : value->point;
    }

    int padding = abs(width) - integer_digits(point);
    char sign = value->negative ? '-' : width < 0 ? '+' : 0;
    if (sign && padding > 0) padding--;
    if (sign && pad == '0') *out++ = sign;
    if (padding > 0) {
        memset(out, pad, padding);
        out += padding;
    }
    if (sign && pad != '0') *out++ = sign;
    *write_number(out, value, point, places, scientific ? 'e' : 0) = 0;
}

void FloatToStr(char *output, MMFLOAT real, int width, int places, unsigned char pad)
{
    struct decimal value;
    read_float(&value, real);
    format_str(output, &value, width, places, pad & 0x7f);
}

void McpIntegerToScientific(char *output, int32_t integer, int width, int places, unsigned char pad)
{
    struct decimal value;
    read_integer(&value, integer);
    format_str(output, &value, width, places, pad & 0x7f);
}

static int format_digits(const char **cursor)
{
    int result = 0;
    while (isdigit((unsigned char)**cursor)) {
        result = result * 10 + (*(*cursor)++ - '0');
        if (result > MAXSTRLEN) error("String too long");
    }
    return result;
}

void McpFormatNumber(char *output, const char *format, int32_t integer, float real, bool is_integer)
{
    const char *specifier = strchr(format, '%');
    if (!specifier) error("Format specification not found");
    const char *p = specifier + 1;
    bool left = false, zero = false;
    char plus = 0;
    for (; *p && strchr("-+ 0", *p); p++) {
        if (*p == '-') left = true;
        else if (*p == '0') zero = true;
        else if (*p == '+' || !plus) plus = *p;
    }
    int width = format_digits(&p), precision = 6;
    if (*p == '.') {
        p++;
        precision = format_digits(&p);
    }
    char conversion = *p;
    if (!conversion || !strchr("eEfgG", conversion) || strchr(p + 1, '%'))
        error("Expected one numeric format");
    bool upper = conversion == 'E' || conversion == 'G';

    struct decimal value;
    if (is_integer) read_integer(&value, integer);
    else read_float(&value, real);
    int point = 0, places = 0, length;
    char exponent = 0;
    if (value.special) {
        length = 3;
        zero = false;
    } else {
        switch (conversion) {
            case 'f':
                places = precision;
                round_digits(&value, value.point + places, true);
                break;
            case 'e': case 'E':
                places = precision;
                round_digits(&value, places + 1, true);
                exponent = conversion;
                break;
            case 'g': case 'G':
                if (!precision) precision = 1;
                round_digits(&value, precision, true);
                if (value.point <= -4 || value.point > precision) exponent = upper ? 'E' : 'e';
                point = exponent ? 1 : value.point;
                places = value.length > point ? value.length - point : 0;
                break;
        }
        point = exponent ? 1 : value.point;
        length = integer_digits(point) + (places ? places + 1 : 0) + (exponent ? 4 : 0);
    }

    char sign = value.negative ? '-' : plus;
    if (sign) length++;
    if (width < length) width = length;
    size_t prefix = specifier - format, suffix = strlen(p + 1);
    if (prefix + width + suffix > MAXSTRLEN) error("String too long");

    memcpy(output, format, prefix);
    char *out = output + prefix;
    int padding = width - length;
    if (!left && !zero) {
        memset(out, ' ', padding);
        out += padding;
    }
    if (sign) *out++ = sign;
    if (!left && zero) {
        memset(out, '0', padding);
        out += padding;
    }
    if (value.special) {
        for (int i = 0; i < 3; i++)
            *out++ = upper ? toupper((unsigned char)value.special[i]) : value.special[i];
    } else {
        out = write_number(out, &value, point, places, exponent);
    }
    if (left) {
        memset(out, ' ', padding);
        out += padding;
    }
    memcpy(out, p + 1, suffix + 1);
}
