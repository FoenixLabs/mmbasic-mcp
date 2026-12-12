#include <stdint.h>
#include "FloatMath.h"

// A2560Me Hardware Reference, Floating Math Block, pp. 49–52.
static volatile uint32_t *const registers = (volatile uint32_t *)0xfec04000u;
enum { CTRL = 0, STATUS = 1, IN0 = 2, IN1 = 3, RESULT = 4, ID = 7, BUSY = 1, ANGLE_OOB = 1u << 26 };
typedef union { float value; uint32_t bits; } binary32;

bool McpFloatMathAvailable;

void McpInitFloatMath(int generation)
{
    McpFloatMathAvailable = generation == 2 && registers[ID] == 0x46505531u;
}

static bool is_normal(binary32 number)
{
    uint32_t exponent = number.bits & 0x7f800000u;
    return exponent && exponent != 0x7f800000u;
}

bool McpTryFloatMath(enum mcp_float_op operation, float left, float right, float *result)
{
    binary32 a = { .value = left }, b = { .value = right };
    bool unary = operation == MCP_FLOAT_SQRT || operation == MCP_FLOAT_SIN || operation == MCP_FLOAT_COS;
    bool trig = operation == MCP_FLOAT_SIN || operation == MCP_FLOAT_COS;
    // The FPGA flushes subnormals to zero, and hardware SIN/COS require |x| <= pi.
    // Preserve software behaviour for subnormals, signed zero, infinities, NaNs and wide trig angles.
    if (!is_normal(a) || (!unary && !is_normal(b))) return false;
    if (trig && (a.bits & 0x7fffffffu) > 0x40490fd8u) return false;

    uint32_t old_ctrl = registers[CTRL];
    uint32_t old_a = registers[IN0];
    uint32_t old_b = unary ? 0 : registers[IN1];
    registers[CTRL] = operation;
    registers[IN0] = a.bits;
    if (!unary) registers[IN1] = b.bits;

    unsigned int polls = trig ? 64u : 32u;
    uint32_t status;
    do {
        status = registers[STATUS];
    } while ((status & BUSY) && --polls);
    binary32 output = { .bits = (polls && (!trig || !(status & ANGLE_OOB))) ? registers[RESULT] : 0 };

    // Keep the register state available to MCP and programs using PEEK/POKE.
    registers[CTRL] = old_ctrl;
    registers[IN0] = old_a;
    if (!unary) registers[IN1] = old_b;
    if (!polls) McpFloatMathAvailable = false;
    if (trig && (status & ANGLE_OOB)) return false;
    if (!is_normal(output)) return false;
    *result = output.value;
    return true;
}
