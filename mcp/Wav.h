#ifndef MCP_WAV_H
#define MCP_WAV_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

struct mcp_wav {
    FILE *file;
    uint32_t frames, remaining, rate;
    unsigned channels, sample_bytes;
};

const char *McpWavOpen(struct mcp_wav *wav, const char *path);
void McpWavClose(struct mcp_wav *wav);
bool McpWavRead(struct mcp_wav *wav, unsigned char *output, uint32_t frames);

#endif
