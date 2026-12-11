// libgcc on this SDK routes some binary32 conversions through binary64.
// Implement the 32-bit conversions with integer shifts and IEEE rounding.
#include <stdint.h>

typedef union { float real; uint32_t bits; } binary32;

static float unsigned_to_float(uint32_t magnitude, uint32_t sign)
{
    if (!magnitude) return 0.0f;
    int exponent = 31 - __builtin_clz(magnitude);
    uint32_t significand;
    if (exponent <= 23) {
        significand = magnitude << (23 - exponent);
    } else {
        unsigned shift = exponent - 23;
        significand = magnitude >> shift;
        uint32_t discarded = magnitude & ((1u << shift) - 1);
        uint32_t halfway = 1u << (shift - 1);
        // Round to nearest, ties to even. A carry advances the encoded exponent.
        significand += discarded > halfway || (discarded == halfway && (significand & 1));
    }
    uint32_t biased = (uint32_t)(exponent + 127) << 23;
    return ((binary32){ .bits = sign | (biased + (significand - 0x800000u)) }).real;
}

float __wrap___floatsisf(int32_t value)
{
    uint32_t bits = value;
    return value < 0 ? unsigned_to_float(0u - bits, 0x80000000u) : unsigned_to_float(bits, 0);
}

float __wrap___floatunsisf(uint32_t value)
{
    return unsigned_to_float(value, 0);
}

static uint32_t truncate_magnitude(uint32_t bits)
{
    int exponent = (int)((bits >> 23) & 255) - 127;
    if (exponent < 0) return 0;
    if (exponent > 31) return UINT32_MAX;
    uint32_t significand = (bits & 0x7fffffu) | 0x800000u;
    return exponent < 23 ? significand >> (23 - exponent) : significand << (exponent - 23);
}

int32_t __wrap___fixsfsi(float value)
{
    uint32_t bits = ((binary32){ .real = value }).bits;
    uint32_t magnitude = truncate_magnitude(bits);
    if (magnitude >= 0x80000000u) return bits >> 31 ? INT32_MIN : INT32_MAX;
    return bits >> 31 ? -(int32_t)magnitude : (int32_t)magnitude;
}

uint32_t __wrap___fixunssfsi(float value)
{
    uint32_t bits = ((binary32){ .real = value }).bits;
    return bits >> 31 ? 0 : truncate_magnitude(bits);
}

int __wrap___unordsf2(float left, float right)
{
    uint32_t a = ((binary32){ .real = left }).bits & 0x7fffffffu;
    uint32_t b = ((binary32){ .real = right }).bits & 0x7fffffffu;
    return a > 0x7f800000u || b > 0x7f800000u;
}
