#ifndef MCP_FLOAT_FORMAT_H
#define MCP_FLOAT_FORMAT_H

#include <stdbool.h>
#include <stdint.h>

void McpIntegerToScientific(char *output, int32_t value, int width, int places, unsigned char pad);
void McpFormatNumber(char *output, const char *format, int32_t integer, float real, bool is_integer);

#endif
