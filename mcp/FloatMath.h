#ifndef MCP_FLOAT_MATH_H
#define MCP_FLOAT_MATH_H

#include <stdbool.h>

enum mcp_float_op {
    MCP_FLOAT_MULTIPLY = 0x000,
    MCP_FLOAT_DIVIDE   = 0x200,
    MCP_FLOAT_ADD      = 0x400,
    MCP_FLOAT_SUBTRACT = 0x410,
    MCP_FLOAT_SQRT     = 0x600
};

extern bool McpFloatMathAvailable;
void McpInitFloatMath(int generation);
bool McpTryFloatMath(enum mcp_float_op operation, float left, float right, float *result);

#endif
