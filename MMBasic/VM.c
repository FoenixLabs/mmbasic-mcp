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

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../Version.h"
#include "Bytecode.h"

#if defined(MCP) && defined(MCP_BYTECODE)

extern struct s_forstack forstack[MAXFORLOOPS + 1];
extern struct s_dostack dostack[MAXDOLOOPS];
extern char *gosubstack[MAXGOSUB];
extern char *errorstack[MAXGOSUB];

enum {
    VM_STACK_SIZE     = 1024,
    VM_MAX_FRAMES     = 256,
    VM_FAST_CELL_POOL = 2048
};

typedef struct {
    uint16_t ret_pc;
    uint16_t ret_sp;
    uint16_t rout_id;
    uint16_t prev_local_base;
    uint16_t prev_local_top;
    uint16_t prev_forindex;
    uint16_t prev_doindex;
    uint16_t prev_gosubindex;
    int16_t pinned_slot;
    uint8_t is_vartbl;
    uint8_t is_fun;
    uint8_t entered_from_legacy;
    uint8_t is_interrupt;
    uint8_t has_prev_sub;
    uint8_t clear_vartbl;
    uint8_t ret_type;
    uint32_t ret_val;
    uint16_t fun_var_slot;
    uint16_t ret_var_id;
    char prev_sub_name[MAXVARLEN + 1];
} VmCallFrame;

static uint32_t vm_stack[VM_STACK_SIZE];
static uint8_t vm_types[VM_STACK_SIZE];
static VmCallFrame vm_frames[VM_MAX_FRAMES];
static uint32_t *vm_fast_ptrs[VM_FAST_CELL_POOL];
static uint32_t vm_fast_cells[VM_FAST_CELL_POOL];
static uint16_t vm_for_back_pc[MAXFORLOOPS + 1];
static uint16_t vm_for_skip_pc[MAXFORLOOPS + 1];
static uint16_t vm_gosub_ret_pc[MAXGOSUB];

static uint16_t vm_sp;
static uint16_t vm_fp;
static uint16_t vm_local_base;
static uint16_t vm_local_top;
static int16_t vm_stmt_pin = -1;
static uint32_t vm_local_epoch = 1;
static const McpVmInsn *volatile vm_active_pc;

// ---------------------------------------------------------------------------
// Helpers: Span Lookup, Error Line Sync, Array Pinning
// ---------------------------------------------------------------------------

static const McpVmSpan *span_for_pc(uint16_t pc_idx)
{
    int lo = 0, hi = (int)McpAot.spans_len - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        const McpVmSpan *s = &McpAot.spans[mid];
        if (pc_idx < s->pc_start) hi = mid - 1;
        else if (pc_idx >= s->pc_end) lo = mid + 1;
        else return s;
    }
    return NULL;
}

enum { STMT_PC_CACHE_SIZE = 256 };
static const char *stmt_pc_cache_ptr[STMT_PC_CACHE_SIZE];
static uint16_t stmt_pc_cache_val[STMT_PC_CACHE_SIZE];
static uint32_t stmt_pc_cache_gen[STMT_PC_CACHE_SIZE];

static int pc_for_stmt(const char *stmt_ptr, uint16_t *out_pc)
{
    if (!stmt_ptr || stmt_ptr < (char *)ProgMemory || stmt_ptr >= (char *)ProgMemory + PROG_FLASH_SIZE)
        return 0;

    uint32_t h = (uint32_t)(uintptr_t)stmt_ptr;
    h ^= h >> 9;
    unsigned slot = (h ^ (h >> 4)) & (STMT_PC_CACHE_SIZE - 1);
    if (__builtin_expect(stmt_pc_cache_gen[slot] == McpAot.compile_gen &&
                         stmt_pc_cache_ptr[slot] == stmt_ptr, 1)) {
        *out_pc = stmt_pc_cache_val[slot];
        return 1;
    }

    uint32_t off = (uint32_t)(stmt_ptr - (char *)ProgMemory);
    uint16_t lo = 0, hi = McpAot.spans_len;
    while (lo < hi) {
        uint16_t mid = (uint16_t)(lo + ((hi - lo) >> 1));
        if (McpAot.spans[McpAot.span_by_stmt[mid]].stmt_off < off) lo = (uint16_t)(mid + 1);
        else hi = mid;
    }
    if (lo < McpAot.spans_len) {
        uint16_t pc_res = McpAot.spans[McpAot.span_by_stmt[lo]].pc_start;
        stmt_pc_cache_ptr[slot] = stmt_ptr;
        stmt_pc_cache_val[slot] = pc_res;
        stmt_pc_cache_gen[slot] = McpAot.compile_gen;
        *out_pc = pc_res;
        return 1;
    }
    return 0;
}

void McpSyncVmCurrentLinePtr(void)
{
    if (!vm_active_pc) return;
    uint16_t pc_idx = (uint16_t)(vm_active_pc - McpAot.code);
    const McpVmSpan *s = span_for_pc(pc_idx);
    if (s) {
        CurrentLinePtr = (char *)ProgMemory + McpAot.lines[s->line_idx];
        nextstmt = (char *)ProgMemory + s->stmt_off;
    }
}

int McpVmArrayInUse(int slot)
{
    if (vm_stmt_pin == slot) return 1;
    for (uint16_t i = 0; i < vm_fp; i++) {
        if (vm_frames[i].pinned_slot == slot) return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Variable Binding Fast Path & Runtime Array Indexing
// ---------------------------------------------------------------------------

static inline void *vm_get_var_ptr(uint16_t var_id, int is_write, int is_create, int expected_type)
{
    McpVmVar *v = &McpAot.vars[var_id];
    uint32_t target_epoch = (v->flags & VM_VAR_GLOBAL) ? McpGlobalEpoch : vm_local_epoch;
    if (__builtin_expect(v->epoch == target_epoch && v->ptr != NULL, 1)) {
        if (__builtin_expect(is_write && (vartbl[v->slot].type & T_CONST), 0))
            error("Cannot change a constant");
        return v->ptr;
    }
    void *ptr = McpFindOrCreateFastVar(v, is_write, is_create, expected_type);
    v->epoch = target_epoch;
    return ptr;
}

static inline void *vm_get_array_base(uint16_t var_id, McpVmVar **out_v)
{
    McpVmVar *v = &McpAot.vars[var_id];
    uint32_t target_epoch = (v->flags & VM_VAR_GLOBAL) ? McpGlobalEpoch : vm_local_epoch;
    if (__builtin_expect(v->epoch != target_epoch || v->data_ptr == NULL, 0)) {
        McpFindOrCreateFastVar(v, 0, 0, v->resolved_type);
        v->epoch = target_epoch;
    }
    *out_v = v;
    return v->data_ptr;
}

__attribute__((noinline, cold))
static void vm_array_bounds_err(int32_t ix, int wrong_ndims)
{
    if (ix < OptionBase || ix > 32767) error("Dimensions");
    if (wrong_ndims) error("Array dimensions");
    error("Index out of bounds");
}

static void *vm_index_nd(McpVmVar *v, int ndims, const uint32_t *idx_stack)
{
    if ((int)v->ndims != ndims || ndims <= 0) error("Array dimensions");
    uint32_t flat = 0, stride = 1;
    for (int d = 0; d < ndims; d++) {
        int32_t ix = (int32_t)idx_stack[d];
        int32_t bound = ArrayBound(v->dims[d]);
        uint32_t rel = (uint32_t)(ix - OptionBase);
        if (__builtin_expect(ix < OptionBase || ix > bound, 0))
            vm_array_bounds_err(ix, 0);
        flat += rel * stride;
        stride *= (uint32_t)(bound + 1 - OptionBase);
    }
    return (unsigned char *)v->data_ptr + flat * v->elem_size;
}

// ---------------------------------------------------------------------------
// Arithmetic / Coercion / Builtin Helpers
// ---------------------------------------------------------------------------

static inline float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static inline uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

static inline float fpga_add(float a, float b)
{
    float r;
    if (McpFloatMathAvailable && McpTryFloatMath(MCP_FLOAT_ADD, a, b, &r)) return r;
    return a + b;
}

static inline float fpga_sub(float a, float b)
{
    float r;
    if (McpFloatMathAvailable && McpTryFloatMath(MCP_FLOAT_SUBTRACT, a, b, &r)) return r;
    return a - b;
}

static inline float fpga_mul(float a, float b)
{
    float r;
    if (McpFloatMathAvailable && McpTryFloatMath(MCP_FLOAT_MULTIPLY, a, b, &r)) return r;
    return a * b;
}

static inline float fpga_div(float a, float b)
{
    if (McpFastFloatIsZero(b)) error("Divide by zero");
    float r;
    if (McpFloatMathAvailable && McpTryFloatMath(MCP_FLOAT_DIVIDE, a, b, &r)) return r;
    return a / b;
}

static uint32_t vm_dyn_neg(uint32_t v, uint8_t *t)
{
    if (*t == T_INT) return (uint32_t)(-(int32_t)v);
    if (*t == T_NBR) return f2u(McpFastFloatNeg(u2f(v)));
    error("Expected a number");
    return 0;
}

static uint32_t vm_dyn_binop(uint8_t op, uint32_t lv, uint8_t lt, uint32_t rv, uint8_t rt, uint8_t *out_t)
{
    if (lt == T_STR || rt == T_STR) error("Incompatible types in expression");

    // Promote according to operator rule
    if (op == VM_DYN_DIV) {
        float fl = (lt == T_INT) ? (float)(int32_t)lv : u2f(lv);
        float fr = (rt == T_INT) ? (float)(int32_t)rv : u2f(rv);
        *out_t = T_NBR;
        return f2u(fpga_div(fl, fr));
    }
    if (op == VM_DYN_IDIV || op == VM_DYN_MOD || (op >= VM_DYN_AND && op <= VM_DYN_SHR)) {
        int32_t il = (lt == T_NBR) ? (int32_t)FloatToInt32(u2f(lv)) : (int32_t)lv;
        int32_t ir = (rt == T_NBR) ? (int32_t)FloatToInt32(u2f(rv)) : (int32_t)rv;
        *out_t = T_INT;
        switch (op) {
            case VM_DYN_IDIV: if (!ir) error("Divide by zero"); return (uint32_t)(il / ir);
            case VM_DYN_MOD:  if (!ir) error("Divide by zero"); return (uint32_t)(il % ir);
            case VM_DYN_AND:  return (uint32_t)((uint32_t)il & (uint32_t)ir);
            case VM_DYN_OR:   return (uint32_t)((uint32_t)il | (uint32_t)ir);
            case VM_DYN_XOR:  return (uint32_t)((uint32_t)il ^ (uint32_t)ir);
            case VM_DYN_SHL:  if ((uint32_t)ir >= 32u) error("Shift count must be 0 to 31"); return (uint32_t)((uint32_t)il << ir);
            case VM_DYN_SHR:  if ((uint32_t)ir >= 32u) error("Shift count must be 0 to 31"); return (uint32_t)((uint32_t)il >> ir);
        }
    }

    if (lt == T_INT && rt == T_INT) {
        int32_t il = (int32_t)lv, ir = (int32_t)rv;
        *out_t = T_INT;
        switch (op) {
            case VM_DYN_ADD: return (uint32_t)((uint32_t)il + (uint32_t)ir);
            case VM_DYN_SUB: return (uint32_t)((uint32_t)il - (uint32_t)ir);
            case VM_DYN_MUL: return (uint32_t)((uint32_t)il * (uint32_t)ir);
            case VM_DYN_POW:
                if (ir < 0) {
                    *out_t = T_NBR;
                    return f2u(powf((float)il, (float)ir));
                } else {
                    uint32_t val = 1, base = (uint32_t)il, p = (uint32_t)ir;
                    for (; p; p >>= 1) { if (p & 1u) val *= base; base *= base; }
                    return val;
                }
            case VM_DYN_EQ: return il == ir;
            case VM_DYN_NE: return il != ir;
            case VM_DYN_LT: return il < ir;
            case VM_DYN_LE: return il <= ir;
            case VM_DYN_GT: return il > ir;
            case VM_DYN_GE: return il >= ir;
        }
    }

    float fl = (lt == T_INT) ? (float)(int32_t)lv : u2f(lv);
    float fr = (rt == T_INT) ? (float)(int32_t)rv : u2f(rv);
    if (op >= VM_DYN_EQ) {
        int cmp = McpFastFloatCompare(fl, fr);
        *out_t = T_INT;
        switch (op) {
            case VM_DYN_EQ: return cmp == 0;
            case VM_DYN_NE: return cmp != 0;
            case VM_DYN_LT: return cmp < 0;
            case VM_DYN_LE: return cmp <= 0;
            case VM_DYN_GT: return cmp > 0;
            case VM_DYN_GE: return cmp >= 0;
        }
    }
    *out_t = T_NBR;
    switch (op) {
        case VM_DYN_ADD: return f2u(fpga_add(fl, fr));
        case VM_DYN_SUB: return f2u(fpga_sub(fl, fr));
        case VM_DYN_MUL: return f2u(fpga_mul(fl, fr));
        case VM_DYN_POW: return f2u(powf(fl, fr));
    }
    return 0;
}

static void vm_exec_builtin(uint16_t bi, uint8_t arginfo, uint32_t **spp, uint8_t **tspp)
{
    uint32_t *sp = *spp;
    uint8_t *tsp = *tspp;
    switch (bi) {
        case VM_BI_ABS: {
            uint8_t t = arginfo ? arginfo : tsp[-1];
            if (t == T_INT) {
                int32_t v = (int32_t)sp[-1];
                if (v == INT32_MIN) error("Number too large");
                sp[-1] = (uint32_t)(v < 0 ? -v : v);
                tsp[-1] = T_INT;
            } else {
                sp[-1] = f2u(McpFastFloatAbs(u2f(sp[-1])));
                tsp[-1] = T_NBR;
            }
            break;
        }
        case VM_BI_SGN: {
            uint8_t t = arginfo ? arginfo : tsp[-1];
            if (t == T_INT) {
                int32_t v = (int32_t)sp[-1];
                sp[-1] = (uint32_t)((v > 0) - (v < 0));
            } else {
                float f = u2f(sp[-1]);
                sp[-1] = (uint32_t)McpFastFloatCompare(f, 0.0f);
            }
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_INT: {
            uint8_t t = arginfo ? arginfo : tsp[-1];
            if (t == T_NBR) {
                float f = u2f(sp[-1]);
                int ok = 0;
                int32_t r = McpFastFloorToInt32(f, &ok);
                sp[-1] = (uint32_t)(ok ? r : FloatToInt32(floorf(f)));
            }
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_FIX: {
            uint8_t t = arginfo ? arginfo : tsp[-1];
            if (t == T_NBR) {
                float f = u2f(sp[-1]);
                int ok = 0;
                int32_t r = McpFastTruncToInt32(f, &ok);
                sp[-1] = (uint32_t)(ok ? r : FloatToInt32(truncf(f)));
            }
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_CINT: {
            uint8_t t = arginfo ? arginfo : tsp[-1];
            if (t == T_NBR) {
                sp[-1] = (uint32_t)FloatToInt32(u2f(sp[-1]));
            }
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_SQR: {
            float f = u2f(sp[-1]);
            if (McpFastFloatCompare(f, 0.0f) < 0) error("Negative argument");
            float res;
            if (!(McpFloatMathAvailable && McpTryFloatMath(MCP_FLOAT_SQRT, f, 0.0f, &res)))
                res = sqrtf(f);
            sp[-1] = f2u(res);
            tsp[-1] = T_NBR;
            break;
        }
        case VM_BI_SIN: {
            float f = u2f(sp[-1]), res;
            if (!(McpFloatMathAvailable && McpTryFloatMath(MCP_FLOAT_SIN, f, 0.0f, &res)))
                res = sinf(f);
            sp[-1] = f2u(res);
            tsp[-1] = T_NBR;
            break;
        }
        case VM_BI_COS: {
            float f = u2f(sp[-1]), res;
            if (!(McpFloatMathAvailable && McpTryFloatMath(MCP_FLOAT_COS, f, 0.0f, &res)))
                res = cosf(f);
            sp[-1] = f2u(res);
            tsp[-1] = T_NBR;
            break;
        }
        case VM_BI_TAN:
            sp[-1] = f2u(tanf(u2f(sp[-1])));
            tsp[-1] = T_NBR;
            break;
        case VM_BI_MIN2:
        case VM_BI_MAX2: {
            uint8_t t0 = arginfo & 0xF, t1 = (arginfo >> 4) & 0xF;
            if (!t0) t0 = tsp[-2];
            if (!t1) t1 = tsp[-1];
            if (t0 == T_INT && t1 == T_INT) {
                int32_t a = (int32_t)sp[-2], b = (int32_t)sp[-1];
                sp[-2] = (uint32_t)((bi == VM_BI_MIN2) ? (a < b ? a : b) : (a > b ? a : b));
                tsp[-2] = T_INT;
            } else {
                float a = (t0 == T_INT) ? (float)(int32_t)sp[-2] : u2f(sp[-2]);
                float b = (t1 == T_INT) ? (float)(int32_t)sp[-1] : u2f(sp[-1]);
                int cmp = McpFastFloatCompare(a, b);
                sp[-2] = f2u((bi == VM_BI_MIN2) ? (cmp <= 0 ? a : b) : (cmp >= 0 ? a : b));
                tsp[-2] = T_NBR;
            }
            sp--; tsp--;
            break;
        }
        case VM_BI_TIMER:
            fun_timer();
            *sp++ = (uint32_t)iret;
            *tsp++ = T_INT;
            break;
        case VM_BI_KEYDOWN:
            sp[-1] = (uint32_t)McpKeydownSlot((int32_t)sp[-1]);
            tsp[-1] = T_INT;
            break;
        case VM_BI_LEN: {
            const unsigned char *s = (const unsigned char *)(uintptr_t)sp[-1];
            sp[-1] = s ? (uint32_t)s[0] : 0u;
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_ASC: {
            const unsigned char *s = (const unsigned char *)(uintptr_t)sp[-1];
            sp[-1] = (s && s[0]) ? (uint32_t)s[1] : 0u;
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_CHR: {
            int32_t c = (int32_t)sp[-1];
            if (c < 0 || c > 255) error("Number out of bounds");
            char *dst = GetTempStrMemory();
            dst[0] = 1;
            dst[1] = (char)(unsigned char)c;
            sp[-1] = (uint32_t)(uintptr_t)dst;
            tsp[-1] = T_STR;
            break;
        }
        case VM_BI_LEFT: {
            int32_t n = (int32_t)sp[-1];
            const unsigned char *s = (const unsigned char *)(uintptr_t)sp[-2];
            if (n < 0 || n > 255) error("Number out of bounds");
            int len = s[0];
            int take = n < len ? n : len;
            char *dst = GetTempStrMemory();
            dst[0] = (char)(unsigned char)take;
            if (take) memcpy(dst + 1, s + 1, (size_t)take);
            sp[-2] = (uint32_t)(uintptr_t)dst;
            tsp[-2] = T_STR;
            sp--; tsp--;
            break;
        }
        case VM_BI_RIGHT: {
            int32_t n = (int32_t)sp[-1];
            const unsigned char *s = (const unsigned char *)(uintptr_t)sp[-2];
            if (n < 0 || n > 255) error("Number out of bounds");
            int len = s[0];
            int take = n < len ? n : len;
            char *dst = GetTempStrMemory();
            dst[0] = (char)(unsigned char)take;
            if (take) memcpy(dst + 1, s + 1 + (len - take), (size_t)take);
            sp[-2] = (uint32_t)(uintptr_t)dst;
            tsp[-2] = T_STR;
            sp--; tsp--;
            break;
        }
        case VM_BI_MID: {
            int32_t n = (arginfo == 3) ? (int32_t)sp[-1] : 255;
            int32_t start = (arginfo == 3) ? (int32_t)sp[-2] : (int32_t)sp[-1];
            const unsigned char *s = (const unsigned char *)(uintptr_t)((arginfo == 3) ? sp[-3] : sp[-2]);
            if (start < 1 || start > 255 || n < 0 || n > 255) error("Number out of bounds");
            int len = s[0];
            int off = start - 1;
            int take = (off >= len) ? 0 : ((off + n > len) ? (len - off) : n);
            char *dst = GetTempStrMemory();
            dst[0] = (char)(unsigned char)take;
            if (take) memcpy(dst + 1, s + 1 + off, (size_t)take);
            if (arginfo == 3) { sp -= 2; tsp -= 2; }
            else { sp--; tsp--; }
            sp[-1] = (uint32_t)(uintptr_t)dst;
            tsp[-1] = T_STR;
            break;
        }
        case VM_BI_RGB: {
            int32_t r = (int32_t)sp[-3], g = (int32_t)sp[-2], b = (int32_t)sp[-1];
            if ((uint32_t)r > 255u || (uint32_t)g > 255u || (uint32_t)b > 255u) error("Number out of bounds");
            sp -= 2; tsp -= 2;
            sp[-1] = (uint32_t)(((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b);
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_PEEK_BYTE:
            sp[-1] = (uint32_t)*(volatile uint8_t *)(uintptr_t)sp[-1];
            tsp[-1] = T_INT;
            break;
        case VM_BI_PEEK_SHORT:
            sp[-1] = (uint32_t)*(volatile uint16_t *)(uintptr_t)sp[-1];
            tsp[-1] = T_INT;
            break;
        case VM_BI_PEEK_WORD:
            sp[-1] = (uint32_t)*(volatile uint32_t *)(uintptr_t)sp[-1];
            tsp[-1] = T_INT;
            break;
        case VM_BI_PEEK_INT: {
            MMINT val;
            memcpy(&val, (const void *)(uintptr_t)sp[-1], sizeof(val));
            sp[-1] = (uint32_t)val;
            tsp[-1] = T_INT;
            break;
        }
        case VM_BI_PEEK_FLOAT: {
            MMFLOAT val;
            memcpy(&val, (const void *)(uintptr_t)sp[-1], sizeof(val));
            sp[-1] = f2u(val);
            tsp[-1] = T_NBR;
            break;
        }
        default:
            break;
    }
    *spp = sp;
    *tspp = tsp;
}

// ---------------------------------------------------------------------------
// Interrupt / Abort Polling Helper
// ---------------------------------------------------------------------------

static char *advance_to_body_stmt(char *scan)
{
    while (scan && (*scan == 0 || *scan == T_NEWLINE || *scan == ' ' || *scan == T_LINENBR)) {
        if (*scan == T_LINENBR) scan += 3;
        else scan++;
        if (*scan == T_LABEL) scan += (unsigned char)scan[1] + 2;
    }
    return scan;
}

static int vm_find_sub_by_body(const char *target_stmt, uint16_t *out_rout_id)
{
    char *scan = advance_to_body_stmt((char *)target_stmt);
    if (!scan || scan < (char *)ProgMemory || scan >= (char *)ProgMemory + PROG_FLASH_SIZE)
        return 0;
    uint32_t boff = (uint32_t)(scan - (char *)ProgMemory);
    for (uint16_t s = 0; s < McpAot.routines_len; s++) {
        const McpVmRoutine *r = &McpAot.routines[s];
        if (!r->is_fun && r->body_off == boff) {
            *out_rout_id = s;
            return 1;
        }
    }
    return 0;
}

static void vm_bind_fast_sub_frame_from_vartbl(VmCallFrame *fr, uint16_t s, bool include_ret_slot)
{
    const McpVmRoutine *r = &McpAot.routines[s];
    uint16_t need = (uint16_t)(r->local_count + (include_ret_slot ? 1u : 0u));
    if (!r->tier_fast || vm_local_top + need > VM_FAST_CELL_POOL) return;

    uint16_t base = vm_local_top;
    uint16_t offset = include_ret_slot ? 1u : 0u;
    if (include_ret_slot) {
        char rname[MAXVARLEN + 1];
        char *h = (char *)ProgMemory + r->header_off;
        skipspace(h);
        int rl = 0;
        while (isalnum((unsigned char)*h) || *h == '_') {
            if (rl < MAXVARLEN) rname[rl++] = *h;
            h++;
        }
        rname[rl] = 0;
        int fn_slot = McpFindVariableSlot(rname, McpVariableBucket(rname, (unsigned)rl));
        fr->fun_var_slot = (uint16_t)(fn_slot >= 0 ? fn_slot : 0);
        vm_fast_cells[base] = 0;
        vm_fast_ptrs[base] = &vm_fast_cells[base];
    }
    for (uint8_t i = 0; i < r->local_count; i++) {
        uint16_t cell = base + offset + i;
        if (i < r->param_count) {
            const McpVmLocalDesc *ld = &McpAot.locals_pool[r->local_start + i];
            int ps = McpFindVariableSlot(ld->name, ld->bucket);
            if (ps >= 0) {
                vm_fast_ptrs[cell] = (vartbl[ps].type & T_PTR)
                    ? (uint32_t *)vartbl[ps].val.ia
                    : (uint32_t *)&vartbl[ps].val;
            } else {
                vm_fast_cells[cell] = 0;
                vm_fast_ptrs[cell] = &vm_fast_cells[cell];
            }
        } else {
            vm_fast_cells[cell] = 0;
            vm_fast_ptrs[cell] = &vm_fast_cells[cell];
        }
    }
    fr->is_vartbl = 0;
    fr->clear_vartbl = 1;
    vm_local_base = base;
    vm_local_top = base + need;
}

static int vm_try_enter_interrupt_sub(const char *target_stmt, uint16_t *out_pc)
{
    if (!InterruptReturn || gosubindex <= 0 || !gosubstack[gosubindex - 1] ||
        (uint8_t)gosubstack[gosubindex - 1][0] != (uint8_t)cmdIRET)
        return 0;

    char *scan = advance_to_body_stmt((char *)target_stmt);
    if (!scan || scan < (char *)ProgMemory || scan >= (char *)ProgMemory + PROG_FLASH_SIZE)
        return 0;
    uint32_t boff = (uint32_t)(scan - (char *)ProgMemory);
    for (uint16_t s = 0; s < McpAot.routines_len; s++) {
        const McpVmRoutine *r = &McpAot.routines[s];
        if (!r->is_fun && r->body_off == boff && vm_fp < VM_MAX_FRAMES) {
            VmCallFrame *fr = &vm_frames[vm_fp++];
            memset(fr, 0, sizeof(*fr));
            fr->rout_id = s;
            fr->prev_local_base = vm_local_base;
            fr->prev_local_top = vm_local_top;
            fr->prev_forindex = (uint16_t)forindex;
            fr->prev_doindex = (uint16_t)doindex;
            fr->prev_gosubindex = (uint16_t)gosubindex;
            fr->pinned_slot = -1;
            fr->is_vartbl = r->tier_fast ? 0 : 1;
            fr->is_interrupt = 1;
            if (r->tier_fast && vm_local_top + r->local_count <= VM_FAST_CELL_POOL) {
                uint16_t base = vm_local_top;
                for (uint8_t i = 0; i < r->local_count; i++) {
                    vm_fast_cells[base + i] = 0;
                    vm_fast_ptrs[base + i] = &vm_fast_cells[base + i];
                }
                vm_local_base = base;
                vm_local_top = base + r->local_count;
            }
            *out_pc = r->entry_pc;
            return 1;
        }
    }
    return 0;
}

static bool vm_check_interrupts(const McpVmInsn **pcp)
{
    uint16_t pc_idx = (uint16_t)(*pcp - McpAot.code);
    const McpVmSpan *s = span_for_pc(pc_idx);
    if (s) {
        CurrentLinePtr = (char *)ProgMemory + McpAot.lines[s->line_idx];
        nextstmt = (char *)ProgMemory + s->stmt_off;
    }
    vm_active_pc = NULL;
    CheckAbort();
    int hit = check_interrupt();
    vm_active_pc = *pcp;
    if (hit) {
        uint16_t npc = 0;
        if (vm_try_enter_interrupt_sub(nextstmt, &npc) || pc_for_stmt(nextstmt, &npc)) {
            *pcp = McpAot.code + npc;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Core Computed-Goto VM Execution Engine
// ---------------------------------------------------------------------------

static int vm_run_loop(uint16_t start_pc, uint16_t stop_fp);

static int vm_run_segment(uint16_t start_pc, uint16_t stop_fp,
                          uint16_t span_start_pc, uint16_t span_stop_pc,
                          uint16_t span_fp, int single_span, uint16_t *out_pc)
{
    const McpVmInsn *pc = McpAot.code + start_pc;
    uint32_t *sp = vm_stack + vm_sp;
    uint8_t *tsp = vm_types + vm_sp;
    int abort_poll = 64;

    static const void * const dispatch[] = {
        [VM_OP_NOP]         = &&L_NOP,
        [VM_OP_HALT]        = &&L_HALT,
        [VM_OP_POP]         = &&L_POP,
        [VM_OP_DUP]         = &&L_DUP,
        [VM_OP_IPUSH16]     = &&L_IPUSH16,
        [VM_OP_IPUSH_K]     = &&L_IPUSH_K,
        [VM_OP_FPUSH_K]     = &&L_FPUSH_K,
        [VM_OP_SPUSH_K]     = &&L_SPUSH_K,
        [VM_OP_I2F]         = &&L_I2F,
        [VM_OP_F2I]         = &&L_F2I,
        [VM_OP_DYN_TO_I]    = &&L_DYN_TO_I,
        [VM_OP_DYN_TO_F]    = &&L_DYN_TO_F,
        [VM_OP_DYN_TO_BOOL] = &&L_DYN_TO_BOOL,
        [VM_OP_NOT]         = &&L_NOT,
        [VM_OP_INEG]        = &&L_INEG,
        [VM_OP_IADD]        = &&L_IADD,
        [VM_OP_ISUB]        = &&L_ISUB,
        [VM_OP_IMUL]        = &&L_IMUL,
        [VM_OP_IIDIV]       = &&L_IIDIV,
        [VM_OP_IMOD]        = &&L_IMOD,
        [VM_OP_IPOW]        = &&L_IPOW,
        [VM_OP_IAND]        = &&L_IAND,
        [VM_OP_IOR]         = &&L_IOR,
        [VM_OP_IXOR]        = &&L_IXOR,
        [VM_OP_ISHL]        = &&L_ISHL,
        [VM_OP_ISHR]        = &&L_ISHR,
        [VM_OP_IADD_K]      = &&L_IADD_K,
        [VM_OP_IEQ]         = &&L_IEQ,
        [VM_OP_INE]         = &&L_INE,
        [VM_OP_ILT]         = &&L_ILT,
        [VM_OP_ILE]         = &&L_ILE,
        [VM_OP_IGT]         = &&L_IGT,
        [VM_OP_IGE]         = &&L_IGE,
        [VM_OP_FNEG]        = &&L_FNEG,
        [VM_OP_FADD]        = &&L_FADD,
        [VM_OP_FSUB]        = &&L_FSUB,
        [VM_OP_FMUL]        = &&L_FMUL,
        [VM_OP_FDIV]        = &&L_FDIV,
        [VM_OP_FPOW]        = &&L_FPOW,
        [VM_OP_FEQ]         = &&L_FEQ,
        [VM_OP_FNE]         = &&L_FNE,
        [VM_OP_FLT]         = &&L_FLT,
        [VM_OP_FLE]         = &&L_FLE,
        [VM_OP_FGT]         = &&L_FGT,
        [VM_OP_FGE]         = &&L_FGE,
        [VM_OP_SADD]        = &&L_SADD,
        [VM_OP_SEQ]         = &&L_SEQ,
        [VM_OP_SNE]         = &&L_SNE,
        [VM_OP_SLT]         = &&L_SLT,
        [VM_OP_SLE]         = &&L_SLE,
        [VM_OP_SGT]         = &&L_SGT,
        [VM_OP_SGE]         = &&L_SGE,
        [VM_OP_DYN_NEG]     = &&L_DYN_NEG,
        [VM_OP_DYN_BINOP]   = &&L_DYN_BINOP,
        [VM_OP_VGET_I]      = &&L_VGET_I,
        [VM_OP_VGET_F]      = &&L_VGET_F,
        [VM_OP_VGET_S]      = &&L_VGET_S,
        [VM_OP_VGET_DYN]    = &&L_VGET_DYN,
        [VM_OP_VSET_I]      = &&L_VSET_I,
        [VM_OP_VSET_F]      = &&L_VSET_F,
        [VM_OP_VSET_S]      = &&L_VSET_S,
        [VM_OP_VSET_DYN]    = &&L_VSET_DYN,
        [VM_OP_VINC_I]      = &&L_VINC_I,
        [VM_OP_VPTR]        = &&L_VPTR,
        [VM_OP_LGET_I]      = &&L_LGET_I,
        [VM_OP_LGET_F]      = &&L_LGET_F,
        [VM_OP_LSET_I]      = &&L_LSET_I,
        [VM_OP_LSET_F]      = &&L_LSET_F,
        [VM_OP_LINC_I]      = &&L_LINC_I,
        [VM_OP_LPTR]        = &&L_LPTR,
        [VM_OP_AGET1_I]     = &&L_AGET1_I,
        [VM_OP_AGET1_F]     = &&L_AGET1_F,
        [VM_OP_AGET1_S]     = &&L_AGET1_S,
        [VM_OP_ASET1_I]     = &&L_ASET1_I,
        [VM_OP_ASET1_F]     = &&L_ASET1_F,
        [VM_OP_ASET1_S]     = &&L_ASET1_S,
        [VM_OP_AGET2_I]     = &&L_AGET2_I,
        [VM_OP_AGET2_F]     = &&L_AGET2_F,
        [VM_OP_ASET2_I]     = &&L_ASET2_I,
        [VM_OP_ASET2_F]     = &&L_ASET2_F,
        [VM_OP_AGETN]       = &&L_AGETN,
        [VM_OP_ASETN]       = &&L_ASETN,
        [VM_OP_APTRN]       = &&L_APTRN,
        [VM_OP_PIN_ARRAY]   = &&L_PIN_ARRAY,
        [VM_OP_PTR_ADD]     = &&L_PTR_ADD,
        [VM_OP_PTR_IDX1]    = &&L_PTR_IDX1,
        [VM_OP_PTR_IDXN]    = &&L_PTR_IDXN,
        [VM_OP_PTR_LOAD_I]  = &&L_PTR_LOAD_I,
        [VM_OP_PTR_LOAD_F]  = &&L_PTR_LOAD_F,
        [VM_OP_PTR_LOAD_S]  = &&L_PTR_LOAD_S,
        [VM_OP_PTR_STORE_I] = &&L_PTR_STORE_I,
        [VM_OP_PTR_STORE_F] = &&L_PTR_STORE_F,
        [VM_OP_PTR_STORE_S] = &&L_PTR_STORE_S,
        [VM_OP_JMP]         = &&L_JMP,
        [VM_OP_JZ_I]        = &&L_JZ_I,
        [VM_OP_JNZ_I]       = &&L_JNZ_I,
        [VM_OP_JZ_F]        = &&L_JZ_F,
        [VM_OP_JNZ_F]       = &&L_JNZ_F,
        [VM_OP_JZ_DYN]      = &&L_JZ_DYN,
        [VM_OP_JNZ_DYN]     = &&L_JNZ_DYN,
        [VM_OP_GOSUB]       = &&L_GOSUB,
        [VM_OP_RETURN]      = &&L_RETURN,
        [VM_OP_IRETURN]     = &&L_IRETURN,
        [VM_OP_FOR_INIT]    = &&L_FOR_INIT,
        [VM_OP_FOR_NEXT]    = &&L_FOR_NEXT,
        [VM_OP_FOR_EXIT]    = &&L_FOR_EXIT,
        [VM_OP_CALL_ARG_VAL]= &&L_CALL_ARG_VAL,
        [VM_OP_CALL_ARG_REF]= &&L_CALL_ARG_REF,
        [VM_OP_CALL_FAST]   = &&L_CALL_FAST,
        [VM_OP_CALL_VARTBL] = &&L_CALL_VARTBL,
        [VM_OP_RET_SUB]     = &&L_RET_SUB,
        [VM_OP_BUILTIN]     = &&L_BUILTIN,
        [VM_OP_LEGACY_FUN]  = &&L_LEGACY_FUN,
        [VM_OP_LEGACY_CMD]  = &&L_LEGACY_CMD
    };

#define DISPATCH_NEXT() do { \
    vm_active_pc = pc; \
    if (__builtin_expect(single_span, 0)) { \
        uint16_t _pc_idx = (uint16_t)(pc - McpAot.code); \
        if (vm_fp < span_fp || (vm_fp == span_fp && (_pc_idx < span_start_pc || _pc_idx >= span_stop_pc))) \
            goto L_SPAN_DONE; \
    } \
    if (__builtin_expect(!single_span && OptionErrorSkip != 0, 0)) goto L_ENTER_ERROR_SKIP; \
    goto *dispatch[pc->op]; \
} while (0)

    DISPATCH_NEXT();

L_NOP:
    pc++;
    DISPATCH_NEXT();

L_HALT:
    vm_sp = (uint16_t)(sp - vm_stack);
    vm_active_pc = NULL;
    return 1; // halted / ended

L_POP: {
    uint16_t n = pc->u;
    sp -= n;
    tsp -= n;
    pc++;
    DISPATCH_NEXT();
}

L_DUP:
    *sp = sp[-1];
    *tsp = tsp[-1];
    sp++; tsp++;
    pc++;
    DISPATCH_NEXT();

L_IPUSH16:
    *sp++ = (uint32_t)(int32_t)pc->s;
    *tsp++ = T_INT;
    pc++;
    DISPATCH_NEXT();

L_IPUSH_K:
    *sp++ = McpAot.consts[pc->u];
    *tsp++ = T_INT;
    pc++;
    DISPATCH_NEXT();

L_FPUSH_K:
    *sp++ = McpAot.consts[pc->u];
    *tsp++ = T_NBR;
    pc++;
    DISPATCH_NEXT();

L_SPUSH_K:
    *sp++ = McpAot.consts[pc->u];
    *tsp++ = T_STR;
    pc++;
    DISPATCH_NEXT();

L_I2F:
    sp[-1] = f2u((float)(int32_t)sp[-1]);
    tsp[-1] = T_NBR;
    pc++;
    DISPATCH_NEXT();

L_F2I:
    sp[-1] = (uint32_t)FloatToInt32(u2f(sp[-1]));
    tsp[-1] = T_INT;
    pc++;
    DISPATCH_NEXT();

L_DYN_TO_I:
    if (tsp[-1] == T_NBR) {
        sp[-1] = (uint32_t)FloatToInt32(u2f(sp[-1]));
        tsp[-1] = T_INT;
    } else if (tsp[-1] == T_STR) error("Expected a number");
    pc++;
    DISPATCH_NEXT();

L_DYN_TO_F:
    if (tsp[-1] == T_INT) {
        sp[-1] = f2u((float)(int32_t)sp[-1]);
        tsp[-1] = T_NBR;
    } else if (tsp[-1] == T_STR) error("Expected a number");
    pc++;
    DISPATCH_NEXT();

L_DYN_TO_BOOL: {
    uint8_t t = tsp[-1];
    if (t == T_INT) sp[-1] = (sp[-1] != 0u);
    else if (t == T_NBR) sp[-1] = !McpFastFloatIsZero(u2f(sp[-1]));
    else error("Expected a number");
    tsp[-1] = T_INT;
    pc++;
    DISPATCH_NEXT();
}

L_NOT: {
    uint8_t t = pc->a ? pc->a : tsp[-1];
    if (t == T_INT) sp[-1] = (sp[-1] == 0u);
    else if (t == T_NBR) sp[-1] = McpFastFloatIsZero(u2f(sp[-1]));
    else error("Expected a number");
    tsp[-1] = T_INT;
    pc++;
    DISPATCH_NEXT();
}

L_INEG:
    sp[-1] = (uint32_t)(-(int32_t)sp[-1]);
    pc++;
    DISPATCH_NEXT();

L_IADD:
    sp[-2] = (uint32_t)((int32_t)sp[-2] + (int32_t)sp[-1]);
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_ISUB:
    sp[-2] = (uint32_t)((int32_t)sp[-2] - (int32_t)sp[-1]);
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_IMUL:
    sp[-2] = (uint32_t)((int32_t)sp[-2] * (int32_t)sp[-1]);
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_IIDIV: {
    int32_t d = (int32_t)sp[-1];
    int32_t a = (int32_t)sp[-2];
    if (__builtin_expect(d == 0, 0)) error("Divide by zero");
    if (__builtin_expect(a == INT32_MIN && d == -1, 0)) error("Number too large");
    sp[-2] = (uint32_t)(a / d);
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();
}

L_IMOD: {
    int32_t d = (int32_t)sp[-1];
    int32_t a = (int32_t)sp[-2];
    if (__builtin_expect(d == 0, 0)) error("Divide by zero");
    sp[-2] = (a == INT32_MIN && d == -1) ? 0u : (uint32_t)(a % d);
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();
}

L_IPOW: {
    int32_t exp = (int32_t)sp[-1], base = (int32_t)sp[-2];
    sp--; tsp--;
    if (exp < 0) {
        sp[-1] = f2u(powf((float)base, (float)exp));
        tsp[-1] = T_NBR;
    } else {
        uint32_t val = 1, b = (uint32_t)base, p = (uint32_t)exp;
        for (; p; p >>= 1) { if (p & 1u) val *= b; b *= b; }
        sp[-1] = val;
        tsp[-1] = T_INT;
    }
    pc++;
    DISPATCH_NEXT();
}

L_IAND:
    sp[-2] &= sp[-1];
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_IOR:
    sp[-2] |= sp[-1];
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_IXOR:
    sp[-2] ^= sp[-1];
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_ISHL:
    if (__builtin_expect(sp[-1] >= 32u, 0)) error("Shift count must be 0 to 31");
    sp[-2] = sp[-2] << sp[-1];
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_ISHR:
    if (__builtin_expect(sp[-1] >= 32u, 0)) error("Shift count must be 0 to 31");
    sp[-2] = sp[-2] >> sp[-1];
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_IADD_K:
    sp[-1] = (uint32_t)((int32_t)sp[-1] + (int32_t)pc->s);
    pc++;
    DISPATCH_NEXT();

L_IEQ: sp[-2] = (sp[-2] == sp[-1]); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_INE: sp[-2] = (sp[-2] != sp[-1]); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_ILT: sp[-2] = ((int32_t)sp[-2] < (int32_t)sp[-1]); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_ILE: sp[-2] = ((int32_t)sp[-2] <= (int32_t)sp[-1]); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_IGT: sp[-2] = ((int32_t)sp[-2] > (int32_t)sp[-1]); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_IGE: sp[-2] = ((int32_t)sp[-2] >= (int32_t)sp[-1]); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();

L_FNEG:
    sp[-1] ^= 0x80000000u;
    pc++;
    DISPATCH_NEXT();

L_FADD:
    sp[-2] = f2u(fpga_add(u2f(sp[-2]), u2f(sp[-1])));
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_FSUB:
    sp[-2] = f2u(fpga_sub(u2f(sp[-2]), u2f(sp[-1])));
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_FMUL:
    sp[-2] = f2u(fpga_mul(u2f(sp[-2]), u2f(sp[-1])));
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_FDIV:
    sp[-2] = f2u(fpga_div(u2f(sp[-2]), u2f(sp[-1])));
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_FPOW:
    sp[-2] = f2u(powf(u2f(sp[-2]), u2f(sp[-1])));
    sp--; tsp--;
    pc++;
    DISPATCH_NEXT();

L_FEQ: sp[-2] = (McpFastFloatCompare(u2f(sp[-2]), u2f(sp[-1])) == 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_FNE: sp[-2] = (McpFastFloatCompare(u2f(sp[-2]), u2f(sp[-1])) != 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_FLT: sp[-2] = (McpFastFloatCompare(u2f(sp[-2]), u2f(sp[-1])) < 0);  sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_FLE: sp[-2] = (McpFastFloatCompare(u2f(sp[-2]), u2f(sp[-1])) <= 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_FGT: sp[-2] = (McpFastFloatCompare(u2f(sp[-2]), u2f(sp[-1])) > 0);  sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_FGE: sp[-2] = (McpFastFloatCompare(u2f(sp[-2]), u2f(sp[-1])) >= 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();

L_SADD: {
    const char *s1 = (const char *)(uintptr_t)sp[-2];
    const char *s2 = (const char *)(uintptr_t)sp[-1];
    unsigned l1 = (unsigned char)s1[0], l2 = (unsigned char)s2[0];
    if (l1 + l2 > MAXSTRLEN) error("String too long");
    char *dst = GetTempStrMemory();
    Mstrcpy(dst, (char *)s1);
    Mstrcat(dst, (char *)s2);
    sp[-2] = (uint32_t)(uintptr_t)dst;
    sp--; tsp--;
    tsp[-1] = T_STR;
    pc++;
    DISPATCH_NEXT();
}

L_SEQ: sp[-2] = (Mstrcmp((char *)(uintptr_t)sp[-2], (char *)(uintptr_t)sp[-1]) == 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_SNE: sp[-2] = (Mstrcmp((char *)(uintptr_t)sp[-2], (char *)(uintptr_t)sp[-1]) != 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_SLT: sp[-2] = (Mstrcmp((char *)(uintptr_t)sp[-2], (char *)(uintptr_t)sp[-1]) < 0);  sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_SLE: sp[-2] = (Mstrcmp((char *)(uintptr_t)sp[-2], (char *)(uintptr_t)sp[-1]) <= 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_SGT: sp[-2] = (Mstrcmp((char *)(uintptr_t)sp[-2], (char *)(uintptr_t)sp[-1]) > 0);  sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();
L_SGE: sp[-2] = (Mstrcmp((char *)(uintptr_t)sp[-2], (char *)(uintptr_t)sp[-1]) >= 0); sp--; tsp--; tsp[-1] = T_INT; pc++; DISPATCH_NEXT();

L_DYN_NEG:
    sp[-1] = vm_dyn_neg(sp[-1], &tsp[-1]);
    pc++;
    DISPATCH_NEXT();

L_DYN_BINOP: {
    uint8_t lt = (uint8_t)(pc->u & 0xF);
    uint8_t rt = (uint8_t)((pc->u >> 4) & 0xF);
    if (!lt) lt = tsp[-2];
    if (!rt) rt = tsp[-1];
    uint8_t ot = 0;
    sp[-2] = vm_dyn_binop(pc->a, sp[-2], lt, sp[-1], rt, &ot);
    sp--; tsp--;
    tsp[-1] = ot;
    pc++;
    DISPATCH_NEXT();
}

L_VGET_I: {
    int32_t *vp = (int32_t *)vm_get_var_ptr(pc->u, 0, 1, T_INT);
    *sp++ = (uint32_t)*vp;
    *tsp++ = T_INT;
    pc++;
    DISPATCH_NEXT();
}

L_VGET_F: {
    float *vp = (float *)vm_get_var_ptr(pc->u, 0, 1, T_NBR);
    *sp++ = f2u(*vp);
    *tsp++ = T_NBR;
    pc++;
    DISPATCH_NEXT();
}

L_VGET_S: {
    char **vp = (char **)vm_get_var_ptr(pc->u, 0, 1, T_STR);
    *sp++ = (uint32_t)(uintptr_t)*vp;
    *tsp++ = T_STR;
    pc++;
    DISPATCH_NEXT();
}

L_VGET_DYN: {
    void *vp = vm_get_var_ptr(pc->u, 0, 1, VM_T_DYN);
    const McpVmVar *v = &McpAot.vars[pc->u];
    uint8_t rt = v->resolved_type;
    *sp++ = (rt == T_STR) ? (uint32_t)(uintptr_t)*(char **)vp : *(uint32_t *)vp;
    *tsp++ = rt;
    pc++;
    DISPATCH_NEXT();
}

L_VSET_I: {
    int32_t *vp = (int32_t *)vm_get_var_ptr(pc->u, 1, 1, T_INT);
    *vp = (int32_t)*--sp;
    tsp--;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_VSET_F: {
    float *vp = (float *)vm_get_var_ptr(pc->u, 1, 1, T_NBR);
    *vp = u2f(*--sp);
    tsp--;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_VSET_S: {
    char **vp = (char **)vm_get_var_ptr(pc->u, 1, 1, T_STR);
    const McpVmVar *v = &McpAot.vars[pc->u];
    char *src = (char *)(uintptr_t)*--sp;
    tsp--;
    if ((unsigned char)*src > v->max_len) error("String too long");
    Mstrcpy(*vp, src);
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_VSET_DYN: {
    void *vp = vm_get_var_ptr(pc->u, 1, 1, VM_T_DYN);
    const McpVmVar *v = &McpAot.vars[pc->u];
    uint8_t vt = v->resolved_type;
    uint32_t val = *--sp;
    uint8_t rt = *--tsp;
    if (vt == T_STR) {
        if (rt != T_STR) error("Incompatible types");
        if ((unsigned char)*(char *)(uintptr_t)val > v->max_len) error("String too long");
        Mstrcpy(*(char **)vp, (char *)(uintptr_t)val);
    } else if (vt == T_INT) {
        if (rt == T_STR) error("Expected a number");
        *(int32_t *)vp = (rt == T_INT) ? (int32_t)val : (int32_t)FloatToInt32(u2f(val));
    } else {
        if (rt == T_STR) error("Expected a number");
        *(float *)vp = (rt == T_NBR) ? u2f(val) : (float)(int32_t)val;
    }
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_VINC_I: {
    int32_t *vp = (int32_t *)vm_get_var_ptr(pc->u, 1, 1, T_INT);
    int32_t res;
    if (__builtin_expect(__builtin_add_overflow(*vp, (int8_t)pc->a, &res), 0))
        error("Integer overflow");
    *vp = res;
    pc++;
    DISPATCH_NEXT();
}

L_VPTR: {
    void *vp = vm_get_var_ptr(pc->u, 0, 1, (int)pc->a);
    const McpVmVar *v = &McpAot.vars[pc->u];
    *sp++ = (v->flags & (VM_VAR_IS_RECORD | VM_VAR_IS_STR)) ? (uint32_t)(uintptr_t)v->data_ptr : (uint32_t)(uintptr_t)vp;
    *tsp++ = T_INT;
    pc++;
    DISPATCH_NEXT();
}

L_LGET_I:
L_LGET_F:
    *sp++ = *vm_fast_ptrs[vm_local_base + pc->u];
    *tsp++ = (pc->op == VM_OP_LGET_I) ? T_INT : T_NBR;
    pc++;
    DISPATCH_NEXT();

L_LSET_I:
L_LSET_F:
    *vm_fast_ptrs[vm_local_base + pc->u] = *--sp;
    tsp--;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();

L_LINC_I: {
    int32_t *lp = (int32_t *)vm_fast_ptrs[vm_local_base + pc->u];
    int32_t res;
    if (__builtin_expect(__builtin_add_overflow(*lp, (int8_t)pc->a, &res), 0))
        error("Integer overflow");
    *lp = res;
    pc++;
    DISPATCH_NEXT();
}

L_LPTR:
    *sp++ = (uint32_t)(uintptr_t)vm_fast_ptrs[vm_local_base + pc->u];
    *tsp++ = T_INT;
    pc++;
    DISPATCH_NEXT();

L_AGET1_I: {
    McpVmVar *v;
    int32_t *arr = (int32_t *)vm_get_array_base(pc->u, &v);
    int32_t ix = (int32_t)sp[-1];
    uint32_t uidx = (uint32_t)(ix - OptionBase);
    if (__builtin_expect(uidx > (uint32_t)v->dim0_span || v->ndims != 1, 0)) vm_array_bounds_err(ix, v->ndims != 1);
    sp[-1] = (uint32_t)arr[uidx];
    tsp[-1] = T_INT;
    pc++;
    DISPATCH_NEXT();
}

L_AGET1_F: {
    McpVmVar *v;
    uint32_t *arr = (uint32_t *)vm_get_array_base(pc->u, &v);
    int32_t ix = (int32_t)sp[-1];
    uint32_t uidx = (uint32_t)(ix - OptionBase);
    if (__builtin_expect(uidx > (uint32_t)v->dim0_span || v->ndims != 1, 0)) vm_array_bounds_err(ix, v->ndims != 1);
    sp[-1] = arr[uidx];
    tsp[-1] = T_NBR;
    pc++;
    DISPATCH_NEXT();
}

L_AGET1_S: {
    McpVmVar *v;
    unsigned char *arr = (unsigned char *)vm_get_array_base(pc->u, &v);
    int32_t ix = (int32_t)sp[-1];
    uint32_t uidx = (uint32_t)(ix - OptionBase);
    if (__builtin_expect(uidx > (uint32_t)v->dim0_span || v->ndims != 1, 0)) vm_array_bounds_err(ix, v->ndims != 1);
    sp[-1] = (uint32_t)(uintptr_t)(arr + uidx * v->elem_size);
    tsp[-1] = T_STR;
    pc++;
    DISPATCH_NEXT();
}

L_ASET1_I: {
    McpVmVar *v;
    int32_t *arr = (int32_t *)vm_get_array_base(pc->u, &v);
    if (__builtin_expect(vartbl[v->slot].type & T_CONST, 0)) error("Cannot change a constant");
    uint32_t val = *--sp; tsp--;
    int32_t ix = (int32_t)*--sp; tsp--;
    uint32_t uidx = (uint32_t)(ix - OptionBase);
    if (__builtin_expect(uidx > (uint32_t)v->dim0_span || v->ndims != 1, 0)) vm_array_bounds_err(ix, v->ndims != 1);
    arr[uidx] = (int32_t)val;
    vm_stmt_pin = -1;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_ASET1_F: {
    McpVmVar *v;
    uint32_t *arr = (uint32_t *)vm_get_array_base(pc->u, &v);
    if (__builtin_expect(vartbl[v->slot].type & T_CONST, 0)) error("Cannot change a constant");
    uint32_t val = *--sp; tsp--;
    int32_t ix = (int32_t)*--sp; tsp--;
    uint32_t uidx = (uint32_t)(ix - OptionBase);
    if (__builtin_expect(uidx > (uint32_t)v->dim0_span || v->ndims != 1, 0)) vm_array_bounds_err(ix, v->ndims != 1);
    arr[uidx] = val;
    vm_stmt_pin = -1;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_ASET1_S: {
    McpVmVar *v;
    unsigned char *arr = (unsigned char *)vm_get_array_base(pc->u, &v);
    if (__builtin_expect(vartbl[v->slot].type & T_CONST, 0)) error("Cannot change a constant");
    char *src = (char *)(uintptr_t)*--sp; tsp--;
    int32_t ix = (int32_t)*--sp; tsp--;
    uint32_t uidx = (uint32_t)(ix - OptionBase);
    if (__builtin_expect(uidx > (uint32_t)v->dim0_span || v->ndims != 1, 0)) vm_array_bounds_err(ix, v->ndims != 1);
    if ((unsigned char)*src > v->max_len) error("String too long");
    Mstrcpy((char *)(arr + uidx * v->elem_size), src);
    vm_stmt_pin = -1;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_AGET2_I:
L_AGET2_F: {
    McpVmVar *v;
    uint32_t *arr = (uint32_t *)vm_get_array_base(pc->u, &v);
    int32_t i0 = (int32_t)sp[-2], i1 = (int32_t)sp[-1];
    uint32_t u0 = (uint32_t)(i0 - OptionBase);
    uint32_t u1 = (uint32_t)(i1 - OptionBase);
    if (__builtin_expect(v->ndims != 2 || u0 > (uint32_t)v->dim0_span || u1 >= (uint32_t)v->stride1, 0))
        vm_array_bounds_err((i0 < OptionBase || i0 > 32767) ? i0 : i1, v->ndims != 2);
    sp[-2] = arr[u1 * ((uint32_t)v->dim0_span + 1u) + u0];
    sp--; tsp--;
    tsp[-1] = (pc->op == VM_OP_AGET2_I) ? T_INT : T_NBR;
    pc++;
    DISPATCH_NEXT();
}

L_ASET2_I:
L_ASET2_F: {
    McpVmVar *v;
    uint32_t *arr = (uint32_t *)vm_get_array_base(pc->u, &v);
    if (__builtin_expect(vartbl[v->slot].type & T_CONST, 0)) error("Cannot change a constant");
    uint32_t val = *--sp; tsp--;
    int32_t i1 = (int32_t)*--sp; tsp--;
    int32_t i0 = (int32_t)*--sp; tsp--;
    uint32_t u1 = (uint32_t)(i1 - OptionBase);
    uint32_t u0 = (uint32_t)(i0 - OptionBase);
    if (__builtin_expect(v->ndims != 2 || u0 > (uint32_t)v->dim0_span || u1 >= (uint32_t)v->stride1, 0))
        vm_array_bounds_err((i0 < OptionBase || i0 > 32767) ? i0 : i1, v->ndims != 2);
    arr[u1 * ((uint32_t)v->dim0_span + 1u) + u0] = val;
    vm_stmt_pin = -1;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_AGETN: {
    McpVmVar *v;
    vm_get_array_base(pc->u, &v);
    int nd = pc->a;
    void *ep = vm_index_nd(v, nd, sp - nd);
    sp -= (nd - 1); tsp -= (nd - 1);
    if (v->resolved_type == T_STR) sp[-1] = (uint32_t)(uintptr_t)ep;
    else sp[-1] = *(uint32_t *)ep;
    tsp[-1] = v->resolved_type;
    pc++;
    DISPATCH_NEXT();
}

L_ASETN: {
    McpVmVar *v;
    vm_get_array_base(pc->u, &v);
    if (__builtin_expect(vartbl[v->slot].type & T_CONST, 0)) error("Cannot change a constant");
    uint32_t val = *--sp; uint8_t rt = *--tsp;
    int nd = pc->a;
    void *ep = vm_index_nd(v, nd, sp - nd);
    sp -= nd; tsp -= nd;
    if (v->resolved_type == T_STR) {
        if (rt != T_STR) error("Incompatible types");
        if ((unsigned char)*(char *)(uintptr_t)val > v->max_len) error("String too long");
        Mstrcpy((char *)ep, (char *)(uintptr_t)val);
    } else if (v->resolved_type == T_INT) {
        if (rt == T_STR) error("Expected a number");
        *(int32_t *)ep = (rt == T_INT) ? (int32_t)val : (int32_t)FloatToInt32(u2f(val));
    } else {
        if (rt == T_STR) error("Expected a number");
        *(float *)ep = (rt == T_NBR) ? u2f(val) : (float)(int32_t)val;
    }
    vm_stmt_pin = -1;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_APTRN: {
    McpVmVar *v;
    vm_get_array_base(pc->u, &v);
    int nd = pc->a;
    void *ep = vm_index_nd(v, nd, sp - nd);
    sp -= (nd - 1); tsp -= (nd - 1);
    sp[-1] = (uint32_t)(uintptr_t)ep;
    tsp[-1] = T_INT;
    pc++;
    DISPATCH_NEXT();
}

L_PIN_ARRAY: {
    McpVmVar *v;
    vm_get_array_base(pc->u, &v);
    vm_stmt_pin = (int16_t)v->slot;
    pc++;
    DISPATCH_NEXT();
}

L_PTR_ADD:
    sp[-1] += pc->u;
    pc++;
    DISPATCH_NEXT();

L_PTR_IDX1: {
    const McpVmArrDim *ad = &McpAot.arrdims[pc->u];
    int32_t ix = (int32_t)*--sp; tsp--;
    int32_t bound = ArrayBound(ad->upper[0]);
    if (__builtin_expect(ix < OptionBase || ix > bound, 0)) vm_array_bounds_err(ix, 0);
    sp[-1] += (uint32_t)(ix - OptionBase) * ad->stride;
    pc++;
    DISPATCH_NEXT();
}

L_PTR_IDXN: {
    const McpVmArrDim *ad = &McpAot.arrdims[pc->u];
    int nd = pc->a;
    uint32_t *idx = sp - nd;
    uint32_t flat = 0, stride = 1;
    for (int d = 0; d < nd; d++) {
        int32_t ix = (int32_t)idx[d];
        int32_t bound = ArrayBound(ad->upper[d]);
        if (__builtin_expect(ix < OptionBase || ix > bound, 0)) vm_array_bounds_err(ix, 0);
        flat += (uint32_t)(ix - OptionBase) * stride;
        stride *= (uint32_t)(bound + 1 - OptionBase);
    }
    sp -= nd; tsp -= nd;
    sp[-1] += flat * ad->stride;
    pc++;
    DISPATCH_NEXT();
}

L_PTR_LOAD_I:
    sp[-1] = *(uint32_t *)(uintptr_t)sp[-1];
    tsp[-1] = T_INT;
    pc++;
    DISPATCH_NEXT();

L_PTR_LOAD_F:
    sp[-1] = *(uint32_t *)(uintptr_t)sp[-1];
    tsp[-1] = T_NBR;
    pc++;
    DISPATCH_NEXT();

L_PTR_LOAD_S:
    tsp[-1] = T_STR;
    pc++;
    DISPATCH_NEXT();

L_PTR_STORE_I:
L_PTR_STORE_F: {
    uint32_t val = *--sp; tsp--;
    void *dst = (void *)(uintptr_t)*--sp; tsp--;
    *(uint32_t *)dst = val;
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_PTR_STORE_S: {
    char *src = (char *)(uintptr_t)*--sp; tsp--;
    char *dst = (char *)(uintptr_t)*--sp; tsp--;
    if ((unsigned char)*src > pc->a) error("String too long");
    Mstrcpy(dst, src);
    if (TempMemoryIsChanged) ClearTempMemory();
    pc++;
    DISPATCH_NEXT();
}

L_JMP:
    if (pc->a && __builtin_expect(--abort_poll <= 0, 0)) {
        abort_poll = 64;
        const McpVmInsn *tpc = McpAot.code + pc->u;
        vm_check_interrupts(&tpc);
        pc = tpc;
        DISPATCH_NEXT();
    }
    pc = McpAot.code + pc->u;
    DISPATCH_NEXT();

L_JZ_I: {
    uint32_t v = *--sp; tsp--;
    if (!v) {
        if (pc->a && __builtin_expect(--abort_poll <= 0, 0)) {
            abort_poll = 64;
            const McpVmInsn *tpc = McpAot.code + pc->u;
            vm_check_interrupts(&tpc);
            pc = tpc;
            DISPATCH_NEXT();
        }
        pc = McpAot.code + pc->u;
    } else pc++;
    DISPATCH_NEXT();
}

L_JNZ_I: {
    uint32_t v = *--sp; tsp--;
    if (v) {
        if (pc->a && __builtin_expect(--abort_poll <= 0, 0)) {
            abort_poll = 64;
            const McpVmInsn *tpc = McpAot.code + pc->u;
            vm_check_interrupts(&tpc);
            pc = tpc;
            DISPATCH_NEXT();
        }
        pc = McpAot.code + pc->u;
    } else pc++;
    DISPATCH_NEXT();
}

L_JZ_F: {
    float v = u2f(*--sp); tsp--;
    if (McpFastFloatIsZero(v)) {
        if (pc->a && __builtin_expect(--abort_poll <= 0, 0)) {
            abort_poll = 64;
            const McpVmInsn *tpc = McpAot.code + pc->u;
            vm_check_interrupts(&tpc);
            pc = tpc;
            DISPATCH_NEXT();
        }
        pc = McpAot.code + pc->u;
    } else pc++;
    DISPATCH_NEXT();
}

L_JNZ_F: {
    float v = u2f(*--sp); tsp--;
    if (!McpFastFloatIsZero(v)) {
        if (pc->a && __builtin_expect(--abort_poll <= 0, 0)) {
            abort_poll = 64;
            const McpVmInsn *tpc = McpAot.code + pc->u;
            vm_check_interrupts(&tpc);
            pc = tpc;
            DISPATCH_NEXT();
        }
        pc = McpAot.code + pc->u;
    } else pc++;
    DISPATCH_NEXT();
}

L_JZ_DYN: {
    uint32_t v = *--sp; uint8_t t = *--tsp;
    int zero = (t == T_INT) ? (v == 0u) : ((t == T_NBR) ? McpFastFloatIsZero(u2f(v)) : (error("Expected a number"), 0));
    if (zero) pc = McpAot.code + pc->u; else pc++;
    DISPATCH_NEXT();
}

L_JNZ_DYN: {
    uint32_t v = *--sp; uint8_t t = *--tsp;
    int nz = (t == T_INT) ? (v != 0u) : ((t == T_NBR) ? !McpFastFloatIsZero(u2f(v)) : (error("Expected a number"), 0));
    if (nz) pc = McpAot.code + pc->u; else pc++;
    DISPATCH_NEXT();
}

L_GOSUB: {
    if (gosubindex >= MAXGOSUB) error("Too many nested GOSUB");
    uint16_t cur_idx = (uint16_t)(pc - McpAot.code);
    const McpVmSpan *s = span_for_pc(cur_idx);
    char *stmt = s ? (char *)ProgMemory + s->stmt_off : CurrentLinePtr;
    errorstack[gosubindex] = s ? (char *)ProgMemory + McpAot.lines[s->line_idx] : CurrentLinePtr;
    char *ret_stmt = stmt;
    if (ret_stmt) skipelement(ret_stmt);
    vm_gosub_ret_pc[gosubindex] = cur_idx + 1;
    gosubstack[gosubindex++] = ret_stmt;
    LocalIndex++;
    vm_local_epoch++;
    pc = McpAot.code + pc->u;
    DISPATCH_NEXT();
}

L_RETURN: {
    if (gosubindex == 0 || gosubstack[gosubindex - 1] == NULL) error("Nothing to return to");
    if (TempMemoryIsChanged) ClearTempMemory();
    ClearVars(LocalIndex--);
    TempMemoryIsChanged = true;
    vm_local_epoch++;
    gosubindex--;
    uint16_t ret_pc = vm_gosub_ret_pc[gosubindex];
    CurrentLinePtr = errorstack[gosubindex];
    if (ret_pc) {
        vm_gosub_ret_pc[gosubindex] = 0;
        pc = McpAot.code + ret_pc;
    } else if (!pc_for_stmt(gosubstack[gosubindex], &ret_pc)) {
        nextstmt = gosubstack[gosubindex];
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        return 0;
    } else {
        pc = McpAot.code + ret_pc;
    }
    DISPATCH_NEXT();
}

L_IRETURN: {
    if (!InterruptReturn) error("Not in interrupt");
    McpUnwindTick();
    if (TempMemoryIsChanged) ClearTempMemory();
    vm_local_epoch++;
    uint16_t rpc = 0;
    if (!pc_for_stmt(nextstmt, &rpc)) {
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        return 0;
    }
    pc = McpAot.code + rpc;
    DISPATCH_NEXT();
}

L_FOR_INIT: {
    const McpVmForDesc *fd = &McpAot.for_descs[pc->u];
    uint32_t step = fd->has_step ? *--sp : (fd->is_float ? f2u(1.0f) : 1u);
    if (fd->has_step) tsp--;
    uint32_t limit = *--sp; tsp--;
    uint32_t start = *--sp; tsp--;

    void *vptr = fd->is_fast_local
        ? (void *)vm_fast_ptrs[vm_local_base + fd->var_id]
        : vm_get_var_ptr(fd->var_id, 1, 1, fd->is_float ? T_NBR : T_INT);

    // Deduplicate existing FOR frame on the same variable at this LocalIndex
    for (int i = 0; i < forindex; i++) {
        if (forstack[i].var == vptr && forstack[i].level == LocalIndex) {
            for (int k = i; k < forindex - 1; k++) {
                forstack[k] = forstack[k + 1];
                vm_for_back_pc[k] = vm_for_back_pc[k + 1];
                vm_for_skip_pc[k] = vm_for_skip_pc[k + 1];
            }
            forindex--;
            break;
        }
    }
    if (forindex >= MAXFORLOOPS) error("Too many nested FOR loops");

    int skip;
    forstack[forindex].var = vptr;
    forstack[forindex].level = (char)LocalIndex;
    forstack[forindex].vartype = fd->is_float ? T_NBR : T_INT;
    if (fd->is_float) {
        *(float *)vptr = u2f(start);
        forstack[forindex].tovalue.f = u2f(limit);
        forstack[forindex].stepvalue.f = u2f(step);
        int cs = McpFastFloatCompare(u2f(step), 0.0f);
        int cv = McpFastFloatCompare(u2f(start), u2f(limit));
        skip = (cs >= 0 && cv > 0) || (cs < 0 && cv < 0);
    } else {
        *(int32_t *)vptr = (int32_t)start;
        forstack[forindex].tovalue.i = (int32_t)limit;
        forstack[forindex].stepvalue.i = (int32_t)step;
        skip = ((int32_t)step >= 0 && (int32_t)start > (int32_t)limit) ||
               ((int32_t)step < 0 && (int32_t)start < (int32_t)limit);
    }
    const McpVmSpan *ns = span_for_pc(fd->next_pc);
    forstack[forindex].forptr = NULL;
    forstack[forindex].nextptr = ns ? ((char *)ProgMemory + ns->stmt_off) : NULL;
    vm_for_back_pc[forindex] = fd->back_pc;
    vm_for_skip_pc[forindex] = fd->skip_pc;
    if (skip) {
        pc = McpAot.code + fd->skip_pc;
    } else {
        forindex++;
        pc++;
    }
    DISPATCH_NEXT();
}

L_FOR_NEXT: {
    const McpVmForDesc *fd = &McpAot.for_descs[pc->u];
    int idx = forindex - 1;
    if (__builtin_expect(idx < 0, 0)) error("Cannot find a matching FOR");
    int done;
    if (!fd->is_float) {
        int32_t *counter = (int32_t *)forstack[idx].var;
        int32_t step = fd->step_is_one ? 1 : forstack[idx].stepvalue.i;
        int32_t next;
        done = __builtin_add_overflow(*counter, step, &next);
        if (!done) *counter = next;
        done = done || (step >= 0 ? *counter > forstack[idx].tovalue.i : *counter < forstack[idx].tovalue.i);
    } else {
        float *counter = (float *)forstack[idx].var;
        float step = forstack[idx].stepvalue.f;
        float next = fpga_add(*counter, step);
        *counter = next;
        int cs = McpFastFloatCompare(step, 0.0f);
        int cv = McpFastFloatCompare(next, forstack[idx].tovalue.f);
        done = (cs >= 0 && cv > 0) || (cs < 0 && cv < 0);
    }
    if (!done) {
        if (__builtin_expect(--abort_poll <= 0, 0)) {
            abort_poll = 64;
            const McpVmInsn *tpc = McpAot.code + fd->back_pc;
            vm_check_interrupts(&tpc);
            pc = tpc;
            DISPATCH_NEXT();
        }
        pc = McpAot.code + fd->back_pc;
    } else {
        forindex = idx;
        pc++;
    }
    DISPATCH_NEXT();
}

L_FOR_EXIT:
    if (forindex <= 0) error("No FOR loop is in effect");
    forindex--;
    pc = McpAot.code + pc->u;
    DISPATCH_NEXT();

L_CALL_ARG_VAL:
    tsp[-1] = pc->a;
    pc++;
    DISPATCH_NEXT();

L_CALL_ARG_REF:
    tsp[-1] = (uint8_t)(pc->a | T_PTR);
    pc++;
    DISPATCH_NEXT();

L_CALL_FAST: {
    uint16_t sub_id = pc->u;
    uint8_t nargs = pc->a;
    const McpVmRoutine *r = &McpAot.routines[sub_id];
    uint16_t base = vm_local_top;
    uint16_t slot_off = r->is_fun ? 1 : 0;
    if (__builtin_expect(vm_fp >= VM_MAX_FRAMES ||
        base + slot_off + r->local_count > VM_FAST_CELL_POOL, 0))
        error("Too many nested GOSUB");

    VmCallFrame *fr = &vm_frames[vm_fp++];
    fr->ret_pc = (uint16_t)((pc - McpAot.code) + 1);
    fr->ret_sp = (uint16_t)(sp - vm_stack) - nargs;
    fr->rout_id = sub_id;
    fr->prev_local_base = vm_local_base;
    fr->prev_local_top = vm_local_top;
    fr->prev_forindex = (uint16_t)forindex;
    fr->prev_doindex = (uint16_t)doindex;
    fr->prev_gosubindex = (uint16_t)gosubindex;
    fr->pinned_slot = vm_stmt_pin;
    fr->is_vartbl = 0;
    fr->is_fun = r->is_fun;
    fr->entered_from_legacy = 0;
    fr->is_interrupt = 0;
    fr->has_prev_sub = 0;
    fr->clear_vartbl = 0;
    fr->ret_type = r->return_type;
    fr->ret_val = (r->return_type == T_NBR) ? f2u(0.0f) : 0u;
    vm_stmt_pin = -1;

    uint32_t *args = sp - nargs;
    uint8_t *argt = tsp - nargs;
    sp = args;
    tsp = argt;

    if (r->is_fun) {
        vm_fast_cells[base] = fr->ret_val;
        vm_fast_ptrs[base] = &vm_fast_cells[base];
    }
    for (uint8_t i = 0; i < r->local_count; i++) {
        uint16_t cell = base + slot_off + i;
        if (i < nargs && (argt[i] & T_PTR)) {
            vm_fast_ptrs[cell] = (uint32_t *)(uintptr_t)args[i];
        } else {
            vm_fast_cells[cell] = (i < nargs) ? args[i] : ((McpAot.locals_pool[r->local_start + i].type == T_NBR) ? f2u(0.0f) : 0u);
            vm_fast_ptrs[cell] = &vm_fast_cells[cell];
        }
    }
    vm_local_base = base;
    vm_local_top = base + slot_off + r->local_count;
    LocalIndex++;
    if (__builtin_expect(single_span, 0)) {
        uint16_t ret_pc = fr->ret_pc;
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        int rc = vm_run_loop(r->entry_pc, vm_fp);
        sp = vm_stack + vm_sp;
        tsp = vm_types + vm_sp;
        vm_active_pc = pc;
        if (rc == 0) return 0;
        pc = McpAot.code + ret_pc;
        DISPATCH_NEXT();
    }
    if (__builtin_expect(--abort_poll <= 0, 0)) {
        abort_poll = 64;
        const McpVmInsn *tpc = McpAot.code + r->entry_pc;
        vm_check_interrupts(&tpc);
        pc = tpc;
        DISPATCH_NEXT();
    }
    pc = McpAot.code + r->entry_pc;
    DISPATCH_NEXT();
}

L_CALL_VARTBL: {
    uint16_t sub_id = pc->u;
    uint8_t nargs = pc->a;
    const McpVmRoutine *r = &McpAot.routines[sub_id];
    if (__builtin_expect(vm_fp >= VM_MAX_FRAMES || gosubindex >= MAXGOSUB, 0))
        error("Too many nested GOSUB");

    VmCallFrame *fr = &vm_frames[vm_fp++];
    fr->ret_pc = (uint16_t)((pc - McpAot.code) + 1);
    fr->ret_sp = (uint16_t)(sp - vm_stack) - nargs;
    fr->rout_id = sub_id;
    fr->prev_local_base = vm_local_base;
    fr->prev_local_top = vm_local_top;
    fr->prev_forindex = (uint16_t)forindex;
    fr->prev_doindex = (uint16_t)doindex;
    fr->prev_gosubindex = (uint16_t)gosubindex;
    fr->pinned_slot = vm_stmt_pin;
    fr->is_vartbl = 1;
    fr->is_fun = r->is_fun;
    fr->entered_from_legacy = 0;
    fr->is_interrupt = 0;
    fr->has_prev_sub = 1;
    fr->clear_vartbl = 0;
    memcpy(fr->prev_sub_name, CurrentSubFunName, sizeof(CurrentSubFunName));
    fr->ret_type = r->return_type;
    fr->ret_val = 0;
    vm_stmt_pin = -1;

    {
        char *h = (char *)ProgMemory + r->header_off;
        skipspace(h);
        int sn = 0;
        while (isnamechar((unsigned char)*h) && sn < MAXVARLEN) CurrentSubFunName[sn++] = *h++;
        CurrentSubFunName[sn] = 0;
    }

    uint32_t *args = sp - nargs;
    uint8_t *argt = tsp - nargs;
    sp = args;
    tsp = argt;

    LocalIndex++;
    vm_local_epoch++;

    // Bind function return slot in vartbl[] if is_fun
    if (r->is_fun) {
        char fnbuf[MAXVARLEN + 4];
        char *h = (char *)ProgMemory + r->header_off;
        skipspace(h);
        int fl = 0;
        while (isnamechar((unsigned char)*h) && fl < MAXVARLEN) fnbuf[fl++] = *h++;
        if (r->return_type == T_INT) fnbuf[fl++] = '%';
        else if (r->return_type == T_STR) fnbuf[fl++] = '$';
        else if (r->return_type == T_NBR) fnbuf[fl++] = '!';
        fnbuf[fl] = 0;
        findvar(fnbuf, V_FIND | V_DIM_VAR | V_LOCAL | V_EMPTY_OK | V_FUNCT | (r->return_type & (T_INT | T_NBR | T_STR)));
        fr->fun_var_slot = (uint16_t)VarIndex;
        if (r->return_type == T_STR) {
            FreeMemory(vartbl[VarIndex].val.s);
            vartbl[VarIndex].type |= T_PTR;
            LocalIndex--;
            vartbl[VarIndex].val.s = GetTempMemory(STRINGSIZE);
            LocalIndex++;
        }
    }

    // Populate parameter variables in vartbl[]
    for (uint8_t i = 0; i < r->param_count; i++) {
        const McpVmLocalDesc *ld = &McpAot.locals_pool[r->local_start + i];
        char pbuf[MAXVARLEN + 4];
        memcpy(pbuf, ld->name, ld->name_len);
        int pl = ld->name_len;
        if (ld->type == T_INT) pbuf[pl++] = '%';
        else if (ld->type == T_NBR) pbuf[pl++] = '!';
        else if (ld->type == T_STR) pbuf[pl++] = '$';
        pbuf[pl] = 0;
        findvar(pbuf, V_FIND | V_DIM_VAR | V_LOCAL | V_EMPTY_OK | ld->type);
        if (i < nargs) {
            if (argt[i] & T_PTR) {
                if ((ld->type & T_STR) && vartbl[VarIndex].val.s)
                    FreeMemory(vartbl[VarIndex].val.s);
                vartbl[VarIndex].val.s = (char *)(uintptr_t)args[i];
                vartbl[VarIndex].type |= T_PTR;
            } else if (ld->type == T_STR) {
                Mstrcpy(vartbl[VarIndex].val.s, (char *)(uintptr_t)args[i]);
            } else if (ld->type == T_INT) {
                vartbl[VarIndex].val.i = (int32_t)args[i];
            } else {
                vartbl[VarIndex].val.f = u2f(args[i]);
            }
        }
    }

    if (__builtin_expect(single_span, 0)) {
        uint16_t ret_pc = fr->ret_pc;
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        int rc = vm_run_loop(r->entry_pc, vm_fp);
        sp = vm_stack + vm_sp;
        tsp = vm_types + vm_sp;
        vm_active_pc = pc;
        if (rc == 0) return 0;
        pc = McpAot.code + ret_pc;
        DISPATCH_NEXT();
    }
    if (__builtin_expect(--abort_poll <= 0, 0)) {
        abort_poll = 64;
        const McpVmInsn *tpc = McpAot.code + r->entry_pc;
        vm_check_interrupts(&tpc);
        pc = tpc;
        DISPATCH_NEXT();
    }
    pc = McpAot.code + r->entry_pc;
    DISPATCH_NEXT();
}

L_RET_SUB: {
    if (__builtin_expect(vm_fp == 0, 0)) {
        if (InterruptReturn) {
            McpUnwindTick();
            if (TempMemoryIsChanged) ClearTempMemory();
            vm_local_epoch++;
            uint16_t rpc = 0;
            if (pc_for_stmt(nextstmt, &rpc)) {
                pc = McpAot.code + rpc;
                DISPATCH_NEXT();
            }
            vm_sp = (uint16_t)(sp - vm_stack);
            vm_active_pc = NULL;
            return 0;
        }
        error("Nothing to return to");
    }
    VmCallFrame *fr = &vm_frames[--vm_fp];
    if (fr->is_interrupt) {
        if (!fr->is_vartbl) {
            vm_local_base = fr->prev_local_base;
            vm_local_top = fr->prev_local_top;
        }
        McpUnwindTick();
        if (TempMemoryIsChanged) ClearTempMemory();
        vm_local_epoch++;
        if (vm_fp < stop_fp) {
            vm_sp = (uint16_t)(sp - vm_stack);
            vm_active_pc = NULL;
            return 1;
        }
        uint16_t rpc = 0;
        if (!pc_for_stmt(nextstmt, &rpc)) {
            vm_sp = (uint16_t)(sp - vm_stack);
            vm_active_pc = NULL;
            return 0;
        }
        pc = McpAot.code + rpc;
        DISPATCH_NEXT();
    }
    if (fr->entered_from_legacy) {
        // Returning back into DefinedSubFun() / ExecuteProgram() wrapper
        if (fr->is_fun && !fr->is_vartbl) {
            uint32_t res = vm_fast_cells[vm_local_base];
            *(uint32_t *)&vartbl[fr->fun_var_slot].val = res;
        }
        vm_local_base = fr->prev_local_base;
        vm_local_top = fr->prev_local_top;
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        return 1;
    }

    uint32_t res = 0;
    if (fr->is_fun) {
        if (!fr->is_vartbl) {
            res = vm_fast_cells[vm_local_base];
        } else if (fr->ret_type == T_STR) {
            res = (uint32_t)(uintptr_t)vartbl[fr->fun_var_slot].val.s;
        } else {
            res = *(uint32_t *)&vartbl[fr->fun_var_slot].val;
        }
    }

    if (TempMemoryIsChanged) ClearTempMemory();
    if (fr->has_prev_sub) memcpy(CurrentSubFunName, fr->prev_sub_name, sizeof(CurrentSubFunName));
    if (fr->is_vartbl || fr->clear_vartbl) {
        ClearVars(LocalIndex--);
        vm_local_epoch++;
    } else {
        LocalIndex--;
    }
    if (!fr->is_vartbl) {
        vm_local_base = fr->prev_local_base;
        vm_local_top = fr->prev_local_top;
    }
    forindex = fr->prev_forindex;
    doindex = fr->prev_doindex;
    gosubindex = fr->prev_gosubindex;
    TempMemoryIsChanged = true;

    sp = vm_stack + fr->ret_sp;
    tsp = vm_types + fr->ret_sp;
    if (fr->is_fun) {
        *sp++ = res;
        *tsp++ = fr->ret_type;
    }
    if (vm_fp < stop_fp) {
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        return 1;
    }
    pc = McpAot.code + fr->ret_pc;
    DISPATCH_NEXT();
}

L_BUILTIN:
    vm_exec_builtin(pc->u, pc->a, &sp, &tsp);
    pc++;
    DISPATCH_NEXT();

L_LEGACY_FUN: {
    const McpLegacyFun *lf = &McpAot.legacy_funs[pc->u];
    uint16_t pc_idx = (uint16_t)(pc - McpAot.code);
    const McpVmSpan *s = span_for_pc(pc_idx);
    if (s) CurrentLinePtr = (char *)ProgMemory + McpAot.lines[s->line_idx];
    vm_sp = (uint16_t)(sp - vm_stack);
    vm_active_pc = NULL;

    char argbuf[STRINGSIZE];
    if (lf->arg_len && lf->arg_len < STRINGSIZE) {
        memcpy(argbuf, (char *)ProgMemory + lf->ep_off, lf->arg_len);
        argbuf[lf->arg_len] = 0;
        ep = argbuf;
    } else if (lf->arg_len) {
        ep = (char *)ProgMemory + lf->ep_off;
    } else {
        ep = (char *)ProgMemory + lf->ep_off;
    }
    targ = tokentbl[lf->tok_idx].type;
    tokentbl[lf->tok_idx].fptr();

    sp = vm_stack + vm_sp;
    tsp = vm_types + vm_sp;
    vm_active_pc = pc;
    if (targ & T_STR) {
        *sp++ = (uint32_t)(uintptr_t)sret;
        *tsp++ = T_STR;
    } else if (targ & T_INT) {
        *sp++ = (uint32_t)iret;
        *tsp++ = T_INT;
    } else {
        *sp++ = f2u(fret);
        *tsp++ = T_NBR;
    }
    pc++;
    DISPATCH_NEXT();
}

L_LEGACY_CMD: {
    const McpLegacyStmt *ls = &McpAot.legacy[pc->u];
    const McpVmSpan *s = span_for_pc((uint16_t)(pc - McpAot.code));
    CurrentLinePtr = s ? (char *)ProgMemory + McpAot.lines[s->line_idx] : (char *)ProgMemory + ls->stmt_off;
    char *stmt = (char *)ProgMemory + ls->stmt_off;
    char *expected_next = (char *)ProgMemory + ls->next_off;
    nextstmt = expected_next;
    cmdline = (ls->cmd_off != UINT32_MAX) ? (char *)ProgMemory + ls->cmd_off : stmt;
    vm_sp = (uint16_t)(sp - vm_stack);
    vm_active_pc = NULL;
    int prev_gosub = gosubindex;
    char saved_sub_name[MAXVARLEN + 1];
    memcpy(saved_sub_name, CurrentSubFunName, sizeof(saved_sub_name));

    if (ls->sub_idx != UINT16_MAX) {
        DefinedSubFun(false, stmt, ls->sub_idx, NULL, NULL, NULL, NULL);
    } else if (ls->cmd_idx != UINT16_MAX) {
        cmdtoken = ls->cmd_idx + C_BASETOKEN;
        targ = T_CMD;
        commandtbl[ls->cmd_idx].fptr();
        if (!single_span && commandtbl[ls->cmd_idx].fptr == cmd_on && OptionErrorSkip > 0)
            OptionErrorSkip--;
    } else {
        int sub_i = FindSubFun(stmt, false);
        if (sub_i >= 0) {
            DefinedSubFun(false, stmt, sub_i, NULL, NULL, NULL, NULL);
        } else {
            error("Unknown command");
        }
    }

    if (TempMemoryIsChanged) ClearTempMemory();
    while (nextstmt > stmt && nextstmt < expected_next) {
        struct McpVmStatement ins = McpVmFetch(nextstmt);
        if (ins.opcode == MCP_VM_SKIP) {
            nextstmt = ins.next;
            break;
        }
        nextstmt = ins.next;
        McpVmDispatch(&ins, true);
        if (!single_span && ins.opcode == MCP_VM_COMMAND &&
            commandtbl[ins.id].fptr == cmd_on && OptionErrorSkip > 0)
            OptionErrorSkip--;
        if (TempMemoryIsChanged) ClearTempMemory();
    }
    McpGraphicsFlush();
    vm_local_epoch++;

    sp = vm_stack + vm_sp;
    tsp = vm_types + vm_sp;
    vm_active_pc = pc;

    if (nextstmt == expected_next) {
        pc++;
        if (__builtin_expect(--abort_poll <= 0, 0)) {
            abort_poll = 64;
            vm_check_interrupts(&pc);
        }
        DISPATCH_NEXT();
    }
    // Control flow moved (ON GOTO, PAUSE interrupt, CHAIN, END, SELECT CASE, RETURN, etc.)
    if (!McpAot.compiled) {
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        return 0;
    }
    if ((nextstmt[0] == 0 && nextstmt[1] == 0) || (nextstmt[0] == (char)0xff && nextstmt[1] == (char)0xff)) {
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        return 1;
    }
    uint16_t target_pc = 0;
    if (vm_try_enter_interrupt_sub(nextstmt, &target_pc)) {
        if (single_span) {
            vm_sp = (uint16_t)(sp - vm_stack);
            vm_active_pc = NULL;
            int rc = vm_run_loop(target_pc, vm_fp);
            sp = vm_stack + vm_sp;
            tsp = vm_types + vm_sp;
            vm_active_pc = pc;
            if (rc == 0) return 0;
            pc = McpAot.code + ((uint16_t)(pc - McpAot.code) + 1);
            DISPATCH_NEXT();
        }
        pc = McpAot.code + target_pc;
        DISPATCH_NEXT();
    }
    uint16_t sub_id = 0;
    if (gosubindex == prev_gosub + 1 && gosubstack[gosubindex - 1] != NULL &&
        vm_find_sub_by_body(nextstmt, &sub_id)) {
        if (vm_fp >= VM_MAX_FRAMES) error("Too many nested SUB/FUN");
        target_pc = McpAot.routines[sub_id].entry_pc;
        VmCallFrame *fr = &vm_frames[vm_fp++];
        memset(fr, 0, sizeof(*fr));
        fr->ret_pc = (uint16_t)((pc - McpAot.code) + 1);
        fr->ret_sp = (uint16_t)(sp - vm_stack);
        fr->rout_id = sub_id;
        fr->prev_local_base = vm_local_base;
        fr->prev_local_top = vm_local_top;
        fr->prev_forindex = (uint16_t)forindex;
        fr->prev_doindex = (uint16_t)doindex;
        fr->prev_gosubindex = (uint16_t)prev_gosub;
        fr->pinned_slot = vm_stmt_pin;
        fr->has_prev_sub = 1;
        memcpy(fr->prev_sub_name, saved_sub_name, sizeof(fr->prev_sub_name));
        fr->is_vartbl = 1;
        vm_bind_fast_sub_frame_from_vartbl(fr, sub_id, false);
        vm_stmt_pin = -1;
        if (single_span) {
            uint16_t ret_pc = fr->ret_pc;
            vm_sp = (uint16_t)(sp - vm_stack);
            vm_active_pc = NULL;
            int rc = vm_run_loop(target_pc, vm_fp);
            sp = vm_stack + vm_sp;
            tsp = vm_types + vm_sp;
            vm_active_pc = pc;
            if (rc == 0) return 0;
            pc = McpAot.code + ret_pc;
            DISPATCH_NEXT();
        }
        pc = McpAot.code + target_pc;
        DISPATCH_NEXT();
    }
    if (!pc_for_stmt(nextstmt, &target_pc)) {
        vm_sp = (uint16_t)(sp - vm_stack);
        vm_active_pc = NULL;
        return 0;
    }
    pc = McpAot.code + target_pc;
    DISPATCH_NEXT();
}

L_SPAN_DONE:
    if (out_pc) *out_pc = (uint16_t)(pc - McpAot.code);
    vm_sp = (uint16_t)(sp - vm_stack);
    vm_active_pc = NULL;
    return 2; // span finished normally

L_ENTER_ERROR_SKIP:
    vm_sp = (uint16_t)(sp - vm_stack);
    vm_active_pc = NULL;
    return (int)(pc - McpAot.code) + 10; // >= 10 -> resume guarded at returned PC
}

static int vm_run_loop(uint16_t cur_pc, uint16_t stop_fp)
{
    while (1) {
        if (OptionErrorSkip == 0) {
            int rc = vm_run_segment(cur_pc, stop_fp, 0, 0, 0, 0, NULL);
            if (rc <= 1) return rc; // 1 = HALT/returned, 0 = left ProgMemory
            cur_pc = (uint16_t)(rc - 10);
        } else {
            // ON ERROR SKIP / IGNORE guarded statement stepping
            const McpVmSpan *sp_info = span_for_pc(cur_pc);
            if (!sp_info) {
                int rc = vm_run_segment(cur_pc, stop_fp, 0, 0, 0, 0, NULL);
                if (rc <= 1) return rc;
                cur_pc = (uint16_t)(rc - 10);
                continue;
            }
            jmp_buf guard_jmp, *prev_err = NULL;
            uint16_t saved_sp = vm_sp;
            uint16_t saved_fp = vm_fp;
            uint16_t saved_lbase = vm_local_base;
            uint16_t saved_ltop = vm_local_top;
            int saved_local = LocalIndex;
            int saved_gosub = gosubindex;
            int saved_for = forindex;
            int saved_do = doindex;
            CurrentLinePtr = (char *)ProgMemory + McpAot.lines[sp_info->line_idx];
            nextstmt = (char *)ProgMemory + sp_info->stmt_off;

            McpEnterVmErrorGuard(&guard_jmp, &prev_err);
            int jumped = setjmp(guard_jmp);
            if (jumped == 0) {
                uint16_t out_pc = sp_info->pc_end;
                int rc = vm_run_segment(cur_pc, stop_fp, sp_info->pc_start, sp_info->pc_end,
                                        saved_fp, 1, &out_pc);
                McpRestoreVmErrorGuard(prev_err);
                if (OptionErrorSkip > 0) OptionErrorSkip--;
                if (TempMemoryIsChanged) ClearTempMemory();
                if (rc <= 1) return rc;
                cur_pc = out_pc;
            } else {
                McpRestoreVmErrorGuard(prev_err);
                if (LocalIndex > saved_local) ClearVars(saved_local + 1);
                LocalIndex = saved_local;
                gosubindex = saved_gosub;
                forindex = saved_for;
                doindex = saved_do;
                vm_sp = saved_sp;
                vm_fp = saved_fp;
                vm_local_base = saved_lbase;
                vm_local_top = saved_ltop;
                vm_stmt_pin = -1;
                vm_active_pc = NULL;
                ClearTempMemory();
                if (OptionErrorSkip > 0) OptionErrorSkip--;
                cur_pc = sp_info->pc_end;
                if (cur_pc >= McpAot.code_len) return 1;
            }
        }
    }
}

void McpRunProgram(char *entry_pc)
{
    while (1) {
        McpCompileProgram();
        if (McpAot.failed) return;

        uint16_t start_pc = 0;
        uint16_t stop_fp = vm_fp;
        bool pushed_legacy_frame = false;

        // Check if entered directly via DefinedSubFun() on a FUNCTION body
        if (gosubindex > 0 && gosubstack[gosubindex - 1] == NULL) {
            char *scan = advance_to_body_stmt(entry_pc);
            uint32_t boff = (uint32_t)(scan - (char *)ProgMemory);
            for (uint16_t s = 0; s < McpAot.routines_len; s++) {
                const McpVmRoutine *r = &McpAot.routines[s];
                if (r->body_off == boff && vm_fp < VM_MAX_FRAMES) {
                    VmCallFrame *fr = &vm_frames[vm_fp++];
                    memset(fr, 0, sizeof(*fr));
                    fr->rout_id = s;
                    fr->prev_local_base = vm_local_base;
                    fr->prev_local_top = vm_local_top;
                    fr->prev_forindex = (uint16_t)forindex;
                    fr->prev_doindex = (uint16_t)doindex;
                    fr->prev_gosubindex = (uint16_t)gosubindex;
                    fr->pinned_slot = -1;
                    fr->is_vartbl = 1;
                    fr->is_fun = r->is_fun;
                    fr->entered_from_legacy = 1;
                    fr->ret_type = r->return_type;
                    vm_bind_fast_sub_frame_from_vartbl(fr, s, true);
                    fr->clear_vartbl = 0;
                    start_pc = r->entry_pc;
                    pushed_legacy_frame = true;
                    stop_fp = vm_fp - 1;
                    break;
                }
            }
        }

        if (!pushed_legacy_frame && !pc_for_stmt(entry_pc, &start_pc)) return;

        int rc = vm_run_loop(start_pc, stop_fp);
        if (pushed_legacy_frame && vm_fp > stop_fp) vm_fp = stop_fp;
        if (rc == 0 && !McpAot.compiled && !TraceOn &&
            nextstmt >= (char *)ProgMemory && nextstmt < (char *)ProgMemory + PROG_FLASH_SIZE) {
            entry_pc = nextstmt;
            continue;
        }
        break;
    }
}

// ---------------------------------------------------------------------------
// Legacy Statement Cache & Evaluation Bridges (prompt / EVAL / fallback)
// ---------------------------------------------------------------------------

void McpResetVm(void)
{
    McpClearBytecode();
    vm_sp = 0;
    vm_fp = 0;
    vm_local_base = 0;
    vm_local_top = 0;
    vm_stmt_pin = -1;
    vm_active_pc = NULL;
    memset(vm_gosub_ret_pc, 0, sizeof(vm_gosub_ret_pc));
}

struct McpVmStatement McpVmFetch(char *source)
{
    struct McpVmStatement instruction = {0};
    char *p = source;
    if (*p == 0) p++;
    if (*p == T_NEWLINE) {
        instruction.line = p++;
        if (*p == T_LINENBR) p += 3;
        skipspace(p);
        if (*p == T_LABEL) {
            p += (unsigned char)p[1] + 2;
            skipspace(p);
        }
    } else {
        skipspace(p);
    }
    instruction.next = p;
    skipelement(instruction.next);
    if (*p == 0 || *p == '\'') {
        instruction.opcode = MCP_VM_SKIP;
        return instruction;
    }
    instruction.operand = p + 1;
    skipspace(instruction.operand);
    uint8_t tok = (uint8_t)*p;
    if (tok >= C_BASETOKEN && tok < CommandTableSize - 1 + C_BASETOKEN && (commandtbl[tok - C_BASETOKEN].type & T_CMD)) {
        instruction.opcode = MCP_VM_COMMAND;
        instruction.id = (uint16_t)(tok - C_BASETOKEN);
        return instruction;
    }
    if (isnamestart((unsigned char)*p)) {
        int sub = FindSubFun(p, false);
        if (sub >= 0) {
            instruction.opcode = MCP_VM_SUB;
            instruction.id = (uint16_t)sub;
            instruction.operand = p;
            return instruction;
        }
    }
    instruction.opcode = MCP_VM_UNKNOWN;
    instruction.operand = p;
    return instruction;
}

void McpVmDispatch(const struct McpVmStatement *instruction, bool inline_command)
{
    (void)inline_command;
    if (instruction->opcode == MCP_VM_COMMAND) {
        cmdtoken = instruction->id + C_BASETOKEN;
        targ = T_CMD;
        cmdline = instruction->operand;
        commandtbl[instruction->id].fptr();
        return;
    }
    if (instruction->opcode == MCP_VM_SUB) {
        DefinedSubFun(false, instruction->operand, instruction->id, NULL, NULL, NULL, NULL);
        return;
    }
    if (!isnamestart((unsigned char)*instruction->operand))
        error("Invalid character: @", (int)(unsigned char)*instruction->operand);
    error("Unknown command");
}

void McpVmInline(char *text)
{
    struct McpVmStatement ins = McpVmFetch(text);
    if (ins.opcode != MCP_VM_SKIP) McpVmDispatch(&ins, true);
}

void McpVmJump(char *operand)
{
    skipspace(operand);
    if (isdigit((unsigned char)*operand) || (tokentype((unsigned char)*operand) & T_OPER)) {
        nextstmt = findline(getinteger(operand), true);
        return;
    }
    if (!isnamestart((unsigned char)*operand)) error("Number");
    char *p = operand;
    while (*p && isnamechar((unsigned char)*p)) p++;
    skipspace(p);
    if (*p && *p != '\'') {
        nextstmt = findline(getinteger(operand), true);
        return;
    }
    nextstmt = findlabel(operand);
}

char *McpVmEvaluateCase(char *text, int type, MMFLOAT f, MMINT i, char *s, MMINT *match)
{
    int o = (unsigned char)*text++ - C_BASETOKEN;
    MMFLOAT ft = f;
    MMINT it = i;
    char *st = s;
    int t = type;
    while (o != E_END) text = doexpr(text, &ft, &it, &st, &o, &t);
    if (!(t & T_INT)) error("Syntax");
    *match = it;
    return text;
}

char *McpVmEvaluate(char *source, MMFLOAT *f, MMINT *i, char **s, int *type)
{
    int o = E_END;
    char *p = getvalue(source, f, i, s, &o, type);
    while (o != E_END) p = doexpr(p, f, i, s, &o, type);
    return p;
}

#endif
