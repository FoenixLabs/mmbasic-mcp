/* Short operands can use the LC cores' integer instructions. Keep the SDK
 * implementations for operations that need wider operands or results. */
#include <stdint.h>

uint64_t __real___muldi3(uint64_t a, uint64_t b);
int64_t __real___divdi3(int64_t a, int64_t b);
int64_t __real___moddi3(int64_t a, int64_t b);
uint64_t __real___udivdi3(uint64_t a, uint64_t b);
uint64_t __real___umoddi3(uint64_t a, uint64_t b);

#if defined(__mc68040__) || defined(__mc68060__)
static inline uint64_t multiply_widening(uint32_t a, uint32_t b)
{
    // The shared -m68020-60 target also defines __mc68040__.
#if defined(__mc68040__) && !defined(__mc68060__)
    return (uint64_t)a * b;
#else
    // The 68060 has a 32-bit result for MULU.L. Combine the four 16-bit products.
    uint32_t ah = a >> 16, al = (uint16_t)a, bh = b >> 16, bl = (uint16_t)b;
    uint32_t low = al * bl, cross1 = al * bh, cross2 = ah * bl;
    uint32_t mid = (low >> 16) + (uint16_t)cross1 + (uint16_t)cross2;
    uint32_t high = ah * bh + (cross1 >> 16) + (cross2 >> 16) + (mid >> 16);
    return ((uint64_t)high << 32) | (mid << 16) | (uint16_t)low;
#endif
}
#endif

uint64_t __wrap___muldi3(uint64_t a, uint64_t b)
{
    if ((a | b) <= UINT16_MAX) return (uint32_t)a * (uint32_t)b;
#if defined(__mc68040__) || defined(__mc68060__)
    if ((a | b) <= UINT32_MAX) return multiply_widening(a, b);
#endif
    int16_t left = (int16_t)a, right = (int16_t)b;
    if (a == (uint64_t)(int64_t)left && b == (uint64_t)(int64_t)right)
        return (int64_t)((int32_t)left * right);
    return __real___muldi3(a, b);
}

int64_t __wrap___divdi3(int64_t a, int64_t b)
{
    int32_t left = (int32_t)a, right = (int32_t)b;
    if (a == left && b == right && !(left == INT32_MIN && right == -1))
        return left / right;
    return __real___divdi3(a, b);
}

int64_t __wrap___moddi3(int64_t a, int64_t b)
{
    int32_t left = (int32_t)a, right = (int32_t)b;
    if (a == left && b == right && !(left == INT32_MIN && right == -1))
        return left % right;
    return __real___moddi3(a, b);
}

/* Divide the high word first, then carry its remainder into each 16-bit
 * digit of the low word. A 16-bit divisor keeps every numerator in 32 bits. */
static inline uint64_t divide_by_short(uint64_t value, uint32_t divisor, uint32_t *remainder)
{
    uint32_t high = value >> 32, low = value;
    uint32_t quotient_high = high / divisor;
    uint32_t middle = ((high % divisor) << 16) | (low >> 16);
    uint32_t quotient_middle = middle / divisor;
    uint32_t bottom = ((middle % divisor) << 16) | (low & UINT16_MAX);
    uint32_t quotient_low = bottom / divisor;
    *remainder = bottom % divisor;
    return ((uint64_t)quotient_high << 32) | (quotient_middle << 16) | quotient_low;
}

uint64_t __wrap___udivdi3(uint64_t a, uint64_t b)
{
    if ((a | b) <= UINT32_MAX) return (uint32_t)a / (uint32_t)b;
    if (b && b <= UINT16_MAX) {
        uint32_t remainder;
        return divide_by_short(a, b, &remainder);
    }
    return __real___udivdi3(a, b);
}

uint64_t __wrap___umoddi3(uint64_t a, uint64_t b)
{
    if ((a | b) <= UINT32_MAX) return (uint32_t)a % (uint32_t)b;
    if (b && b <= UINT16_MAX) {
        uint32_t remainder;
        divide_by_short(a, b, &remainder);
        return remainder;
    }
    return __real___umoddi3(a, b);
}
