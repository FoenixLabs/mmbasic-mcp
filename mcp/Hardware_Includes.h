#ifndef MCP_HARDWARE_INCLUDES_H
#define MCP_HARDWARE_INCLUDES_H

#include <stdbool.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>

#include "../DOS/Source/Configuration.h"
#include "../DOS/Source/Memory.h"
#include "Hardware_Commands.h"
#include "Graphics.h"
#include "Network.h"
#include "FloatMath.h"
#include "FloatFormat.h"

float McpParseFloat(const char *text, char **end);

#define true 1
#define false 0
#define FONT_BUILTIN_NBR 0
#define FONT_TABLE_SIZE 0
#define getConsole MMInkey

#define SaveOptions() ((void)0)
#define LoadOptions() ((void)0)
#define ClearSavedVars() ((void)0)
#define ClearExternalIO() McpClearTicks()
#define TestStackOverflow() ((void)0)
#define uSec(us) ((void)0)

struct option_s {
    char Tab;
    char Listcase;
    int Height;
    int Width;
    int ProgFlashSize;
    int Autorun;
};

extern const int McpGeneration;
extern struct option_s Option;
extern int MMCharPos;
extern int WatchdogSet, IgnorePIN;
extern char *InterruptReturn;
extern char *StartEditPoint;
extern int StartEditChar;
extern unsigned char *CFunctionFlash, *CFunctionLibrary;
extern char **FontTable;

enum { MCP_TICKS_PER_SECOND = 60 };

int MMInkey(void);
unsigned int McpQueuedKeys(void);
int McpPollEditorKey(void);
bool McpKeyboardRaw(void);
void McpKeyboardSetRaw(bool enable);
void McpClearFlowTargets(void);
void McpClearArgumentCache(void);
int McpKeyboardPoll(void);
int32_t McpKeydownSlot(int slot);
void McpUnreadConsoleKey(unsigned char key);
uint32_t McpClockTicks(void);
int MMgetchar(void);
char MMputchar(char c);
void CheckAbort(void);
int check_interrupt(void);
void McpClearTicks(void);
void McpUnwindTick(void);
char *McpInterruptHandler(char *name);
void McpAudioStop(void);
void McpAudioReset(void);
void McpAudioEndProgram(void);
void McpAudioPoll(void);
char *McpAudioTakeCompletion(void);
void fun_audio_sound(void);
void fun_sample_playing(char *arg);
void fun_audio_track(void);
void FlashWriteInit(char *p, int size);

void MMgetline(int fnbr, char *line);
int MMfgetc(int fnbr);
char MMfputc(char c, int fnbr);
int MMfeof(int fnbr);
void CloseAllFiles(void);
int McpFileNumber(char *expression);
void McpReadBytes(int number, unsigned char *data, size_t size, int32_t *received);
void McpWriteBytes(int number, const unsigned char *data, size_t size);
int FileLoadProgram(char *expression);
int McpChangeDirectory(const char *path);
int McpGetCurrentDirectory(char *path);
bool McpResolvePath(char *path, const char *base, const char *name);
int McpMatchName(const char *pattern, const char *name);
enum { FAT_DIRECTORY = 0x10, FAT_VOLUME_LABEL = 0x08 };
struct mcp_folder_entry {
    uint32_t size;
    uint16_t date, time;
    uint8_t attributes;
    char name[256];
};
int McpOpenFolder(const char *path);
int McpReadFolder(int handle, struct mcp_folder_entry *entry);
int McpCloseFolder(int handle);
long long McpFileSize(const char *path);
void McpCloseDirectorySearch(void);
void McpLoadProgram(const char *path);
void McpBasicPath(char *path, const char *name);
bool McpIsBasicFile(const char *path);
void McpCopyFile(const char *source, const char *destination);
bool McpEditFile(const char *path);
bool McpResumeFileManager(void);
void McpFileManagerError(void);
void McpFileManagerRunError(void);
void McpFileManagerInterrupt(void);
FILE *McpOpenTextFile(const char *path);
void McpWriteFile(const char *path, void (*write)(FILE *, void *), void *data);
void McpCloseProgramFile(void);
void McpCancelCopy(void);
size_t McpStageProgramLine(size_t used);
void McpCommitStagedProgram(size_t used);
void McpEditorStageError(void);
void McpRestoreConsoleFont(void);
void McpResetErrorTarget(void);
void McpSetCommandLine(char *arguments);
void McpPrepareChain(char *program);
void McpCommitChain(char *program, size_t used, char *arguments);

void McpClearRecordTypes(void);
void McpPrepareRecordTypes(void);
void McpStageChainRecordTypes(char *program);
void McpDiscardChainRecordTypes(void);
void McpCommitChainRecordTypes(char *staged, char *program);
char *McpRecordDefinitionEnd(char *declaration);
void McpListRecordTypes(char *name);
int McpRecordType(char **name);
size_t McpRecordSize(int id);
int McpLookupRecordMember(int id, const char *upper_name, size_t *offset, int *field_type,
                          int *field_record, int *capacity, int *dimensions,
                          short *upper, size_t *stride);
void *McpRecordMember(void *record, int id, char *path, int action);
void McpInitRecords(char *values, void *records, int id, size_t count);
void McpAssignRecord(void *destination, int id, char *source);
void *McpDeclareRecord(char *name, int action, int id);
void *McpWholeArray(char *expression, int allowed_types, int writable, int *elements);
char *McpWholeArrayEnd(char *expression);
void McpAssignArray(char *destination, char *source);
size_t McpArrayBytes(const short *dims, size_t stride);
void *McpTryGetMemory(size_t size);
void *McpTryGetTempMemory(size_t bytes);
int McpArrayUsedByCaller(int index);
void McpCheckArrayStorage(int index);
void McpInvalidateGlobals(void);

#endif
