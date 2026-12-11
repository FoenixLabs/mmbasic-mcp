#ifndef MCP_BYTECODE_H
#define MCP_BYTECODE_H

#if defined(MCP)
enum McpIntegerStatus { MCP_INTEGER_OK, MCP_INTEGER_PREFIX, MCP_INTEGER_RANGE };
enum McpIntegerStatus McpDecodeBasedInteger(char **p, MMINT *result);
#endif

#if defined(MCP) && defined(MCP_BYTECODE)
enum {
    MCP_VM_SKIP, MCP_VM_COMMAND, MCP_VM_SUB, MCP_VM_JUMP, MCP_VM_GOSUB, MCP_VM_NEXT,
    MCP_VM_UNKNOWN, MCP_VM_INVALID
};

struct McpVmStatement {
    char *line, *operand, *next;
    uint16_t id;
    uint8_t opcode;
};

void McpResetVm(void);
struct McpVmStatement McpVmFetch(char *source);
void McpVmDispatch(const struct McpVmStatement *instruction, bool inline_command);
void McpVmInline(char *text);
void McpVmJump(char *operand);
void McpGosubFrame(void);
void McpVmNext(void);
char *McpVmEvaluate(char *source, MMFLOAT *f, MMINT *i, char **s, int *type);
char *McpVmEvaluateCase(char *text, int type, MMFLOAT f, MMINT i, char *s, MMINT *match);
char *McpFindCloseBracket(char *p);

void McpClearBytecode(void);
char *McpBytecodeExpression(char *text, int delimiter, MMFLOAT *number,
                            MMINT *integer, int *type);
void *McpBytecodeTarget(char *text, int delimiter, char **end);

unsigned McpVariableBucket(const char *name, unsigned length);
extern uint32_t McpVariableVersions[];
int McpFindVariableSlot(const char *name, unsigned bucket);
void McpTrackArrayAccess(int slot);
void McpReferenceVariableSlot(const struct s_vartbl *var, int slot);
#endif

#endif
