#include "../Version.h"
#include <strings.h>

// 120 significant decimal digits cover every binary32 rounding midpoint.
// Base 2^16 leaves room for a digit multiplication and carry in one CPU word.
enum { DECIMAL_DIGITS = 120, HEX_DIGITS = 32, LIMBS = 32 };

struct integer {
    uint16_t words[LIMBS];
    int used;
};

static void multiply_add(struct integer *value, unsigned multiplier, uint32_t carry)
{
    for (int i = 0; i < value->used; i++) {
        uint32_t product = (uint32_t)value->words[i] * multiplier + carry;
        value->words[i] = product;
        carry = product >> 16;
    }
    if (carry) value->words[value->used++] = carry;
}

static int bit_count(const struct integer *value)
{
    if (!value->used) return 0;
    return 16 * (value->used - 1) + 32 - __builtin_clz((uint32_t)value->words[value->used - 1]);
}

static void shift_left(struct integer *value, int shift)
{
    int bits = shift % 16, words = shift / 16;
    if (bits) {
        uint32_t carry = 0;
        for (int i = 0; i < value->used; i++) {
            uint32_t next = ((uint32_t)value->words[i] << bits) | carry;
            value->words[i] = next;
            carry = next >> 16;
        }
        if (carry) value->words[value->used++] = carry;
    }
    if (words) {
        memmove(value->words + words, value->words, value->used * sizeof(value->words[0]));
        memset(value->words, 0, words * sizeof(value->words[0]));
        value->used += words;
    }
}

static void shift_right_one(struct integer *value)
{
    unsigned carry = 0;
    for (int i = value->used - 1; i >= 0; i--) {
        unsigned word = value->words[i];
        value->words[i] = (word >> 1) | carry;
        carry = (word & 1u) << 15;
    }
    if (value->used && !value->words[value->used - 1]) value->used--;
}

static int compare_integer(const struct integer *a, const struct integer *b)
{
    if (a->used != b->used) return a->used - b->used;
    for (int i = a->used - 1; i >= 0; i--)
        if (a->words[i] != b->words[i]) return (int)a->words[i] - b->words[i];
    return 0;
}

static void subtract_integer(struct integer *a, const struct integer *b)
{
    int borrow = 0;
    for (int i = 0; i < a->used; i++) {
        int difference = (int)a->words[i] - (i < b->used ? b->words[i] : 0) - borrow;
        a->words[i] = difference;
        borrow = difference < 0;
    }
    while (a->used && !a->words[a->used - 1]) a->used--;
}

static uint64_t small_integer(const struct integer *value)
{
    uint64_t result = 0;
    for (int i = value->used - 1; i >= 0; i--)
        result = (result << 16) | value->words[i];
    return result;
}

static uint32_t rounded_quotient(struct integer *numerator, const struct integer *denominator, bool sticky)
{
    uint32_t quotient = 0;
    int halfway;
    if (numerator->used <= 4 && denominator->used <= 4) {
        uint64_t top = small_integer(numerator), bottom = small_integer(denominator);
        quotient = top / bottom;
        uint64_t remainder = top - (uint64_t)quotient * bottom;
        halfway = (remainder > bottom - remainder) - (remainder < bottom - remainder);
    } else {
        struct integer divisor = *denominator;
        int bit = bit_count(numerator) - bit_count(&divisor);
        if (bit >= 0) {
            shift_left(&divisor, bit);
            for (; bit >= 0; bit--) {
                if (compare_integer(numerator, &divisor) >= 0) {
                    subtract_integer(numerator, &divisor);
                    quotient |= 1u << bit;
                }
                shift_right_one(&divisor);
            }
        }
        shift_left(numerator, 1);
        halfway = compare_integer(numerator, denominator);
    }
    return quotient + (halfway > 0 || (halfway == 0 && (sticky || (quotient & 1))));
}

static uint32_t binary32_bits(struct integer *numerator, struct integer *denominator, int shift, bool sticky)
{
    int ratio_exponent = bit_count(numerator) - bit_count(denominator);
    struct integer leading = ratio_exponent >= 0 ? *denominator : *numerator;
    shift_left(&leading, abs(ratio_exponent));
    int order = ratio_exponent >= 0 ? compare_integer(numerator, &leading) : compare_integer(&leading, denominator);
    int exponent = ratio_exponent + shift - (order < 0);
    if (exponent > 127) return 0x7f800000u;
    if (exponent < -150) return 0;

    int stored_exponent = exponent < -126 ? -126 : exponent;
    int normalise = shift + 23 - stored_exponent;
    if (normalise >= 0) shift_left(numerator, normalise);
    else shift_left(denominator, -normalise);
    uint32_t significand = rounded_quotient(numerator, denominator, sticky);
    if (exponent < -126) return significand;
    // A carry out of the significand increments the encoded exponent.
    return ((uint32_t)(exponent + 126) << 23) + significand;
}

static unsigned numeric_digit(unsigned char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 0x20;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return 16;
}

static int read_exponent(const char **cursor, int marker)
{
    const char *p = *cursor;
    if ((*p | 0x20) != marker) return 0;
    p++;
    bool negative = *p == '-';
    if (*p == '+' || negative) p++;
    if (!isdigit((unsigned char)*p)) return 0;
    int result = 0;
    while (isdigit((unsigned char)*p)) {
        if (result < 10000) result = result * 10 + (*p - '0');
        p++;
    }
    *cursor = p;
    return negative ? -result : result;
}

float McpParseFloat(const char *text, char **end)
{
    const char *p = text;
    while (isspace((unsigned char)*p)) p++;
    uint32_t sign = *p == '-' ? 0x80000000u : 0;
    if (*p == '+' || sign) p++;
    uint32_t bits = 0;

    if (!strncasecmp(p, "inf", 3)) {
        p += 3;
        if (!strncasecmp(p, "inity", 5)) p += 5;
        bits = 0x7f800000u;
    } else if (!strncasecmp(p, "nan", 3)) {
        p += 3;
        if (*p == '(') {
            const char *payload = p + 1;
            while (isalnum((unsigned char)*payload) || *payload == '_') payload++;
            if (*payload == ')') p = payload + 1;
        }
        bits = 0x7fc00000u;
    } else {
        bool hex = *p == '0' && (p[1] | 0x20) == 'x' &&
                   (numeric_digit(p[2]) < 16 || (p[2] == '.' && numeric_digit(p[3]) < 16));
        unsigned base = hex ? 16 : 10;
        int limit = hex ? HEX_DIGITS : DECIMAL_DIGITS;
        if (hex) p += 2;
        struct integer numerator = { .used = 0 };
        int digits = 0, fractional = 0, discarded = 0;
        bool point = false, any = false, sticky = false;
        for (; *p; p++) {
            if (*p == '.' && !point) {
                point = true;
                continue;
            }
            unsigned digit = numeric_digit(*p);
            if (digit >= base) break;
            any = true;
            if (point) fractional++;
            if (!digit && !digits) continue;
            if (digits < limit) {
                multiply_add(&numerator, base, digit);
                digits++;
            } else {
                discarded++;
                sticky |= digit != 0;
            }
        }
        if (!any) {
            if (end) *end = (char *)text;
            return 0.0f;
        }
        int exponent = read_exponent(&p, hex ? 'p' : 'e');
        if (numerator.used) {
            struct integer denominator = { .words = {1}, .used = 1 };
            if (hex) {
                int shift = exponent + 4 * (discarded - fractional);
                bits = binary32_bits(&numerator, &denominator, shift, sticky);
            } else {
                int shift = exponent + discarded - fractional;
                int decimal_point = digits + shift;
                if (decimal_point > 39) bits = 0x7f800000u;
                else if (decimal_point >= -45) {
                    struct integer *scaled = shift < 0 ? &denominator : &numerator;
                    for (int i = abs(shift); i; i--) multiply_add(scaled, 5, 0);
                    bits = binary32_bits(&numerator, &denominator, shift, sticky);
                }
            }
            if (bits < 0x800000u || bits == 0x7f800000u) errno = ERANGE;
        }
    }
    if (end) *end = (char *)p;
    bits |= sign;
    float result;
    memcpy(&result, &bits, sizeof(result));
    return result;
}
