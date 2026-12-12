#ifndef MCP_FLOAT_MATH_H
#define MCP_FLOAT_MATH_H

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum mcp_float_op {
    MCP_FLOAT_MULTIPLY = 0x000,
    MCP_FLOAT_DIVIDE   = 0x200,
    MCP_FLOAT_ADD      = 0x400,
    MCP_FLOAT_SUBTRACT = 0x410,
    MCP_FLOAT_SQRT     = 0x600,
    MCP_FLOAT_SIN      = 0x800,
    MCP_FLOAT_COS      = 0xA00
};

extern bool McpFloatMathAvailable;
void McpInitFloatMath(int generation);
bool McpTryFloatMath(enum mcp_float_op operation, float left, float right, float *result);

static inline uint32_t McpFloatBits(float x)
{
    uint32_t bits;
    memcpy(&bits, &x, sizeof(bits));
    return bits;
}

static inline float McpBitsToFloat(uint32_t bits)
{
    float x;
    memcpy(&x, &bits, sizeof(x));
    return x;
}

static inline bool McpFastFloatIsZero(float x)
{
    return (McpFloatBits(x) << 1) == 0u;
}

static inline float McpFastFloatAbs(float x)
{
    return McpBitsToFloat(McpFloatBits(x) & 0x7FFFFFFFu);
}

static inline float McpFastFloatNeg(float x)
{
    return McpBitsToFloat(McpFloatBits(x) ^ 0x80000000u);
}

// Fast IEEE-754 binary32 comparison in integer registers (avoids __subsf3/__cmpsf2).
static inline int McpFastFloatCompare(float a, float b)
{
    uint32_t ua = McpFloatBits(a);
    uint32_t ub = McpFloatBits(b);
    if (__builtin_expect((ua + ua) > 0xFF000000u || (ub + ub) > 0xFF000000u, 0)) {
        if (a > b) return 1;
        if (a < b) return -1;
        return 0;
    }
    int32_t ka = ((int32_t)ua < 0) ? (int32_t)(0x80000000u - ua) : (int32_t)ua;
    int32_t kb = ((int32_t)ub < 0) ? (int32_t)(0x80000000u - ub) : (int32_t)ub;
    return (ka > kb) - (ka < kb);
}

// Fast pure-integer IEEE-754 roundf matching [-0x1p31f, 0x1p31f) -> *ok = 1.
static inline int32_t McpFastRoundToInt32(float x, int *ok)
{
    uint32_t ua = McpFloatBits(x);
    uint32_t mag = ua & 0x7FFFFFFFu;
    uint32_t neg = ua >> 31;
    int exp;
    uint32_t m, val;

    if (__builtin_expect(ua == 0xCF000000u, 0)) {
        *ok = 1;
        return INT32_MIN;
    }
    if (__builtin_expect(mag >= 0x4F000000u, 0)) {
        *ok = 0;
        return 0;
    }
    *ok = 1;
    exp = (int)(mag >> 23);
    if (exp < 126) return 0;
    m = (mag & 0x7FFFFFu) | 0x800000u;
    if (exp >= 150) {
        val = m << (exp - 150);
    } else {
        int frac_bits = 150 - exp;
        val = (m + (1u << (frac_bits - 1))) >> frac_bits;
    }
    return neg ? -(int32_t)val : (int32_t)val;
}

static inline int32_t McpFastTruncToInt32(float x, int *ok)
{
    uint32_t ua = McpFloatBits(x);
    uint32_t mag = ua & 0x7FFFFFFFu;
    uint32_t neg = ua >> 31;
    int exp;
    uint32_t m, val;

    if (__builtin_expect(ua == 0xCF000000u, 0)) {
        *ok = 1;
        return INT32_MIN;
    }
    if (__builtin_expect(mag >= 0x4F000000u, 0)) {
        *ok = 0;
        return 0;
    }
    *ok = 1;
    exp = (int)(mag >> 23);
    if (exp < 127) return 0;
    m = (mag & 0x7FFFFFu) | 0x800000u;
    val = (exp >= 150) ? (m << (exp - 150)) : (m >> (150 - exp));
    return neg ? -(int32_t)val : (int32_t)val;
}

static inline int32_t McpFastFloorToInt32(float x, int *ok)
{
    uint32_t ua = McpFloatBits(x);
    uint32_t mag = ua & 0x7FFFFFFFu;
    uint32_t neg = ua >> 31;
    int exp;
    uint32_t m, val;

    if (__builtin_expect(ua == 0xCF000000u, 0)) {
        *ok = 1;
        return INT32_MIN;
    }
    if (__builtin_expect(mag >= 0x4F000000u, 0)) {
        *ok = 0;
        return 0;
    }
    *ok = 1;
    exp = (int)(mag >> 23);
    if (exp < 127) {
        return (neg && mag != 0u) ? -1 : 0;
    }
    m = (mag & 0x7FFFFFu) | 0x800000u;
    if (exp >= 150) {
        val = m << (exp - 150);
        return neg ? -(int32_t)val : (int32_t)val;
    }
    {
        int frac_bits = 150 - exp;
        uint32_t frac = m & ((1u << frac_bits) - 1u);
        val = m >> frac_bits;
        return neg ? (-(int32_t)val - (frac != 0u ? 1 : 0)) : (int32_t)val;
    }
}

#endif
