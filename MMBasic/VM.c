#include "../Version.h"
#include "Bytecode.h"

#if defined(MCP) && defined(MCP_BYTECODE)

/* Bytecode is private to a running interpreter. The source offsets remain the
   addresses used by labels, error reporting, interrupts, and native commands. */
enum { STATEMENT_SLOTS = 1024, JUMP_SLOTS = 128 };

static struct {
    const char *source;
    struct McpVmStatement instruction;
} statements[STATEMENT_SLOTS];

static struct {
    const char *source;
    char *destination;
} jumps[JUMP_SLOTS];

void McpVmJump(char *operand)
{
    if (isnamestart((unsigned char)*operand)) {
        uintptr_t offset = (uintptr_t)operand - (uintptr_t)ProgMemory;
        unsigned index = (offset ^ (offset >> 7)) & (JUMP_SLOTS - 1);
        if (offset < PROG_FLASH_SIZE && jumps[index].source == operand) {
            nextstmt = jumps[index].destination;
        } else {
            nextstmt = findlabel(operand);
            if (offset < PROG_FLASH_SIZE) {
                jumps[index].destination = nextstmt;
                jumps[index].source = operand;
            }
        }
    } else nextstmt = findline(getinteger(operand), true);
    IgnorePIN = false;
}

static void compile_command(struct McpVmStatement *instruction, char *text)
{
    int token = (unsigned char)*text;
    if (!token || token == '\'') {
        instruction->opcode = MCP_VM_SKIP;
    } else if (commandtype(token) & T_CMD) {
        void (*command)(void) = commandfunction(token);
        instruction->opcode = command == cmd_goto ? MCP_VM_JUMP :
                              command == cmd_gosub ? MCP_VM_GOSUB : MCP_VM_COMMAND;
        instruction->id = token;
        instruction->operand = text + 1;
        skipspace(instruction->operand);
        if (command == cmd_next && (!*instruction->operand || *instruction->operand == '\''))
            instruction->opcode = MCP_VM_NEXT;
    } else if (isnamestart((unsigned char)token)) {
        int sub = FindSubFun(text, false);
        if (sub < 0) instruction->opcode = MCP_VM_UNKNOWN;
        else {
            instruction->opcode = MCP_VM_SUB;
            instruction->id = sub;
            instruction->operand = text;
        }
    } else {
        instruction->opcode = MCP_VM_INVALID;
        instruction->id = token;
    }
}

struct McpVmStatement McpVmFetch(char *source)
{
    uintptr_t offset = (uintptr_t)source - (uintptr_t)ProgMemory;
    unsigned index = (offset ^ (offset >> 10)) & (STATEMENT_SLOTS - 1);
    bool stored = offset < PROG_FLASH_SIZE;
    if (stored && statements[index].source == source) return statements[index].instruction;

    struct McpVmStatement instruction = {0};
    char *p = source;
    if (*p == 0) p++;
    if (*p == T_NEWLINE) instruction.line = p++;
    if (*p == T_LINENBR) p += 3;
    skipspace(p);
    if (*p == T_LABEL) {
        p += (unsigned char)p[1] + 2;
        skipspace(p);
    }
    instruction.next = p;
    skipelement(instruction.next);
    compile_command(&instruction, p);
    if (stored) {
        statements[index].instruction = instruction;
        statements[index].source = source;
    }
    return instruction;
}

void McpVmDispatch(const struct McpVmStatement *instruction, bool inline_command)
{
    targ = T_CMD;
    switch (instruction->opcode) {
    case MCP_VM_COMMAND:
        cmdtoken = instruction->id;
        cmdline = instruction->operand;
        if (inline_command && (commandfunction(cmdtoken) == cmd_do ||
                               commandfunction(cmdtoken) == cmd_for))
            error("Invalid inside THEN ... ELSE");
        commandfunction(cmdtoken)();
        break;
    case MCP_VM_JUMP: case MCP_VM_GOSUB:
        cmdtoken = instruction->id;
        cmdline = instruction->operand;
        if (instruction->opcode == MCP_VM_GOSUB) McpGosubFrame();
        McpVmJump(instruction->operand);
        break;
    case MCP_VM_NEXT:
        cmdtoken = instruction->id;
        cmdline = instruction->operand;
        McpVmNext();
        break;
    case MCP_VM_SUB:
        DefinedSubFun(false, instruction->operand, instruction->id, NULL, NULL, NULL, NULL);
        break;
    case MCP_VM_INVALID:
        if (inline_command) error("Invalid character");
        else error("Invalid character: @", (int)instruction->id);
        break;
    case MCP_VM_UNKNOWN:
        error("Unknown command");
        break;
    case MCP_VM_SKIP:
        if (inline_command) error("Invalid character");
        break;
    }
}

void McpVmInline(char *text)
{
    struct McpVmStatement instruction = {0};
    skipspace(text);
    compile_command(&instruction, text);
    McpVmDispatch(&instruction, true);
}

enum {
    EXPRESSION_SLOTS = 512, EXPRESSION_CODE = 4096, EXPRESSION_TEXT = 8192
};

enum opcode {
    VM_INTEGER, VM_NUMBER, VM_STRING, VM_VARIABLE, VM_BUILTIN, VM_FUNCTION,
    VM_BINARY, VM_NEGATE, VM_NOT, VM_ERROR
};

enum expression_error {
    VM_SYNTAX, VM_BRACKET, VM_CLOSE_GROUP, VM_TYPE_PREFIX, VM_NUMBER_RANGE, VM_RECORD_MEMBER
};

struct operation {
    union {
        MMFLOAT f;
        MMINT i;
        uint16_t offset;
    } value;
    uint16_t argument;
    uint8_t opcode, token;
};

struct vm_value {
    union {
        MMFLOAT f;
        MMINT i;
        char *s;
    } value;
    uint8_t type;
};

struct expression {
    const char *source;
    uint32_t hash;
    uint16_t code, count, text, bytes, end, stack;
    bool reentrant, seeded;
};

static struct expression expressions[EXPRESSION_SLOTS];
static struct operation expression_code[EXPRESSION_CODE];
static char expression_text[EXPRESSION_TEXT];
static unsigned code_used, text_used;

void McpResetVm(void)
{
    memset(statements, 0, sizeof statements);
    memset(jumps, 0, sizeof jumps);
    memset(expressions, 0, sizeof expressions);
    code_used = text_used = 0;
    McpClearBytecode();
}

struct compiler {
    struct operation *code;
    char *source;
    unsigned count, depth, stack;
    bool reentrant;
};

static void emit(struct compiler *compiler, struct operation op, int stack_change)
{
    if (compiler->count == STRINGSIZE) error("Expression is too complex");
    compiler->code[compiler->count++] = op;
    compiler->depth += stack_change;
    if (compiler->depth > compiler->stack) compiler->stack = compiler->depth;
}

static bool fail(struct compiler *compiler, enum expression_error failure)
{
    emit(compiler, (struct operation){.opcode = VM_ERROR, .argument = failure}, 0);
    return false;
}

static bool digit(char c)
{
    return c >= '0' && c <= '9';
}

static char *name_end(char *p)
{
    do p++; while (isalpha((unsigned char)*p) || digit(*p) || *p == '_');
    if (*p == '$' || *p == '%' || *p == '!') p++;
    return p;
}

static char *reference_end(char *p)
{
    char *tail = p;
    do {
        if (isnamestart((unsigned char)*tail)) p = name_end(tail);
        else p = tail;
        char *bracket = p;
        skipspace(bracket);
        if (*bracket == '(') {
            p = McpFindCloseBracket(bracket);
            if (!p) return NULL;
            p++;
        }
        if (*p != '.') break;
        tail = ++p;
    } while (*tail == '.' || isnamestart((unsigned char)*tail));
    return p;
}

static bool number_constant(struct compiler *compiler, char **cursor)
{
    char *p = *cursor;
    int saved_errno = errno;
    struct operation op = {.opcode = VM_INTEGER};
    if (*p == '&') {
        enum McpIntegerStatus status = McpDecodeBasedInteger(&p, &op.value.i);
        if (status != MCP_INTEGER_OK)
            return fail(compiler, status == MCP_INTEGER_PREFIX ? VM_TYPE_PREFIX : VM_NUMBER_RANGE);
    } else {
        char decimal[21];
        unsigned n = 0;
        bool real = false;
        if (tokenfunction(*p) == op_add) {
            decimal[n++] = '+';
            p++;
        } else if (tokenfunction(*p) == op_subtract) {
            decimal[n++] = '-';
            p++;
            skipspace(p);
        } else {
            real = *p == '.';
            decimal[n++] = *p++;
        }
        while (n < sizeof(decimal) - 1 && (digit(*p) || *p == 'e' || *p == 'E' ||
                                          *p == '-' || *p == '+' || *p == '.')) {
            real |= *p == '.' || *p == 'e' || *p == 'E';
            decimal[n++] = *p++;
        }
        decimal[n] = 0;
        bool range_error = false;
        if (real) {
            op.opcode = VM_NUMBER;
            op.value.f = McpParseFloat(decimal, NULL);
        } else {
            errno = 0;
            op.value.i = strtol(decimal, NULL, 10);
            range_error = errno == ERANGE;
        }
        errno = saved_errno;
        if (range_error) return fail(compiler, VM_NUMBER_RANGE);
    }
    emit(compiler, op, 1);
    *cursor = p;
    return true;
}

static bool compile_expression(struct compiler *compiler, char **cursor, int precedence);

static bool compile_operand(struct compiler *compiler, char **cursor)
{
    char *p = *cursor;
    skipspace(p);
    int type = tokentype(*p);
    void (*operation)(void) = type ? tokenfunction(*p) : NULL;
    char *after_sign = p + (*p != 0);
    skipspace(after_sign);
    if (operation == op_not || (operation == op_subtract && !digit(*after_sign) && *after_sign != '.')) {
        *cursor = p + 1;
        if (!compile_operand(compiler, cursor)) return false;
        emit(compiler, (struct operation){.opcode = operation == op_not ? VM_NOT : VM_NEGATE}, 0);
        return true;
    }

    struct operation op = {.value.offset = p - compiler->source};
    if (type & (T_FUN | T_FNA)) {
        op.opcode = VM_BUILTIN;
        op.token = *p;
        if (type & T_FUN) {
            char *end = McpFindCloseBracket(p);
            if (!end) return fail(compiler, VM_BRACKET);
            op.argument = end - p - 1;
            p = end;
        }
        p++;
        compiler->reentrant = true;
    } else if (*p == '(') {
        p++;
        if (!compile_expression(compiler, &p, INT_MAX)) return false;
        if (*p != ')') return fail(compiler, VM_CLOSE_GROUP);
        *cursor = p + 1;
        return true;
    } else if (isnamestart((unsigned char)*p)) {
        char *after = name_end(p);
        int routine = *after == '(' ? FindSubFun(p, true) : -1;
        if (routine >= 0) {
            char *end = McpFindCloseBracket(after);
            if (!end) return fail(compiler, VM_BRACKET);
            op.opcode = VM_FUNCTION;
            op.argument = routine;
            p = end + 1;
        } else {
            op.opcode = VM_VARIABLE;
            p = *after == '(' || *after == '.' || *after == ' ' ? reference_end(p) : after;
            if (!p) return fail(compiler, VM_BRACKET);
        }
        compiler->reentrant |= routine >= 0 || *after == '(' || *after == '.' || *after == ' ';
        if (routine >= 0 && *p == '.') {
            emit(compiler, op, 1);
            return fail(compiler, VM_RECORD_MEMBER);
        }
    } else if (*p == '"') {
        char *end = strchr(p + 1, '"');
        if (!end) return fail(compiler, VM_SYNTAX);
        op.opcode = VM_STRING;
        op.argument = end - p - 1;
        p = end + 1;
    } else if (*p == '&' || digit(*p) || *p == '.' || *p == '-' || *p == '+' ||
               operation == op_add || operation == op_subtract) {
        *cursor = p;
        return number_constant(compiler, cursor);
    } else {
        return fail(compiler, VM_SYNTAX);
    }
    emit(compiler, op, 1);
    *cursor = p;
    return true;
}

static bool compile_operators(struct compiler *compiler, char **cursor, int precedence)
{
    char *p = *cursor;
    skipspace(p);
    while (tokentype(*p) & T_OPER) {
        unsigned token = *p;
        int priority = tokentbl[token - C_BASETOKEN].precedence;
        if (priority > precedence) break;
        p++;
        if (!compile_expression(compiler, &p, priority - 1)) return false;
        emit(compiler, (struct operation){.opcode = VM_BINARY, .token = token}, -1);
    }
    *cursor = p;
    return true;
}

static bool compile_expression(struct compiler *compiler, char **cursor, int precedence)
{
    return compile_operand(compiler, cursor) && compile_operators(compiler, cursor, precedence);
}

static struct vm_value result(int type, MMFLOAT f, MMINT i, char *s)
{
    if (type & T_NBR) return (struct vm_value){.value.f = f, .type = type};
    if (type & T_INT) return (struct vm_value){.value.i = i, .type = type};
    return (struct vm_value){.value.s = s, .type = type};
}

static void binary(int token, struct vm_value *left, const struct vm_value *right)
{
    int a = TypeMask(left->type), b = TypeMask(right->type);
    if ((a == T_STR) != (b == T_STR)) error("Incompatible types in expression");
    if (!a || !b) error("Invalid operator");
    unsigned types = tokentype(token);
    unsigned numeric = types & (T_NBR | T_INT);
    if (a == T_STR) {
        targ = T_STR;
        sarg1 = left->value.s;
        sarg2 = right->value.s;
    } else if (numeric == T_NBR || (numeric != T_INT && (a == T_NBR || b == T_NBR))) {
        targ = T_NBR;
        farg1 = a == T_NBR ? left->value.f : (MMFLOAT)left->value.i;
        farg2 = b == T_NBR ? right->value.f : (MMFLOAT)right->value.i;
    } else {
        targ = T_INT;
        iarg1 = a == T_INT ? left->value.i : FloatToInteger(left->value.f);
        iarg2 = b == T_INT ? right->value.i : FloatToInteger(right->value.f);
    }
    if (!(types & targ)) error("Invalid operator");
    tokenfunction(token)();
    *left = result(targ, fret, iret, sret);
}

static struct vm_value run(const struct operation *code, unsigned count, unsigned depth, char *text,
                           const struct vm_value *seed)
{
    struct vm_value stack[depth];
    struct vm_value *top = stack;
    if (seed) *top++ = *seed;
    for (const struct operation *end = code + count; code != end; code++) {
        switch (code->opcode) {
        case VM_INTEGER:
            *top++ = (struct vm_value){.value.i = code->value.i, .type = T_INT};
            break;
        case VM_NUMBER:
            *top++ = (struct vm_value){.value.f = code->value.f, .type = T_NBR};
            break;
        case VM_STRING: {
            char *s = GetTempStrMemory();
            s[0] = code->argument;
            memcpy(s + 1, text + code->value.offset + 1, code->argument);
            *top++ = (struct vm_value){.value.s = s, .type = T_STR};
            break;
        }
        case VM_VARIABLE: {
            char *value = findvar(text + code->value.offset, V_FIND);
            int type = TypeMask(FoundType);
            if (type == T_INT) *top++ = (struct vm_value){.value.i = *(MMINT *)value, .type = T_INT};
            else if (type == T_NBR) *top++ = (struct vm_value){.value.f = *(MMFLOAT *)value, .type = T_NBR};
            else *top++ = (struct vm_value){.value.s = value, .type = T_STR};
            break;
        }
        case VM_BUILTIN: {
            int type = tokentype(code->token);
            if (type & T_FUN) {
                ep = GetTempStrMemory();
                memcpy(ep, text + code->value.offset + 1, code->argument);
                ep[code->argument] = 0;
            }
            int allowed = targ = TypeMask(type);
            tokenfunction(code->token)();
            if (!(allowed & targ)) error("Internal fault (sorry)");
            *top++ = result(targ, fret, iret, sret);
            break;
        }
        case VM_FUNCTION: {
            MMFLOAT f = 0;
            MMINT i = 0;
            char *s = NULL, *line = CurrentLinePtr;
            int type;
            DefinedSubFun(true, text + code->value.offset, code->argument, &f, &i, &s, &type);
            CurrentLinePtr = line;
            *top++ = result(type, f, i, s);
            break;
        }
        case VM_BINARY:
            top--;
            binary(code->token, top - 1, top);
            break;
        case VM_NEGATE: case VM_NOT:
            if (top[-1].type & T_NBR)
                top[-1].value.f = code->opcode == VM_NOT ? top[-1].value.f == 0 : -top[-1].value.f;
            else if (top[-1].type & T_INT)
                top[-1].value.i = code->opcode == VM_NOT ? top[-1].value.i == 0 : (MMINT)(0u - (MMUINT)top[-1].value.i);
            else error("Expected a number");
            break;
        case VM_ERROR: {
            static char *const messages[] = {
                "Syntax", "Expected closing bracket", "No closing bracket", "Type prefix",
                "Number too large", "Assign a structure result before selecting a member"
            };
            error(messages[code->argument]);
            break;
        }
        }
    }
    return stack[0];
}

static void compile_into_cache(struct expression *entry, char *source, unsigned bytes, uint32_t hash,
                               bool seeded)
{
    struct operation code[STRINGSIZE];
    struct compiler compiler = {.code = code, .source = source, .depth = seeded, .stack = seeded};
    char *end = source;
    if (seeded) compile_operators(&compiler, &end, INT_MAX);
    else compile_expression(&compiler, &end, INT_MAX);
    if (code_used + compiler.count > EXPRESSION_CODE || text_used + bytes > EXPRESSION_TEXT) {
        memset(expressions, 0, sizeof expressions);
        code_used = text_used = 0;
    }
    *entry = (struct expression){.source = bytes ? NULL : source, .hash = hash, .code = code_used,
        .count = compiler.count, .text = text_used, .bytes = bytes,
        .end = end - source, .stack = compiler.stack ? compiler.stack : 1,
        .reentrant = compiler.reentrant, .seeded = seeded};
    memcpy(expression_code + code_used, code, compiler.count * sizeof(*code));
    memcpy(expression_text + text_used, source, bytes);
    code_used += compiler.count;
    text_used += bytes;
}

static struct vm_value run_reentrant(const struct expression *entry, char *source,
                                     const struct vm_value *seed)
{
    // Native functions and array subscripts can execute more BASIC or replace
    // the program. Keep the active instructions off the replaceable cache.
    struct operation code[entry->count];
    memcpy(code, expression_code + entry->code, sizeof code);
    return run(code, entry->count, entry->stack, source, seed);
}

static struct vm_value evaluate_bytecode(char **text, const struct vm_value *seed)
{
    char *source = *text;
    uintptr_t offset = (uintptr_t)source - (uintptr_t)ProgMemory;
    uint32_t hash = offset;
    unsigned bytes = 0;
    if (offset >= PROG_FLASH_SIZE) {
        hash = 0;
        do {
            hash = hash * 33u + (unsigned char)source[bytes];
        } while (source[bytes++]);
        if (bytes > EXPRESSION_TEXT) error("Expression is too complex");
    }
    unsigned index = (hash ^ (hash >> 9) ^ (seed ? 311u : 0)) & (EXPRESSION_SLOTS - 1);
    struct expression *entry = &expressions[index];
    if (!entry->count || entry->seeded != (seed != NULL) ||
        (bytes ? entry->bytes != bytes || entry->hash != hash ||
                 memcmp(expression_text + entry->text, source, bytes) : entry->source != source))
        compile_into_cache(entry, source, bytes, hash, seed != NULL);
    *text = source + entry->end;
    if (entry->reentrant) return run_reentrant(entry, source, seed);
    return run(expression_code + entry->code, entry->count, entry->stack, source, seed);
}

char *McpVmEvaluateCase(char *text, int type, MMFLOAT f, MMINT i, char *s, MMINT *match)
{
    struct vm_value seed = result(type, f, i, s);
    struct vm_value value = evaluate_bytecode(&text, &seed);
    if (!(value.type & T_INT)) error("Syntax");
    *match = value.value.i;
    return text;
}

char *McpVmEvaluate(char *source, MMFLOAT *f, MMINT *i, char **s, int *type)
{
    struct vm_value value = evaluate_bytecode(&source, NULL);
    *type = value.type;
    *s = NULL;
    if (value.type & T_INT) *i = value.value.i;
    else if (value.type & T_NBR) *f = value.value.f;
    else *s = value.value.s;
    return source;
}

#endif
