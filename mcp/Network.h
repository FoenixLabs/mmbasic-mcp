#ifndef MCP_NETWORK_H
#define MCP_NETWORK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void McpNetOpen(int fnbr, const char *spec);
bool McpNetClose(int fnbr);
void McpNetCloseAll(void);
void McpNetEndProgram(void);
void McpNetPoll(void);

int32_t McpNetLoc(int fnbr);
int McpNetEof(int fnbr);
int McpNetReadByte(int fnbr);
void McpNetReadBytes(int fnbr, unsigned char *data, size_t size, int32_t *received);
void McpNetReadLine(int fnbr, char *line);

void McpNetPrintBegin(int fnbr);
void McpNetWriteByte(int fnbr, unsigned char byte);
void McpNetWriteBytes(int fnbr, const unsigned char *data, size_t size);
void McpNetPrintEnd(int fnbr);
void McpNetAbortPendingPrint(void);

int McpNetAccept(int fnbr);
void McpNetGetPeer(int fnbr, char *out, size_t out_size);
void McpNetSetPeer(int fnbr, const char *target);

void McpNetOnSocket(char *args);
char *McpNetTakeInterrupt(char *resume);
void McpNetUnwindInterrupt(void);
void McpNetClearHandlers(void);
int McpNetActiveSocket(void);

/* Helpers exposed by FileIO.c for socket channel management. */
int McpFileIsNet(int fnbr);
int McpFileAllocNetSlot(void);
void McpFileClearNetSlot(int fnbr);

#endif
