#ifndef MCP_SERIAL_H
#define MCP_SERIAL_H

void McpSerialInit(int generation);
int McpSerialOpen(char *specification);
int McpSerialClose(int port);
void McpSerialPoll(void);
int McpSerialAvailable(int port);
int McpSerialRead(int port);
int McpSerialReadLineByte(int port);
void McpSerialWrite(int port, unsigned char byte);

#endif
