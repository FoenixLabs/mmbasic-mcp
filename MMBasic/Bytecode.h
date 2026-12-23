// <COPYRIGHT HOLDERS>  Geoff Graham, Peter Mather
// Copyright (c) 2021, <COPYRIGHT HOLDERS> All rights reserved.
// Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
// 1.    Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
// 2.    Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
//     in the documentation and/or other materials provided with the distribution.
// 3.    The name MMBasic be used when referring to the interpreter in any documentation and promotional material and the original copyright message be displayed
//     on the console at startup (additional copyright messages may be added).
// 4.    All advertising materials mentioning features or use of this software must display the following acknowledgement: This product includes software developed
//     by the <copyright holder>.
// 5.    Neither the name of the <copyright holder> nor the names of its contributors may be used to endorse or promote products derived from this software
//     without specific prior written permission.
// THIS SOFTWARE IS PROVIDED BY <COPYRIGHT HOLDERS> AS IS AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
// OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL <COPYRIGHT HOLDERS> BE LIABLE FOR ANY DIRECT,
// INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
// LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#ifndef MCP_BYTECODE_H
#define MCP_BYTECODE_H

#if defined(MCP)
enum McpIntegerStatus { MCP_INTEGER_OK, MCP_INTEGER_PREFIX, MCP_INTEGER_RANGE };
enum McpIntegerStatus McpDecodeBasedInteger(char **p, MMINT *result);
#endif

#if defined(MCP) && defined(MCP_BYTECODE)

#include <stdint.h>
#include <stdbool.h>

// Legacy VM / fallback statement cache APIs kept for prompt mode, EVAL, and fallback cmds.
enum {
    MCP_VM_SKIP, MCP_VM_COMMAND, MCP_VM_SUB, MCP_VM_JUMP, MCP_VM_GOSUB, MCP_VM_NEXT,
    MCP_VM_UNKNOWN, MCP_VM_INVALID
};

struct McpVmStatement {
    char *line, *operand, *next;
    uint16_t id;
    uint8_t opcode;
};

// Compact 32-bit AOT VM instruction word (native big-endian m68k field layout).
typedef struct {
    uint8_t op;
    uint8_t a;
    union {
        uint16_t u;
        int16_t s;
        uint8_t b[2];
    };
} McpVmInsn;

_Static_assert(sizeof(McpVmInsn) == 4, "McpVmInsn must be 32 bits");

enum {
    VM_T_DYN = 0,
    VM_T_INT = T_INT,
    VM_T_NBR = T_NBR,
    VM_T_STR = T_STR
};

enum McpVmOp {
    VM_OP_NOP = 0,
    VM_OP_HALT,
    VM_OP_POP,
    VM_OP_DUP,

    // Constants
    VM_OP_IPUSH16,
    VM_OP_IPUSH_K,
    VM_OP_FPUSH_K,
    VM_OP_SPUSH_K,

    // Conversions & unary logic
    VM_OP_I2F,
    VM_OP_F2I,
    VM_OP_DYN_TO_I,
    VM_OP_DYN_TO_F,
    VM_OP_DYN_TO_BOOL,
    VM_OP_NOT,

    // Integer arithmetic & comparisons
    VM_OP_INEG,
    VM_OP_IADD,
    VM_OP_ISUB,
    VM_OP_IMUL,
    VM_OP_IIDIV,
    VM_OP_IMOD,
    VM_OP_IPOW,
    VM_OP_IAND,
    VM_OP_IOR,
    VM_OP_IXOR,
    VM_OP_ISHL,
    VM_OP_ISHR,
    VM_OP_IADD_K,
    VM_OP_IEQ,
    VM_OP_INE,
    VM_OP_ILT,
    VM_OP_ILE,
    VM_OP_IGT,
    VM_OP_IGE,

    // Float arithmetic & comparisons (FPGA + integer-bit compare)
    VM_OP_FNEG,
    VM_OP_FADD,
    VM_OP_FSUB,
    VM_OP_FMUL,
    VM_OP_FDIV,
    VM_OP_FPOW,
    VM_OP_FEQ,
    VM_OP_FNE,
    VM_OP_FLT,
    VM_OP_FLE,
    VM_OP_FGT,
    VM_OP_FGE,

    // String ops
    VM_OP_SADD,
    VM_OP_SEQ,
    VM_OP_SNE,
    VM_OP_SLT,
    VM_OP_SLE,
    VM_OP_SGT,
    VM_OP_SGE,

    // Dynamic polymorphic ops
    VM_OP_DYN_NEG,
    VM_OP_DYN_BINOP,

    // Bound variables (global / Tier-B cached)
    VM_OP_VGET_I,
    VM_OP_VGET_F,
    VM_OP_VGET_S,
    VM_OP_VGET_DYN,
    VM_OP_VSET_I,
    VM_OP_VSET_F,
    VM_OP_VSET_S,
    VM_OP_VSET_DYN,
    VM_OP_VINC_I,
    VM_OP_VPTR,

    // Tier-A fast frame locals
    VM_OP_LGET_I,
    VM_OP_LGET_F,
    VM_OP_LSET_I,
    VM_OP_LSET_F,
    VM_OP_LINC_I,
    VM_OP_LPTR,

    // Direct 1D/2D/ND array ops
    VM_OP_AGET1_I,
    VM_OP_AGET1_F,
    VM_OP_AGET1_S,
    VM_OP_ASET1_I,
    VM_OP_ASET1_F,
    VM_OP_ASET1_S,
    VM_OP_AGET2_I,
    VM_OP_AGET2_F,
    VM_OP_ASET2_I,
    VM_OP_ASET2_F,
    VM_OP_AGETN,
    VM_OP_ASETN,
    VM_OP_APTRN,
    VM_OP_PIN_ARRAY,

    // Pointer-offset record member ops
    VM_OP_PTR_ADD,
    VM_OP_PTR_IDX1,
    VM_OP_PTR_IDXN,
    VM_OP_PTR_LOAD_I,
    VM_OP_PTR_LOAD_F,
    VM_OP_PTR_LOAD_S,
    VM_OP_PTR_STORE_I,
    VM_OP_PTR_STORE_F,
    VM_OP_PTR_STORE_S,

    // Control flow
    VM_OP_JMP,
    VM_OP_JZ_I,
    VM_OP_JNZ_I,
    VM_OP_JZ_F,
    VM_OP_JNZ_F,
    VM_OP_JZ_DYN,
    VM_OP_JNZ_DYN,
    VM_OP_GOSUB,
    VM_OP_RETURN,
    VM_OP_IRETURN,

    // Loops
    VM_OP_FOR_INIT,
    VM_OP_FOR_INIT_PTR,
    VM_OP_FOR_NEXT,
    VM_OP_FOR_EXIT,

    // SELECT CASE
    VM_OP_SELECT_PUSH,
    VM_OP_SELECT_POP,
    VM_OP_CASE_EQ,
    VM_OP_CASE_RANGE,
    VM_OP_CASE_CMP,

    // User SUB/FUNCTION call & return
    VM_OP_CALL_ARG_VAL,
    VM_OP_CALL_ARG_REF,
    VM_OP_CALL_FAST,
    VM_OP_CALL_VARTBL,
    VM_OP_RET_SUB,

    // Built-in functions & legacy bridges
    VM_OP_BUILTIN,
    VM_OP_LEGACY_FUN,
    VM_OP_LEGACY_CMD
};

enum McpVmDynOp {
    VM_DYN_ADD = 0,
    VM_DYN_SUB,
    VM_DYN_MUL,
    VM_DYN_DIV,
    VM_DYN_IDIV,
    VM_DYN_MOD,
    VM_DYN_POW,
    VM_DYN_AND,
    VM_DYN_OR,
    VM_DYN_XOR,
    VM_DYN_SHL,
    VM_DYN_SHR,
    VM_DYN_EQ,
    VM_DYN_NE,
    VM_DYN_LT,
    VM_DYN_LE,
    VM_DYN_GT,
    VM_DYN_GE
};

enum McpVmBuiltin {
    VM_BI_ABS = 0,
    VM_BI_SGN,
    VM_BI_INT,
    VM_BI_FIX,
    VM_BI_CINT,
    VM_BI_SQR,
    VM_BI_SIN,
    VM_BI_COS,
    VM_BI_TAN,
    VM_BI_MIN2,
    VM_BI_MAX2,
    VM_BI_PI,
    VM_BI_TIMER,
    VM_BI_KEYDOWN,
    VM_BI_LEN,
    VM_BI_ASC,
    VM_BI_CHR,
    VM_BI_LEFT,
    VM_BI_RIGHT,
    VM_BI_MID,
    VM_BI_RGB,
    VM_BI_LLEN,
    VM_BI_LGETBYTE,
    VM_BI_PEEK_BYTE,
    VM_BI_PEEK_SHORT,
    VM_BI_PEEK_WORD,
    VM_BI_PEEK_INT,
    VM_BI_PEEK_FLOAT
};

enum {
    VM_VAR_GLOBAL      = 1u << 0,
    VM_VAR_MAY_LOCAL   = 1u << 1,
    VM_VAR_IS_STR      = 1u << 2,
    VM_VAR_IS_ARRAY    = 1u << 3,
    VM_VAR_IS_RECORD   = 1u << 4,
    VM_VAR_CREATE      = 1u << 5
};

enum {
    MCP_VM_MAX_CODE        = 49152,
    MCP_VM_MAX_CONSTS      = 12288,
    MCP_VM_MAX_STRPOOL     = 32768,
    MCP_VM_MAX_VARS        = 4096,
    MCP_VM_MAX_ARRDIMS     = 1024,
    MCP_VM_MAX_SPANS       = 12288,
    MCP_VM_MAX_LINES       = 8192,
    MCP_VM_MAX_LEGACY      = 4096,
    MCP_VM_MAX_LEGACY_FUNS = 2048,
    MCP_VM_MAX_FOR_DESCS   = 1024,
    MCP_VM_MAX_LOCALS_POOL = 2048,
    MCP_VM_MAX_CALL_ARGS   = 16,
    MCP_VM_MAX_FAST_LOCALS = 32
};

typedef struct {
    void *ptr;
    void *data_ptr;
    uint32_t epoch;
    uint16_t slot;
    uint8_t flags;
    uint8_t resolved_type;
    uint8_t bucket;
    uint8_t name_len;
    uint8_t max_len;
    uint8_t ndims;
    int32_t dim0_span;
    int32_t stride1;
    short dims[MAXDIM];
    uint16_t elem_size;
    uint16_t name_off;
} McpVmVar;

typedef struct {
    uint16_t stride;
    uint8_t ndims;
    uint8_t pad;
    short upper[MAXDIM];
} McpVmArrDim;

typedef struct {
    uint32_t stmt_off;
    uint16_t pc_start;
    uint16_t pc_end;
    uint16_t line_idx;
    uint16_t rout_id;
} McpVmSpan;

typedef struct {
    uint32_t stmt_off;
    uint32_t cmd_off;
    uint32_t next_off;
    uint16_t cmd_idx;
    uint16_t sub_idx;
} McpLegacyStmt;

typedef struct {
    uint32_t ep_off;
    uint16_t tok_idx;
    uint16_t arg_len;
} McpLegacyFun;

typedef struct {
    uint16_t var_id;
    uint16_t back_pc;
    uint16_t skip_pc;
    uint16_t next_pc;
    uint8_t is_fast_local;
    uint8_t is_float;
    uint8_t has_step;
    uint8_t step_is_one;
} McpVmForDesc;

typedef struct {
    char name[MAXVARLEN + 1];
    uint8_t name_len;
    uint8_t bucket;
    uint8_t type;
    uint8_t is_array;
    uint8_t record_type;
    uint8_t is_param;
} McpVmLocalDesc;

typedef struct {
    uint32_t header_off;
    uint32_t body_off;
    uint32_t end_off;
    uint16_t entry_pc;
    uint16_t end_pc;
    uint16_t local_start;
    uint8_t param_count;
    uint8_t local_count;
    uint8_t is_fun;
    uint8_t tier_fast;
    uint8_t return_type;
    uint8_t return_record;
    uint8_t return_size;
    uint8_t has_legacy;
} McpVmRoutine;

typedef struct {
    McpVmInsn code[MCP_VM_MAX_CODE];
    uint32_t consts[MCP_VM_MAX_CONSTS];
    char strpool[MCP_VM_MAX_STRPOOL];
    McpVmVar vars[MCP_VM_MAX_VARS];
    char var_names[MCP_VM_MAX_STRPOOL];
    McpVmArrDim arrdims[MCP_VM_MAX_ARRDIMS];
    McpVmSpan spans[MCP_VM_MAX_SPANS];
    uint16_t span_by_stmt[MCP_VM_MAX_SPANS];
    uint32_t lines[MCP_VM_MAX_LINES];
    McpLegacyStmt legacy[MCP_VM_MAX_LEGACY];
    McpLegacyFun legacy_funs[MCP_VM_MAX_LEGACY_FUNS];
    McpVmForDesc for_descs[MCP_VM_MAX_FOR_DESCS];
    McpVmLocalDesc locals_pool[MCP_VM_MAX_LOCALS_POOL];
    McpVmRoutine routines[MAXSUBFUN];
    uint32_t compile_gen;
    uint16_t code_len;
    uint16_t consts_len;
    uint16_t strpool_len;
    uint16_t vars_len;
    uint16_t var_names_len;
    uint16_t arrdims_len;
    uint16_t spans_len;
    uint16_t lines_len;
    uint16_t legacy_len;
    uint16_t legacy_funs_len;
    uint16_t for_descs_len;
    uint16_t locals_pool_len;
    uint16_t routines_len;
    bool compiled;
    bool failed;
} McpAotProgram;

extern McpAotProgram McpAot;

void McpCompileProgram(void);
void McpRunProgram(char *entry_pc);
void McpSyncVmCurrentLinePtr(void);
int McpVmArrayInUse(int slot);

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
extern uint32_t McpGlobalVersions[];
extern uint32_t McpGlobalEpoch;
int McpFindVariableSlot(const char *name, unsigned bucket);
void McpTrackArrayAccess(int slot);
void McpReferenceVariableSlot(const struct s_vartbl *var, int slot);
void McpEnterVmErrorGuard(jmp_buf *target, jmp_buf **prev);
void McpRestoreVmErrorGuard(jmp_buf *prev);
void *McpFindOrCreateFastVar(McpVmVar *v, int is_write, int is_create, int expected_type);
#endif

#endif
