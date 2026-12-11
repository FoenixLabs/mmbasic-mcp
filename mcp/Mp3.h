#ifndef MCP_MP3_H
#define MCP_MP3_H

#include <stdbool.h>
#include <stdio.h>

FILE *McpMp3Open(const char *path, const char **failure);
const char *McpMp3Start(FILE *file, unsigned left, unsigned right, bool paused);
const char *McpMp3Poll(bool *done);
bool McpMp3Volume(unsigned left, unsigned right);
void McpMp3Resume(void);
void McpMp3Stop(void);

#endif
