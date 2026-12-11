#include "../Version.h"
#include "Bytecode.h"

#if defined(MCP) && defined(MCP_BYTECODE)

enum {
    CACHE_SIZE = 2048,
    CODE_SIZE = 6144,
    MAX_INSTRUCTIONS = 48,
    MAX_NESTING = 16
};

enum {
    BC_END, BC_INTEGER,
    BC_LOAD_SCALAR, BC_LOAD_VECTOR, BC_LOAD_MATRIX,
    BC_ADDRESS_SCALAR, BC_ADDRESS_VECTOR, BC_ADDRESS_MATRIX,
    BC_BINARY, BC_DIVIDE, BC_INT_BINARY, BC_INT_DIVIDE, BC_REMAINDER, BC_SHIFT,
    BC_NEGATE, BC_NOT, BC_ROUND, BC_FLOOR, BC_TRUNCATE, BC_ABS
};

struct instruction {
    union {
        char *name;
        MMINT integer;
        void (*operator)(void);
    } operand;
    uint32_t version;
    uint16_t slot, var_offset;
    uint8_t opcode, suffix, bucket, level;
};

_Static_assert((MAXVARS - 1) * sizeof(struct s_vartbl) <= UINT16_MAX,
               "Variable slot offset does not fit in a numeric instruction");

enum { MCP_BC_EXPRESSION, MCP_BC_ASSIGNMENT, MCP_BC_CONDITION };

struct entry {
    char *start, *end;
    uint16_t offset;
    uint8_t length, use, delimiter;
};

struct compiler {
    struct instruction code[MAX_INSTRUCTIONS + 1]; // Reserve a slot for BC_END.
    unsigned length;
};

struct value {
    union {
        MMINT i;
        MMFLOAT f;
    } number;
    int type;
};

static struct entry cache[CACHE_SIZE];
static struct instruction code[CODE_SIZE];
static unsigned used;

void McpClearBytecode(void)
{
    memset(cache, 0, sizeof(cache));
    used = 0;
}

static struct instruction *emit(struct compiler *compiler, unsigned opcode)
{
    if (compiler->length == MAX_INSTRUCTIONS) return NULL;
    struct instruction *ins = &compiler->code[compiler->length++];
    *ins = (struct instruction){ .opcode = opcode, .level = UINT8_MAX };
    return ins;
}

static bool compile_expression(struct compiler *compiler, char **text, int precedence, unsigned depth);

static bool compile_variable(struct compiler *compiler, char **text, unsigned depth, bool target)
{
    char *name = *text;
    char *p = name + 1;
    while (isalnum((unsigned char)*p) || *p == '_') p++;
    unsigned length = p - name;
    if (length > MAXVARLEN) return false;
    unsigned suffix = *p == '%' ? T_INT : *p == '!' ? T_NBR : 0;
    if (suffix) p++;

    unsigned dimensions = 0;
    if (*p == '(') {
        if (!target && FindSubFun(name, true) >= 0) return false;
        do {
            p++;
            if (!compile_expression(compiler, &p, INT_MAX, depth + 1)) return false;
            dimensions++;
        } while (*p == ',' && dimensions < 2);
        if (*p != ')') return false;
        p++;
    }
    if (*p == '.' || *p == '$') return false;

    struct instruction *ins = emit(compiler, (target ? BC_ADDRESS_SCALAR : BC_LOAD_SCALAR) + dimensions);
    if (!ins) return false;
    ins->operand.name = name;
    ins->suffix = suffix;
    ins->bucket = McpVariableBucket(name, length);
    *text = p;
    return true;
}

static bool compile_atom(struct compiler *compiler, char **text, unsigned depth)
{
    if (depth == MAX_NESTING) return false;
    char *p = *text;
    skipspace(p);
    void (*handler)(void) = tokentype(*p) ? tokenfunction(*p) : NULL;

    if (handler == op_subtract || handler == op_not) {
        // Handle signed integer literals together, including -2147483648.
        char *operand = p + 1;
        skipspace(operand);
        if (handler == op_not || !isdigit((unsigned char)*operand)) {
            if (!compile_atom(compiler, &operand, depth + 1) ||
                !emit(compiler, handler == op_not ? BC_NOT : BC_NEGATE)) return false;
            *text = operand;
            return true;
        }
    }

    if (isdigit((unsigned char)*p) || handler == op_subtract || handler == op_add) {
        bool negative = handler == op_subtract;
        if (negative) {
            p++;
            skipspace(p);
        } else if (handler == op_add) p++;
        if (!isdigit((unsigned char)*p)) return false;
        uint32_t magnitude = 0;
        uint32_t limit = (uint32_t)INT32_MAX + negative;
        unsigned digits = 0;
        do {
            unsigned digit = *p++ - '0';
            if (++digits > (negative || handler == op_add ? 19 : 20) ||
                magnitude > (limit - digit) / 10) return false;
            magnitude = 10 * magnitude + digit;
        } while (isdigit((unsigned char)*p));
        // Leave other literal formats and malformed input to the regular parser.
        if (*p == '.' || *p == 'e' || *p == 'E' || *p == '-' || *p == '+') return false;
        struct instruction *ins = emit(compiler, BC_INTEGER);
        if (!ins) return false;
        ins->operand.integer = (MMINT)(negative ? 0u - magnitude : magnitude);
    } else if (isnamestart((unsigned char)*p)) {
        if (!compile_variable(compiler, &p, depth, false)) return false;
    } else {
        unsigned opcode = handler == fun_cint ? BC_ROUND : handler == fun_int ? BC_FLOOR :
                          handler == fun_fix ? BC_TRUNCATE : handler == fun_abs ? BC_ABS : 0;
        if (*p != '(' && !opcode) return false;
        p++;
        if (!compile_expression(compiler, &p, INT_MAX, depth + 1) || *p++ != ')')
            return false;
        if (opcode && !emit(compiler, opcode)) return false;
    }
    *text = p;
    return true;
}

static unsigned binary_opcode(const struct s_tokentbl *op)
{
    if (op->fptr == op_div) return BC_DIVIDE;
    if (op->fptr == op_divint) return BC_INT_DIVIDE;
    if (op->fptr == op_mod) return BC_REMAINDER;
    if (op->fptr == op_shiftleft || op->fptr == op_shiftright) return BC_SHIFT;
    return (op->type & T_NBR) ? BC_BINARY : BC_INT_BINARY;
}

static bool compile_expression(struct compiler *compiler, char **text, int precedence, unsigned depth)
{
    if (!compile_atom(compiler, text, depth)) return false;
    char *p = *text;
    skipspace(p);
    while (tokentype(*p) & T_OPER) {
        unsigned token = *p;
        const struct s_tokentbl *op = &tokentbl[token - C_BASETOKEN];
        if (op->precedence > precedence) break;
        if (op->fptr == op_not || op->fptr == op_exp) return false;
        p++;
        if (!compile_expression(compiler, &p, op->precedence - 1, depth + 1)) return false;
        struct instruction *ins = emit(compiler, binary_opcode(op));
        if (!ins) return false;
        ins->operand.operator = op->fptr;
    }
    *text = p;
    return true;
}

static struct entry *lookup(char *text, unsigned use, unsigned delimiter)
{
    uintptr_t offset = (uintptr_t)text - (uintptr_t)ProgMemory;
    if (offset >= PROG_FLASH_SIZE || (unsigned)LocalIndex >= UINT8_MAX) return NULL;
    unsigned index = (offset ^ (offset >> 11) ^ use * 641u) & (CACHE_SIZE - 1);
    struct entry *entry = &cache[index];
    if (entry->start == text && entry->use == use && entry->delimiter == delimiter)
        return entry->length ? entry : NULL;

    struct compiler compiler;
    compiler.length = 0;  // emit() initializes each instruction before it is read.
    char *end = text;
    bool compiled;
    if (use == MCP_BC_ASSIGNMENT) {
        skipspace(end);
        compiled = isnamestart((unsigned char)*end) && compile_variable(&compiler, &end, 0, true);
        if (compiled) skipspace(end);
    } else {
        compiled = compile_expression(&compiler, &end, INT_MAX, 0);
    }
    if (compiled) {
        if (use == MCP_BC_EXPRESSION)
            compiled = *end == 0 || *end == ',' || *end == ')' || *end == '\'';
        else if (delimiter)
            compiled = *end == delimiter;
        else
            compiled = *end == 0 || *end == '\'';
    }
    if (!compiled) {
        *entry = (struct entry){ .start = text, .use = use, .delimiter = delimiter };
        return NULL;
    }
    // An assignment's address instruction returns directly.
    if (use != MCP_BC_ASSIGNMENT)
        compiler.code[compiler.length++] = (struct instruction){ .opcode = BC_END };
    if (used + compiler.length > CODE_SIZE) McpClearBytecode();
    *entry = (struct entry){ .start = text, .end = end, .offset = used,
                            .length = compiler.length, .use = use, .delimiter = delimiter };
    memcpy(code + used, compiler.code, compiler.length * sizeof(*code));
    used += compiler.length;
    return entry;
}

// A speculative evaluation must leave diagnostics to the normal interpreter.
static bool as_integer(struct value value, MMINT *out)
{
    if (value.type == T_INT) {
        *out = value.number.i;
        return true;
    }
    MMFLOAT number = value.number.f;
    if (!(number >= -0x1p31f && number < 0x1p31f)) return false;
    *out = FloatToInteger(number);
    return true;
}

static MMFLOAT as_float(struct value value)
{
    return value.type == T_NBR ? value.number.f : (MMFLOAT)value.number.i;
}

static bool __attribute__((noinline)) rebind_variable(struct instruction *ins, uint32_t version)
{
    int slot = McpFindVariableSlot(ins->operand.name, ins->bucket);
    if (slot < 0) return false;
    ins->slot = slot;
    ins->var_offset = slot * sizeof(*vartbl);
    ins->level = LocalIndex;
    ins->version = version;
    return true;
}

static inline __attribute__((always_inline)) const struct s_vartbl *bind_variable(struct instruction *ins)
{
    uint32_t version = McpVariableVersions[ins->bucket];
    if ((ins->version != version || ins->level != (uint8_t)LocalIndex) &&
        !rebind_variable(ins, version)) return NULL;
    const struct s_vartbl *var = (const void *)((const char *)vartbl + ins->var_offset);
    unsigned type = var->type;
    if (!(type & (T_NBR | T_INT)) || type & (T_RECORD | T_PTR) ||
        !(type & (ins->suffix ? ins->suffix : DefaultType | T_IMPLIED)))
        return NULL;
    return var;
}

static bool array_index(struct value value, int bound, MMUINT *index)
{
    MMINT subscript;
    if (!as_integer(value, &subscript)) return false;
    *index = (MMUINT)subscript - OptionBase;
    return subscript >= OptionBase && subscript <= bound;
}

static void *array_address(const struct s_vartbl *var, const struct value *indices, unsigned rank)
{
    if (!ArrayHasDimension(var->dims[rank - 1]) || var->dims[rank]) return NULL;
    int bound = ArrayBound(var->dims[0]);
    MMUINT index;
    if (!array_index(indices[0], bound, &index)) return NULL;
    if (rank == 2) {
        MMUINT row;
        if (!array_index(indices[1], ArrayBound(var->dims[1]), &row)) return NULL;
        index += row * (bound + 1 - OptionBase);
    }
    return var->val.s + index * sizeof(MMINT);
}

static bool unary(unsigned opcode, struct value *value)
{
    if (opcode == BC_ROUND || opcode == BC_FLOOR || opcode == BC_TRUNCATE) {
        if (value->type == T_NBR) {
            if (opcode == BC_FLOOR) value->number.f = floorf(value->number.f);
            if (opcode == BC_TRUNCATE) value->number.f = truncf(value->number.f);
            if (!as_integer(*value, &value->number.i)) return false;
            value->type = T_INT;
        }
    } else if (value->type == T_NBR) {
        if (opcode == BC_NEGATE) value->number.f = -value->number.f;
        if (opcode == BC_NOT) value->number.f = value->number.f == 0;
        if (opcode == BC_ABS) value->number.f = fabsf(value->number.f);
    } else {
        MMINT i = value->number.i;
        if (opcode == BC_ABS && i == INT32_MIN) return false;
        if (opcode == BC_NEGATE || (opcode == BC_ABS && i < 0))
            value->number.i = (MMINT)(0u - (MMUINT)i);
        if (opcode == BC_NOT) value->number.i = i == 0;
    }
    return true;
}

static bool run_bytecode(const struct entry *entry, struct value *result, void **target)
{
    static const void *const dispatch[] = {
        [BC_END] = &&done,
        [BC_INTEGER] = &&integer,
        [BC_LOAD_SCALAR] = &&scalar,
        [BC_LOAD_VECTOR] = &&vector,
        [BC_LOAD_MATRIX] = &&matrix,
        [BC_ADDRESS_SCALAR] = &&address,
        [BC_ADDRESS_VECTOR] = &&address,
        [BC_ADDRESS_MATRIX] = &&address,
        [BC_BINARY] = &&binary,
        [BC_DIVIDE] = &&float_divide,
        [BC_INT_BINARY] = &&int_binary,
        [BC_INT_DIVIDE] = &&guarded_int,
        [BC_REMAINDER] = &&guarded_int,
        [BC_SHIFT] = &&guarded_int,
        [BC_NEGATE] = &&unary_op,
        [BC_NOT] = &&unary_op,
        [BC_ROUND] = &&unary_op,
        [BC_FLOOR] = &&unary_op,
        [BC_TRUNCATE] = &&unary_op,
        [BC_ABS] = &&unary_op
    };
    struct value stack[MAX_INSTRUCTIONS];
    struct value *top = stack;
    struct instruction *ins = code + entry->offset;
    const struct s_vartbl *var, *last_var = NULL;
    int last_slot = 0;
    const void *data;
    unsigned rank;

#define DISPATCH() goto *dispatch[ins->opcode]
#define NEXT() do { ins++; DISPATCH(); } while (0)
    DISPATCH();

integer:
    *top++ = (struct value){ .number.i = ins->operand.integer, .type = T_INT };
    NEXT();

scalar:
    var = bind_variable(ins);
    if (!var || var->dims[0]) return false;
    data = &var->val;
    goto load;

vector:
    rank = 1;
    goto array;
matrix:
    rank = 2;
array:
    var = bind_variable(ins);
    if (!var) return false;
    top -= rank;
    data = array_address(var, top, rank);
    if (!data) return false;
    // Every array access must protect it from REDIM in a nested statement.
    McpTrackArrayAccess(ins->slot);
load:
    memcpy(&top->number, data, sizeof(top->number));
    top++->type = var->type & (T_NBR | T_INT);
    last_var = var;
    last_slot = ins->slot;
    NEXT();

address:
    var = bind_variable(ins);
    if (!var) return false;
    rank = ins->opcode - BC_ADDRESS_SCALAR;
    if (rank) {
        *target = array_address(var, top - rank, rank);
        if (!*target) return false;
        McpTrackArrayAccess(ins->slot);
    } else {
        if (var->dims[0]) return false;
        *target = (void *)&var->val;
    }
    McpReferenceVariableSlot(var, ins->slot);
    return true;

binary:
    top--;
    if ((top[-1].type | top[0].type) & T_NBR) {
        farg1 = as_float(top[-1]);
        farg2 = as_float(top[0]);
        targ = T_NBR;
    } else {
        iarg1 = top[-1].number.i;
        iarg2 = top[0].number.i;
        targ = T_INT;
    }
    goto apply_operator;

float_divide:
    top--;
    farg1 = as_float(top[-1]);
    farg2 = as_float(top[0]);
    if (farg2 == 0) return false;
    targ = T_NBR;
    goto apply_operator;

int_binary:
    top--;
    if ((top[-1].type | top[0].type) & T_NBR) {
        if (!as_integer(top[-1], &iarg1) || !as_integer(top[0], &iarg2)) return false;
    } else {
        iarg1 = top[-1].number.i;
        iarg2 = top[0].number.i;
    }
    targ = T_INT;
    goto apply_operator;

guarded_int:
    top--;
    if (!as_integer(top[-1], &iarg1) || !as_integer(top[0], &iarg2)) return false;
    switch (ins->opcode) {
        case BC_INT_DIVIDE:
            if (iarg1 == INT32_MIN && iarg2 == -1) return false;
            // Fall through to the zero-divisor check.
        case BC_REMAINDER:
            if (iarg2 == 0) return false;
            break;
        case BC_SHIFT:
            if ((MMUINT)iarg2 >= 32) return false;
            break;
    }
    targ = T_INT;

apply_operator:
    ins->operand.operator();
    top[-1].type = targ;
    if (targ == T_NBR) top[-1].number.f = fret;
    else top[-1].number.i = iret;
    NEXT();

unary_op:
    if (!unary(ins->opcode, &top[-1])) return false;
    NEXT();

done:
    // Numeric operations do not reenter BASIC. Only the last reference's
    // metadata is visible to the caller once an expression has completed.
    if (last_var) McpReferenceVariableSlot(last_var, last_slot);
    *result = stack[0];
    return true;
#undef NEXT
#undef DISPATCH
}

char *McpBytecodeExpression(char *text, int delimiter, MMFLOAT *number,
                            MMINT *integer, int *type)
{
    if (*type & T_STR) return NULL;
    struct entry *entry = lookup(text, delimiter ? MCP_BC_CONDITION : MCP_BC_EXPRESSION, delimiter);
    struct value value;
    if (!entry || !run_bytecode(entry, &value, NULL)) return NULL;
    if ((*type & T_NBR) || value.type == T_NBR) *number = as_float(value);
    if (((*type & T_INT) || value.type == T_INT) && !as_integer(value, integer)) return NULL;
    *type = value.type;
    return entry->end;
}

void *McpBytecodeTarget(char *text, int delimiter, char **end)
{
    struct entry *entry = lookup(text, MCP_BC_ASSIGNMENT, delimiter);
    void *target;
    if (!entry || !run_bytecode(entry, NULL, &target)) return NULL;
    *end = entry->end;
    return target;
}

#endif
