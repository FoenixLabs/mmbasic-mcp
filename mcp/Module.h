#ifndef MCP_MODULE_H
#define MCP_MODULE_H

#include <stdbool.h>
#include <stdint.h>

const char *McpModuleOpen(const char *path, unsigned rate);
void McpModuleClose(void);
void McpModuleRender(unsigned char *pcm, unsigned frames);
bool McpModuleSample(unsigned instrument, unsigned slot, unsigned volume, unsigned rate);
bool McpModuleSamplePlaying(unsigned slot);

#endif
