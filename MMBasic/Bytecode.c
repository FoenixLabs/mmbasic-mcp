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
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../Version.h"
#include "Bytecode.h"

#if defined(MCP) && defined(MCP_BYTECODE)

McpAotProgram McpAot;

// ---------------------------------------------------------------------------
// Token Cache (resolved once against commandtbl/tokentbl)
// ---------------------------------------------------------------------------

static struct {
    bool initialized;
    uint8_t cmd_let, cmd_goto, cmd_gosub, cmd_return, cmd_end;
    uint8_t cmd_endfun, cmd_endsub, cmd_exitsub, cmd_exitfun, cmd_exit, cmd_exitdo, cmd_exitfor;
    uint8_t cmd_for, cmd_next, cmd_do, cmd_loop, cmd_while, cmd_wend;
    uint8_t cmd_continue, cmd_inc, cmd_local, cmd_dim, cmd_static, cmd_erase, cmd_clear, cmd_redim;
    uint8_t cmd_type, cmd_endtype, cmd_rem, cmd_data, cmd_const, cmd_option;
    uint8_t op_add, op_sub, op_mul, op_div, op_idiv, op_mod, op_exp;
    uint8_t op_eq, op_ne, op_lt, op_le, op_le2, op_gt, op_ge, op_ge2;
    uint8_t op_and, op_or, op_xor, op_shl, op_shr, op_not;
    uint8_t fn_abs, fn_sgn, fn_int, fn_fix, fn_cint, fn_sqr;
    uint8_t fn_sin, fn_cos, fn_tan, fn_min, fn_max, fn_pi;
    uint8_t fn_timer, fn_keydown, fn_len, fn_asc, fn_chr;
    uint8_t fn_left, fn_right, fn_mid, fn_rgb, fn_choice;
    uint8_t fn_llen, fn_lgetbyte, fn_peek, fn_eval;
} vm_tok;

static void init_vm_tokens(void)
{
    if (vm_tok.initialized) return;
    vm_tok.initialized = true;
    vm_tok.cmd_let      = (uint8_t)GetCommandValue("Let");
    vm_tok.cmd_goto     = (uint8_t)GetCommandValue("GoTo");
    vm_tok.cmd_gosub    = (uint8_t)GetCommandValue("GoSub");
    vm_tok.cmd_return   = (uint8_t)GetCommandValue("Return");
    vm_tok.cmd_end      = (uint8_t)GetCommandValue("End");
    vm_tok.cmd_endfun   = (uint8_t)GetCommandValue("End Function");
    vm_tok.cmd_endsub   = (uint8_t)GetCommandValue("End Sub");
    vm_tok.cmd_exitsub  = (uint8_t)GetCommandValue("Exit Sub");
    vm_tok.cmd_exitfun  = (uint8_t)GetCommandValue("Exit Function");
    vm_tok.cmd_exit     = (uint8_t)GetCommandValue("Exit");
    vm_tok.cmd_exitdo   = (uint8_t)GetCommandValue("Exit Do");
    vm_tok.cmd_exitfor  = (uint8_t)GetCommandValue("Exit For");
    vm_tok.cmd_for      = (uint8_t)GetCommandValue("For");
    vm_tok.cmd_next     = (uint8_t)GetCommandValue("Next");
    vm_tok.cmd_do       = (uint8_t)GetCommandValue("Do");
    vm_tok.cmd_loop     = (uint8_t)GetCommandValue("Loop");
    vm_tok.cmd_while    = (uint8_t)GetCommandValue("While");
    vm_tok.cmd_wend     = (uint8_t)GetCommandValue("Wend");
    vm_tok.cmd_continue = (uint8_t)GetCommandValue("Continue");
    vm_tok.cmd_inc      = (uint8_t)GetCommandValue("Inc");
    vm_tok.cmd_local    = (uint8_t)GetCommandValue("Local");
    vm_tok.cmd_dim      = (uint8_t)GetCommandValue("Dim");
    vm_tok.cmd_static   = (uint8_t)GetCommandValue("Static");
    vm_tok.cmd_erase    = (uint8_t)GetCommandValue("Erase");
    vm_tok.cmd_clear    = (uint8_t)GetCommandValue("Clear");
    vm_tok.cmd_redim    = (uint8_t)GetCommandValue("ReDim");
    vm_tok.cmd_type     = (uint8_t)GetCommandValue("Type");
    vm_tok.cmd_endtype  = (uint8_t)GetCommandValue("End Type");
    vm_tok.cmd_rem      = (uint8_t)GetCommandValue("Rem");
    vm_tok.cmd_data     = (uint8_t)GetCommandValue("Data");
    vm_tok.cmd_const    = (uint8_t)GetCommandValue("Const");
    vm_tok.cmd_option   = (uint8_t)GetCommandValue("Option");

    vm_tok.op_add = (uint8_t)GetTokenValue("+");
    vm_tok.op_sub = (uint8_t)GetTokenValue("-");
    vm_tok.op_mul = (uint8_t)GetTokenValue("*");
    vm_tok.op_div = (uint8_t)GetTokenValue("/");
    vm_tok.op_idiv = (uint8_t)GetTokenValue("\\");
    vm_tok.op_mod = (uint8_t)GetTokenValue("Mod");
    vm_tok.op_exp = (uint8_t)GetTokenValue("^");
    vm_tok.op_eq  = (uint8_t)GetTokenValue("=");
    vm_tok.op_ne  = (uint8_t)GetTokenValue("<>");
    vm_tok.op_lt  = (uint8_t)GetTokenValue("<");
    vm_tok.op_le  = (uint8_t)GetTokenValue("<=");
    vm_tok.op_le2 = (uint8_t)GetTokenValue("=<");
    vm_tok.op_gt  = (uint8_t)GetTokenValue(">");
    vm_tok.op_ge  = (uint8_t)GetTokenValue(">=");
    vm_tok.op_ge2 = (uint8_t)GetTokenValue("=>");
    vm_tok.op_and = (uint8_t)GetTokenValue("And");
    vm_tok.op_or  = (uint8_t)GetTokenValue("Or");
    vm_tok.op_xor = (uint8_t)GetTokenValue("Xor");
    vm_tok.op_shl = (uint8_t)GetTokenValue("<<");
    vm_tok.op_shr = (uint8_t)GetTokenValue(">>");
    vm_tok.op_not = (uint8_t)GetTokenValue("Not");

    vm_tok.fn_abs      = (uint8_t)GetTokenValue("Abs(");
    vm_tok.fn_sgn      = (uint8_t)GetTokenValue("Sgn(");
    vm_tok.fn_int      = (uint8_t)GetTokenValue("Int(");
    vm_tok.fn_fix      = (uint8_t)GetTokenValue("Fix(");
    vm_tok.fn_cint     = (uint8_t)GetTokenValue("Cint(");
    vm_tok.fn_sqr      = (uint8_t)GetTokenValue("Sqr(");
    vm_tok.fn_sin      = (uint8_t)GetTokenValue("Sin(");
    vm_tok.fn_cos      = (uint8_t)GetTokenValue("Cos(");
    vm_tok.fn_tan      = (uint8_t)GetTokenValue("Tan(");
    vm_tok.fn_min      = (uint8_t)GetTokenValue("Min(");
    vm_tok.fn_max      = (uint8_t)GetTokenValue("Max(");
    vm_tok.fn_pi       = (uint8_t)GetTokenValue("Pi");
    vm_tok.fn_timer    = (uint8_t)GetTokenValue("Timer");
    vm_tok.fn_keydown  = (uint8_t)GetTokenValue("KeyDown(");
    vm_tok.fn_len      = (uint8_t)GetTokenValue("Len(");
    vm_tok.fn_asc      = (uint8_t)GetTokenValue("Asc(");
    vm_tok.fn_chr      = (uint8_t)GetTokenValue("Chr$(");
    vm_tok.fn_left     = (uint8_t)GetTokenValue("Left$(");
    vm_tok.fn_right    = (uint8_t)GetTokenValue("Right$(");
    vm_tok.fn_mid      = (uint8_t)GetTokenValue("Mid$(");
    vm_tok.fn_rgb      = (uint8_t)GetTokenValue("RGB(");
    vm_tok.fn_choice   = (uint8_t)GetTokenValue("Choice(");
    vm_tok.fn_llen     = (uint8_t)GetTokenValue("LLen(");
    vm_tok.fn_lgetbyte = (uint8_t)GetTokenValue("LGetByte(");
    vm_tok.fn_peek     = (uint8_t)GetTokenValue("Peek(");
    vm_tok.fn_eval     = (uint8_t)GetTokenValue("Eval(");
}

// ---------------------------------------------------------------------------
// Compiler Scratch State (labels, line numbers, declared record/static hints,
// structured control-flow stacks, jump fixups)
// ---------------------------------------------------------------------------

enum {
    MAX_C_LABELS    = 1024,
    MAX_C_LINENUMS  = 2048,
    MAX_C_DECLS     = 512,
    MAX_C_FIXUPS    = 4096,
    MAX_C_PATCHES   = 16
};

typedef struct {
    char name[MAXVARLEN + 1];
    uint32_t stmt_off;
    int16_t rout_id; // -1 for global/top-level or routine index
} CLabEnt;

typedef struct {
    uint16_t line_nbr;
    uint32_t stmt_off;
} CLineEnt;

typedef struct {
    char name[MAXVARLEN + 1];
    int16_t rout_id; // -1 = global
    uint8_t type;
    uint8_t record_type;
    uint8_t is_array;
    uint8_t is_local;
    uint8_t is_static;
    uint8_t is_conditional;
    uint32_t valid_from;
    uint32_t valid_until;
} CVarDecl;

typedef struct {
    uint16_t jmp_pc;
    uint32_t target_off;
} CJumpFixup;

typedef struct {
    uint16_t false_patch;
    uint16_t end_patches[MAX_C_PATCHES];
    uint8_t end_count;
} CIfFrame;

typedef struct {
    uint16_t desc_id;
    uint16_t body_pc;
    uint16_t next_pc;
    uint16_t init_pc;
    uint16_t exit_patches[MAX_C_PATCHES];
    uint16_t cont_patches[MAX_C_PATCHES];
    uint8_t exit_count;
    uint8_t cont_count;
    uint8_t var_len;
    char var_upper[MAXVARLEN + 1];
} CForFrame;

typedef struct {
    uint16_t loop_start_pc;
    uint16_t top_jz_pc;
    uint16_t continue_pc;
    uint16_t exit_patches[MAX_C_PATCHES];
    uint8_t exit_count;
    uint8_t is_while;
    uint8_t has_top_cond;
    char *top_cond_src;
} CDoFrame;

typedef struct {
    uint16_t end_patch_head;
    uint16_t prev_fail_patch;
    uint8_t type;
    bool is_legacy;
    bool has_prev_body;
    bool seen_else;
} CSelectFrame;

typedef struct {
    CLabEnt labels[MAX_C_LABELS];
    CLineEnt linenums[MAX_C_LINENUMS];
    CVarDecl decls[MAX_C_DECLS];
    CJumpFixup fixups[MAX_C_FIXUPS];
    uint16_t label_count;
    uint16_t linenum_count;
    uint16_t decl_count;
    uint16_t fixup_count;

    int16_t cur_rout;
    uint16_t cur_line_idx;
    uint16_t cur_select_depth;
    uint32_t cur_stmt_off;

    CIfFrame if_stk[MAX_MULTILINE_IF];
    int if_sp;
    CForFrame for_stk[MAXFORLOOPS];
    int for_sp;
    CDoFrame do_stk[MAXDOLOOPS];
    int do_sp;
    CSelectFrame sel_stk[16];
    int sel_sp;

    bool has_option_default;
    bool failed;
} CompilerCtx;

static CompilerCtx cc;

static void clear_expr_cache(void);

void McpClearBytecode(void)
{
    McpAot.compiled = false;
    McpAot.failed = false;
    McpAot.code_len = 0;
    McpAot.spans_len = 0;
    clear_expr_cache();
    McpGlobalEpoch++;
}

// ---------------------------------------------------------------------------
// Low-level Emitter & Pool Helpers
// ---------------------------------------------------------------------------

static uint32_t prog_off(const char *p)
{
    return (uint32_t)(p - (char *)ProgMemory);
}

static bool in_progmem(const char *p)
{
    return p >= (char *)ProgMemory && p < (char *)ProgMemory + PROG_FLASH_SIZE;
}

static uint16_t emit(uint8_t op, uint8_t a, uint16_t u)
{
    if (McpAot.code_len >= MCP_VM_MAX_CODE - 4) {
        cc.failed = true;
        return 0;
    }
    uint16_t idx = McpAot.code_len++;
    McpAot.code[idx].op = op;
    McpAot.code[idx].a = a;
    McpAot.code[idx].u = u;
    return idx;
}

static uint16_t emit_s(uint8_t op, uint8_t a, int16_t s)
{
    return emit(op, a, (uint16_t)s);
}

static void patch_jmp(uint16_t jmp_pc, uint16_t target_pc)
{
    if (cc.failed || jmp_pc >= McpAot.code_len) return;
    McpAot.code[jmp_pc].u = target_pc;
    McpAot.code[jmp_pc].a = (target_pc <= jmp_pc) ? 1u : 0u;
}

static uint16_t add_const_u32(uint32_t val)
{
    for (uint16_t i = 0; i < McpAot.consts_len; i++) {
        if (McpAot.consts[i] == val) return i;
    }
    if (McpAot.consts_len >= MCP_VM_MAX_CONSTS) {
        cc.failed = true;
        return 0;
    }
    uint16_t idx = McpAot.consts_len++;
    McpAot.consts[idx] = val;
    return idx;
}

static uint16_t add_const_f32(float f)
{
    uint32_t bits;
    memcpy(&bits, &f, 4);
    return add_const_u32(bits);
}

static uint16_t add_const_str_mm(const char *src, int len)
{
    if (len < 0) len = 0;
    if (len > MAXSTRLEN) len = MAXSTRLEN;
    // Reuse identical baked MM string constants if already pooled.
    uint32_t off = 0;
    while (off < McpAot.strpool_len) {
        uint8_t slen = (uint8_t)McpAot.strpool[off];
        if ((int)slen == len && (len == 0 || memcmp(McpAot.strpool + off + 1, src, (size_t)len) == 0)) {
            return add_const_u32((uint32_t)(uintptr_t)(McpAot.strpool + off));
        }
        off += (uint32_t)slen + 2u;
    }
    if ((uint32_t)McpAot.strpool_len + (uint32_t)len + 2u > MCP_VM_MAX_STRPOOL) {
        cc.failed = true;
        return 0;
    }
    uint32_t pos = McpAot.strpool_len;
    McpAot.strpool[pos] = (char)(uint8_t)len;
    if (len) memcpy(McpAot.strpool + pos + 1, src, (size_t)len);
    McpAot.strpool[pos + 1 + len] = 0;
    McpAot.strpool_len = (uint16_t)(pos + (uint32_t)len + 2u);
    return add_const_u32((uint32_t)(uintptr_t)(McpAot.strpool + pos));
}

static void emit_push_i32(int32_t v)
{
    if (v >= -32768 && v <= 32767) emit_s(VM_OP_IPUSH16, 0, (int16_t)v);
    else emit(VM_OP_IPUSH_K, 0, add_const_u32((uint32_t)v));
}

static void emit_push_f32(float f)
{
    emit(VM_OP_FPUSH_K, 0, add_const_f32(f));
}

static uint16_t add_legacy_fun(uint8_t tok, char *ep_ptr, uint16_t arg_len)
{
    if (!in_progmem(ep_ptr) || McpAot.legacy_funs_len >= MCP_VM_MAX_LEGACY_FUNS) {
        cc.failed = true;
        return 0;
    }
    uint16_t id = McpAot.legacy_funs_len++;
    McpAot.legacy_funs[id].tok_idx = (uint16_t)(tok - C_BASETOKEN);
    McpAot.legacy_funs[id].ep_off = prog_off(ep_ptr);
    McpAot.legacy_funs[id].arg_len = arg_len;
    return id;
}

static uint16_t add_legacy_stmt(char *stmt, char *cmd, char *next, uint8_t cmd_tok, uint16_t sub_idx)
{
    if (McpAot.legacy_len >= MCP_VM_MAX_LEGACY) {
        cc.failed = true;
        return 0;
    }
    uint16_t id = McpAot.legacy_len++;
    McpAot.legacy[id].stmt_off = in_progmem(stmt) ? prog_off(stmt) : UINT32_MAX;
    McpAot.legacy[id].cmd_off = in_progmem(cmd) ? prog_off(cmd) : UINT32_MAX;
    McpAot.legacy[id].next_off = in_progmem(next) ? prog_off(next) : UINT32_MAX;
    McpAot.legacy[id].cmd_idx = cmd_tok ? (uint16_t)(cmd_tok - C_BASETOKEN) : UINT16_MAX;
    McpAot.legacy[id].sub_idx = sub_idx;
    return id;
}

static void add_jump_fixup(uint16_t jmp_pc, char *target_stmt)
{
    if (cc.fixup_count >= MAX_C_FIXUPS || !in_progmem(target_stmt)) {
        cc.failed = true;
        return;
    }
    cc.fixups[cc.fixup_count].jmp_pc = jmp_pc;
    cc.fixups[cc.fixup_count].target_off = prog_off(target_stmt);
    cc.fixup_count++;
}

// ---------------------------------------------------------------------------
// Identifier / Variable Binding & Scope Helpers
// ---------------------------------------------------------------------------

static void upper_copy(char *dst, const char *src, int len)
{
    for (int i = 0; i < len; i++) dst[i] = (char)toupper((unsigned char)src[i]);
    dst[len] = 0;
}

static bool parse_var_name_only(char **pp, char *upper_out, int *len_out, int *suffix_type)
{
    char *p = *pp;
    skipspace(p);
    if (!isnamestart((unsigned char)*p)) return false;
    int len = 0;
    while (isalnum((unsigned char)*p) || *p == '_') {
        if (len < MAXVARLEN) upper_out[len++] = (char)toupper((unsigned char)*p);
        p++;
    }
    upper_out[len] = 0;
    int stype = VM_T_DYN;
    if (*p == '%') { stype = T_INT; p++; }
    else if (*p == '!') { stype = T_NBR; p++; }
    else if (*p == '$') { stype = T_STR; p++; }
    *pp = p;
    if (len_out) *len_out = len;
    if (suffix_type) *suffix_type = stype;
    return len > 0;
}

static const CVarDecl *find_decl(int16_t rout_id, const char *upper_name)
{
    if (rout_id == -1) {
        if (cc.cur_rout == -1) {
            const CVarDecl *best = NULL;
            for (uint16_t i = 0; i < cc.decl_count; i++) {
                const CVarDecl *d = &cc.decls[i];
                if (d->rout_id == -1 && cc.cur_stmt_off >= d->valid_from && cc.cur_stmt_off < d->valid_until &&
                    strcmp(d->name, upper_name) == 0) {
                    best = d;
                }
            }
            return best;
        }
        // Called from inside a SUB/FUNCTION: safe iff unambiguous across top-level lifetimes
        const CVarDecl *first = NULL;
        for (uint16_t i = 0; i < cc.decl_count; i++) {
            const CVarDecl *d = &cc.decls[i];
            if (d->rout_id == -1 && strcmp(d->name, upper_name) == 0) {
                if (!first) first = d;
                else if (first->type != d->type || first->record_type != d->record_type ||
                         first->is_array != d->is_array)
                    return NULL;
            }
        }
        return first;
    }
    for (uint16_t i = 0; i < cc.decl_count; i++) {
        if (cc.decls[i].rout_id == rout_id && strcmp(cc.decls[i].name, upper_name) == 0)
            return &cc.decls[i];
    }
    return NULL;
}

static int find_routine_by_name(const char *upper_name, int is_fun)
{
    // Match MMBasic routine resolution (case-insensitive, may include %/!/$ or omit it on header)
    for (uint16_t s = 0; s < McpAot.routines_len; s++) {
        const McpVmRoutine *r = &McpAot.routines[s];
        if ((int)r->is_fun != is_fun) continue;
        // Compare against header name stored in vartbl-compatible form
        char *h = (char *)ProgMemory + r->header_off;
        skipspace(h);
        const char *u = upper_name;
        while (*u && isnamechar((unsigned char)*h) && *u == (char)toupper((unsigned char)*h)) {
            u++;
            h++;
        }
        if (*u == 0 && !isnamechar((unsigned char)*h)) {
            return (int)s;
        }
    }
    return -1;
}

static int find_fast_local_slot(int16_t rout_id, const char *upper_name, uint8_t *out_type)
{
    if (rout_id < 0) return -1;
    const McpVmRoutine *r = &McpAot.routines[rout_id];
    if (!r->tier_fast) return -1;
    for (uint8_t i = 0; i < r->local_count; i++) {
        const McpVmLocalDesc *ld = &McpAot.locals_pool[r->local_start + i];
        if (strcmp(ld->name, upper_name) == 0) {
            if (out_type) *out_type = ld->type;
            return (int)i + (r->is_fun ? 1 : 0);
        }
    }
    // Check function return variable name inside a fast function
    if (r->is_fun) {
        char *h = (char *)ProgMemory + r->header_off;
        skipspace(h);
        char fn[MAXVARLEN + 1];
        int flen = 0;
        while (isnamechar((unsigned char)*h) && flen < MAXVARLEN)
            fn[flen++] = (char)toupper((unsigned char)*h++);
        fn[flen] = 0;
        if (strcmp(fn, upper_name) == 0) {
            if (out_type) *out_type = r->return_type;
            return 0;
        }
    }
    return -1;
}

static uint16_t intern_var_binding(const char *upper_name, int len, int expected_type,
                                   bool is_global, bool is_array, bool is_str, bool is_record)
{
    uint8_t flags = (is_global ? VM_VAR_GLOBAL : VM_VAR_MAY_LOCAL) |
                    (is_array ? VM_VAR_IS_ARRAY : 0u) |
                    (is_str ? VM_VAR_IS_STR : 0u) |
                    (is_record ? VM_VAR_IS_RECORD : 0u);
    uint8_t bucket = (uint8_t)McpVariableBucket(upper_name, (unsigned)len);

    // Deduplicate global scalar/array bindings (Tier-B locals stay per-routine or shared MAY_LOCAL).
    for (uint16_t i = 0; i < McpAot.vars_len; i++) {
        const McpVmVar *v = &McpAot.vars[i];
        if (v->name_len == (uint8_t)len && v->flags == flags && v->bucket == bucket &&
            memcmp(McpAot.var_names + v->name_off, upper_name, (size_t)len) == 0) {
            return i;
        }
    }
    if (McpAot.vars_len >= MCP_VM_MAX_VARS ||
        (uint32_t)McpAot.var_names_len + (uint32_t)len + 1u > sizeof(McpAot.var_names)) {
        cc.failed = true;
        return 0;
    }
    uint16_t id = McpAot.vars_len++;
    uint16_t noff = McpAot.var_names_len;
    memcpy(McpAot.var_names + noff, upper_name, (size_t)len);
    McpAot.var_names[noff + len] = 0;
    McpAot.var_names_len = (uint16_t)(noff + len + 1u);

    McpVmVar *v = &McpAot.vars[id];
    memset(v, 0, sizeof(*v));
    v->flags = flags;
    v->resolved_type = (uint8_t)expected_type;
    v->bucket = bucket;
    v->name_len = (uint8_t)len;
    v->name_off = noff;
    return id;
}

static bool is_var_global_in_routine(int16_t rout_id, const char *upper_name)
{
    if (rout_id < 0) return true;
    const McpVmRoutine *r = &McpAot.routines[rout_id];
    for (uint8_t i = 0; i < r->local_count; i++) {
        if (strcmp(McpAot.locals_pool[r->local_start + i].name, upper_name) == 0)
            return false;
    }
    const CVarDecl *d = find_decl(rout_id, upper_name);
    if (d && (d->is_local || d->is_static)) return false;
    return true;
}

static int infer_var_type(int16_t rout_id, const char *upper_name, int suffix_type, int *out_record_type, bool *out_is_array)
{
    if (out_record_type) *out_record_type = 0;
    if (out_is_array) *out_is_array = false;
    const CVarDecl *d = find_decl(rout_id, upper_name);
    if (!d && rout_id >= 0 && is_var_global_in_routine(rout_id, upper_name))
        d = find_decl(-1, upper_name);
    if (d) {
        if (out_record_type) *out_record_type = d->record_type;
        if (out_is_array) *out_is_array = d->is_array != 0;
        if (suffix_type != VM_T_DYN) return suffix_type;
        if (d->type == T_INT || d->type == T_NBR || d->type == T_STR) return d->type;
        return VM_T_DYN;
    }
    if (suffix_type == VM_T_DYN && !cc.has_option_default && DefaultType == T_NBR && varcnt == 0)
        return T_NBR;
    return suffix_type;
}

// ---------------------------------------------------------------------------
// Pass 1: Line, Label, Routine, Declaration & Fast-Tier Analysis
// ---------------------------------------------------------------------------

static void record_decl(int16_t rout_id, const char *upper_name, uint8_t type,
                        uint8_t record_type, bool is_array, bool is_local,
                        bool is_static, bool is_conditional)
{
    for (uint16_t i = 0; i < cc.decl_count; i++) {
        if (cc.decls[i].rout_id == rout_id && strcmp(cc.decls[i].name, upper_name) == 0) {
            if (is_conditional) cc.decls[i].is_conditional = 1;
            if (record_type) cc.decls[i].record_type = record_type;
            if (type && !cc.decls[i].type) cc.decls[i].type = type;
            if (is_array) cc.decls[i].is_array = 1;
            return;
        }
    }
    if (cc.decl_count >= MAX_C_DECLS) return;
    CVarDecl *d = &cc.decls[cc.decl_count++];
    strcpy(d->name, upper_name);
    d->rout_id = rout_id;
    d->type = type;
    d->record_type = record_type;
    d->is_array = is_array ? 1 : 0;
    d->is_local = is_local ? 1 : 0;
    d->is_static = is_static ? 1 : 0;
    d->is_conditional = is_conditional ? 1 : 0;
    d->valid_from = 0;
    d->valid_until = UINT32_MAX;
}

static void record_decl_top(const char *upper_name, uint8_t type, uint8_t record_type,
                            bool is_array, uint32_t valid_from)
{
    if (cc.decl_count >= MAX_C_DECLS) return;
    CVarDecl *d = &cc.decls[cc.decl_count++];
    strcpy(d->name, upper_name);
    d->rout_id = -1;
    d->type = type;
    d->record_type = record_type;
    d->is_array = is_array ? 1 : 0;
    d->is_local = 0;
    d->is_static = 0;
    d->is_conditional = 0;
    d->valid_from = valid_from;
    d->valid_until = UINT32_MAX;
}

static void end_top_decls(const char *upper_name, uint32_t valid_until)
{
    for (uint16_t i = 0; i < cc.decl_count; i++) {
        CVarDecl *d = &cc.decls[i];
        if (d->rout_id == -1 && d->valid_until == UINT32_MAX &&
            (!upper_name || strcmp(d->name, upper_name) == 0)) {
            d->valid_until = valid_until;
        }
    }
}

static char *next_exec_stmt_on_or_after(char *p)
{
    while (1) {
        if ((p[0] == 0 && p[1] == 0) || (p[0] == (char)0xff && p[1] == (char)0xff))
            return p;
        if (*p == 0) p++;
        if (*p == T_NEWLINE) {
            p++;
            if (*p == T_LINENBR) p += 3;
            skipspace(p);
            if (*p == T_LABEL) { p += (unsigned char)p[1] + 2; skipspace(p); }
        } else {
            skipspace(p);
        }
        if (*p == 0 || *p == '\'') {
            skipelement(p);
            continue;
        }
        if ((uint8_t)*p == vm_tok.cmd_rem || (uint8_t)*p == vm_tok.cmd_data) {
            skipline(p);
            continue;
        }
        if ((uint8_t)*p == vm_tok.cmd_type) {
            char *end = McpRecordDefinitionEnd(p + 1);
            if (end) { p = end; skipelement(p); continue; }
        }
        return p;
    }
}

static bool expr_uses_legacy_eval_or_varpeek(char *p)
{
    while (*p) {
        if (*p == '"') {
            p++;
            while (*p && *p != '"') p++;
            if (*p == '"') p++;
            continue;
        }
        uint8_t tok = (uint8_t)*p;
        if (tok == vm_tok.fn_eval) return true;
        if (tok == vm_tok.fn_peek) {
            char *q = p + 1;
            skipspace(q);
            if (checkstring(q, "VAR") || checkstring(q, "VARADDR")) return true;
        }
        p++;
    }
    return false;
}

static char *vm_check_type_spec(char *p, int *type)
{
    skipspace(p);
    const char *kw = NULL;
    int t = 0;
    if (strncasecmp(p, "INTEGER", 7) == 0) { kw = p + 7; t = T_INT | T_IMPLIED; }
    else if (strncasecmp(p, "STRING", 6) == 0) { kw = p + 6; t = T_STR | T_IMPLIED; }
    else if (strncasecmp(p, "FLOAT", 5) == 0) { kw = p + 5; t = T_NBR | T_IMPLIED; }
    if (kw && !isnamechar((unsigned char)*kw) && *kw != '$' && *kw != '%' && *kw != '!') {
        *type = t;
        p = (char *)kw;
        skipspace(p);
        return p;
    }
    *type = DefaultType;
    return p;
}

static void scan_routine_decl_stmt(McpVmRoutine *r, uint16_t rout_id, char *decl_stmt, bool is_cond)
{
    uint8_t tok = (uint8_t)*decl_stmt;
    if (tok == vm_tok.cmd_static || is_cond) r->tier_fast = 0;
    char *q = decl_stmt + 1;
    skipspace(q);
    int imp_t = VM_T_DYN;
    if (*q == tokenAS) q++;
    skipspace(q);
    char *after = vm_check_type_spec(q, &imp_t);
    if (imp_t & T_IMPLIED) { imp_t = TypeMask(imp_t); q = after; }
    else imp_t = VM_T_DYN;

    while (*q) {
        skipspace(q);
        char lname[MAXVARLEN + 1];
        int llen = 0, lsuf = VM_T_DYN;
        if (!parse_var_name_only(&q, lname, &llen, &lsuf)) break;
        bool larr = false;
        skipspace(q);
        if (*q == '(') {
            larr = true;
            q = McpFindCloseBracket(q);
            if (q && *q == ')') q++; else break;
        }
        int ltype = lsuf != VM_T_DYN ? lsuf : imp_t;
        int lrec = 0;
        skipspace(q);
        if (*q == tokenAS) {
            q++;
            skipspace(q);
            char *tafter = vm_check_type_spec(q, &ltype);
            if (ltype & T_IMPLIED) { ltype = TypeMask(ltype); q = tafter; }
            else { lrec = McpRecordType(&q); ltype = lrec ? T_RECORD : VM_T_DYN; }
        }
        if (ltype == VM_T_DYN) ltype = DefaultType ? TypeMask(DefaultType) : T_NBR;
        if (larr || lrec || (ltype != T_INT && ltype != T_NBR) || is_cond || tok == vm_tok.cmd_static)
            r->tier_fast = 0;

        record_decl((int16_t)rout_id, lname, (uint8_t)ltype, (uint8_t)lrec, larr,
                    tok == vm_tok.cmd_local, tok == vm_tok.cmd_static, is_cond);
        if (r->tier_fast && McpAot.locals_pool_len < MCP_VM_MAX_LOCALS_POOL &&
            r->local_count < MCP_VM_MAX_FAST_LOCALS) {
            McpVmLocalDesc *ld = &McpAot.locals_pool[McpAot.locals_pool_len++];
            strcpy(ld->name, lname);
            ld->name_len = (uint8_t)llen;
            ld->bucket = (uint8_t)McpVariableBucket(lname, (unsigned)llen);
            ld->type = (uint8_t)ltype;
            ld->is_array = 0;
            ld->record_type = 0;
            ld->is_param = 0;
            r->local_count++;
        }
        int pd = 0;
        while (*q) {
            if (*q == '"') { q++; while (*q && *q != '"') q++; if (*q == '"') q++; continue; }
            if (*q == '(' || (tokentype((unsigned char)*q) & T_FUN)) pd++;
            else if (*q == ')') { if (pd > 0) pd--; }
            else if (*q == ',' && pd == 0) { q++; break; }
            else if (*q == '\'') break;
            q++;
        }
        if (!*q || *q == '\'') break;
    }
}

static void pass1_parse_routine_header(uint16_t rout_id, char *header)
{
    McpVmRoutine *r = &McpAot.routines[rout_id];
    memset(r, 0, sizeof(*r));
    uint8_t htok = (uint8_t)*header;
    r->is_fun = (htok == (uint8_t)cmdFUN) ? 1u : 0u;
    char *p = header + 1;
    skipspace(p);
    r->header_off = prog_off(p);

    // Parse routine name & optional return suffix (%, !, $)
    char rname[MAXVARLEN + 1];
    int rlen = 0, rsuf = VM_T_DYN;
    while ((isalnum((unsigned char)*p) || *p == '_' || *p == '.') && rlen < MAXVARLEN)
        rname[rlen++] = (char)toupper((unsigned char)*p++);
    rname[rlen] = 0;
    if (*p == '%') { rsuf = T_INT; p++; }
    else if (*p == '!') { rsuf = T_NBR; p++; }
    else if (*p == '$') { rsuf = T_STR; p++; }

    r->local_start = McpAot.locals_pool_len;
    r->tier_fast = 1;

    skipspace(p);
    if (*p == '(') {
        p++;
        while (*p) {
            skipspace(p);
            if (*p == ')') { p++; break; }
            char pname[MAXVARLEN + 1];
            int plen = 0, psuf = VM_T_DYN;
            if (!isnamestart((unsigned char)*p)) { r->tier_fast = 0; break; }
            while (isalnum((unsigned char)*p) || *p == '_') {
                if (plen < MAXVARLEN) pname[plen++] = (char)toupper((unsigned char)*p);
                p++;
            }
            pname[plen] = 0;
            if (*p == '%') { psuf = T_INT; p++; }
            else if (*p == '!') { psuf = T_NBR; p++; }
            else if (*p == '$') { psuf = T_STR; p++; }

            bool is_arr = false;
            skipspace(p);
            if (*p == '(') {
                is_arr = true;
                p++;
                skipspace(p);
                if (*p == ')') p++;
            }
            int ptype = psuf, prec = 0;
            skipspace(p);
            if (*p == tokenAS) {
                p++;
                skipspace(p);
                char *after = vm_check_type_spec(p, &ptype);
                if (!(ptype & T_IMPLIED)) {
                    prec = McpRecordType(&p);
                    ptype = prec ? T_RECORD : VM_T_DYN;
                } else {
                    ptype = TypeMask(ptype);
                    p = after;
                }
            }
            if (ptype == VM_T_DYN) ptype = T_NBR;
            if (is_arr || prec || (ptype != T_INT && ptype != T_NBR)) r->tier_fast = 0;

            if (McpAot.locals_pool_len < MCP_VM_MAX_LOCALS_POOL && r->local_count < MCP_VM_MAX_FAST_LOCALS) {
                McpVmLocalDesc *ld = &McpAot.locals_pool[McpAot.locals_pool_len++];
                strcpy(ld->name, pname);
                ld->name_len = (uint8_t)plen;
                ld->bucket = (uint8_t)McpVariableBucket(pname, (unsigned)plen);
                ld->type = (uint8_t)ptype;
                ld->is_array = is_arr ? 1 : 0;
                ld->record_type = (uint8_t)prec;
                ld->is_param = 1;
                r->param_count++;
                r->local_count++;
            } else {
                r->tier_fast = 0;
            }
            // Strip suffix for declaration table lookup (matches non-param locals)
            char bare[MAXVARLEN + 1];
            strcpy(bare, pname);
            record_decl((int16_t)rout_id, bare, (uint8_t)ptype, (uint8_t)prec, is_arr, true, false, false);

            skipspace(p);
            if (*p == ',') { p++; continue; }
            if (*p == ')') { p++; break; }
            break;
        }
    }

    int ret_type = rsuf, ret_rec = 0;
    if (r->is_fun) {
        skipspace(p);
        if (*p == tokenAS) {
            p++;
            skipspace(p);
            char *after = vm_check_type_spec(p, &ret_type);
            if (!(ret_type & T_IMPLIED)) {
                ret_rec = McpRecordType(&p);
                ret_type = ret_rec ? T_RECORD : VM_T_DYN;
            } else {
                ret_type = TypeMask(ret_type);
                p = after;
            }
        }
        if (ret_type == VM_T_DYN) ret_type = T_NBR;
        if (ret_rec || (ret_type != T_INT && ret_type != T_NBR)) r->tier_fast = 0;
    }
    r->return_type = (uint8_t)ret_type;
    r->return_record = (uint8_t)ret_rec;
    if (r->is_fun && rlen > 0) {
        char bare_fn[MAXVARLEN + 1];
        strcpy(bare_fn, rname);
        if (bare_fn[rlen - 1] == '%' || bare_fn[rlen - 1] == '!' || bare_fn[rlen - 1] == '$')
            bare_fn[rlen - 1] = 0;
        record_decl((int16_t)rout_id, bare_fn, r->return_type, r->return_record,
                    false, true, false, false);
    }

    // Advance to body start & scan body until matching END SUB / END FUNCTION
    char *body = header;
    skipelement(body);
    body = next_exec_stmt_on_or_after(body);
    r->body_off = prog_off(body);

    uint8_t end_tok = r->is_fun ? vm_tok.cmd_endfun : vm_tok.cmd_endsub;
    int depth = 0;
    bool seen_jump = false;
    char *scan = body;
    while (*scan) {
        uint8_t tok = (uint8_t)*scan;
        if (tok == end_tok) {
            r->end_off = prog_off(scan);
            break;
        }
        if (tok == (uint8_t)cmdSUB || tok == (uint8_t)cmdFUN) break;

        if (expr_uses_legacy_eval_or_varpeek(scan)) r->tier_fast = 0;

        if (tok == (uint8_t)cmdIF) {
            // Check multiline IF vs single-line IF
            char *q = scan + 1;
            bool has_then_tail = false;
            while (*q) {
                if ((uint8_t)*q == (uint8_t)tokenTHEN || (uint8_t)*q == (uint8_t)tokenGOTO) {
                    char *after = q + 1;
                    skipspace(after);
                    if (*after && *after != '\'') has_then_tail = true;
                    break;
                }
                q++;
            }
            if (!has_then_tail) depth++;
            else {
                // Single-line IF might contain LOCAL/STATIC inside THEN/ELSE!
                char *check = scan + 1;
                while (*check) {
                    if (*check == '"') {
                        check++;
                        while (*check && *check != '"') check++;
                        if (*check == '"') check++;
                        continue;
                    }
                    if (*check == '\'') break;
                    if ((uint8_t)*check == vm_tok.cmd_local || (uint8_t)*check == vm_tok.cmd_static)
                        scan_routine_decl_stmt(r, rout_id, check, true);
                    check++;
                }
            }
        } else if (tok == (uint8_t)cmdENDIF || tok == (uint8_t)cmdEND_IF) {
            if (depth > 0) depth--;
        } else if (tok == (uint8_t)cmdSELECT_CASE) {
            // Legacy SELECT evaluates its selector and CASE expressions through
            // findvar(), so parameters and locals must live in the variable table.
            r->tier_fast = 0;
            r->has_legacy = 1;
            depth++;
        } else if (tok == vm_tok.cmd_for || tok == vm_tok.cmd_do || tok == vm_tok.cmd_while) {
            depth++;
        } else if (tok == vm_tok.cmd_next || tok == vm_tok.cmd_loop || tok == vm_tok.cmd_wend || tok == (uint8_t)cmdEND_SELECT) {
            if (depth > 0) depth--;
        } else if (tok == vm_tok.cmd_goto || tok == vm_tok.cmd_gosub) {
            seen_jump = true;
        } else if (tok == vm_tok.cmd_local || tok == vm_tok.cmd_static) {
            scan_routine_decl_stmt(r, rout_id, scan, depth > 0 || seen_jump);
        } else if (tok == vm_tok.cmd_dim) {
            r->tier_fast = 0;
            r->has_legacy = 1;
        } else if (tok == vm_tok.cmd_erase || tok == vm_tok.cmd_redim) {
            r->tier_fast = 0;
            r->has_legacy = 1;
        } else if (tok != vm_tok.cmd_let && tok != vm_tok.cmd_inc &&
                   tok != (uint8_t)cmdIF && tok != (uint8_t)cmdELSE &&
                   tok != (uint8_t)cmdELSEIF && tok != (uint8_t)cmdELSE_IF &&
                   tok != (uint8_t)cmdENDIF && tok != (uint8_t)cmdEND_IF &&
                   tok != vm_tok.cmd_for && tok != vm_tok.cmd_next &&
                   tok != vm_tok.cmd_do && tok != vm_tok.cmd_loop &&
                   tok != vm_tok.cmd_while && tok != vm_tok.cmd_wend &&
                   tok != (uint8_t)cmdCASE &&
                   tok != (uint8_t)cmdCASE_ELSE && tok != (uint8_t)cmdEND_SELECT &&
                   tok != vm_tok.cmd_exit && tok != vm_tok.cmd_exitdo && tok != vm_tok.cmd_exitfor &&
                   tok != vm_tok.cmd_exitsub && tok != vm_tok.cmd_exitfun &&
                   tok != vm_tok.cmd_continue && tok != vm_tok.cmd_goto &&
                   tok != vm_tok.cmd_gosub && tok != vm_tok.cmd_return &&
                   tok != vm_tok.cmd_end) {
            // Either a SUB call or a built-in legacy command like PRINT/SPRITE
            if (isnamestart((unsigned char)*scan)) {
                int sub_i = find_routine_by_name(scan, 0);
                if (sub_i < 0) { r->tier_fast = 0; r->has_legacy = 1; }
                // Wait: what if a Tier A SUB calls a Tier B SUB passing a local by ref?
                // Handled seamlessly because Tier-A frame cell pointers stay alive on vm_local_cells!
            } else {
                r->tier_fast = 0;
                r->has_legacy = 1;
            }
        }

        skipelement(scan);
        scan = next_exec_stmt_on_or_after(scan);
    }
    if (r->tier_fast && r->is_fun && (r->local_count + 1) > MCP_VM_MAX_FAST_LOCALS)
        r->tier_fast = 0;
}

static void pass1_scan_program(void)
{
    char *p = (char *)ProgMemory;
    int16_t cur_rout = -1;

    for (uint16_t i = 0; i < MAXSUBFUN && subfun[i]; i++) {
        McpAot.routines_len = i + 1;
    }
    // Initialize headers in source order cleanly via subfun[] pointers
    for (uint16_t i = 0; i < McpAot.routines_len; i++) {
        pass1_parse_routine_header(i, subfun[i]);
    }

    while (1) {
        if ((p[0] == 0 && p[1] == 0) || (p[0] == (char)0xff && p[1] == (char)0xff)) break;
        if (*p == 0) p++;
        if (*p == T_NEWLINE) {
            if (McpAot.lines_len < MCP_VM_MAX_LINES) {
                cc.cur_line_idx = McpAot.lines_len;
                McpAot.lines[McpAot.lines_len++] = prog_off(p);
            }
            p++;
            uint16_t ln = 0;
            if (*p == T_LINENBR) {
                ln = (uint16_t)((unsigned char)p[1] | ((unsigned char)p[2] << 8));
                p += 3;
            }
            skipspace(p);
            if (*p == T_LABEL) {
                int llen = (unsigned char)p[1];
                char lname[MAXVARLEN + 1];
                int cp = llen < MAXVARLEN ? llen : MAXVARLEN;
                upper_copy(lname, p + 2, cp);
                p += llen + 2;
                skipspace(p);
                char *target = next_exec_stmt_on_or_after(p);
                if (cc.label_count < MAX_C_LABELS) {
                    strcpy(cc.labels[cc.label_count].name, lname);
                    cc.labels[cc.label_count].stmt_off = prog_off(target);
                    cc.labels[cc.label_count].rout_id = cur_rout;
                    cc.label_count++;
                }
            }
            if (ln && cc.linenum_count < MAX_C_LINENUMS) {
                char *target = next_exec_stmt_on_or_after(p);
                cc.linenums[cc.linenum_count].line_nbr = ln;
                cc.linenums[cc.linenum_count].stmt_off = prog_off(target);
                cc.linenum_count++;
            }
        } else {
            skipspace(p);
        }

        if (*p == 0 || *p == '\'') { skipelement(p); continue; }
        uint8_t tok = (uint8_t)*p;
        if (tok == (uint8_t)cmdSUB || tok == (uint8_t)cmdFUN) {
            uint32_t off = prog_off(p + 1);
            for (uint16_t s = 0; s < McpAot.routines_len; s++) {
                if (McpAot.routines[s].header_off <= off + 4 && McpAot.routines[s].body_off >= off) {
                    cur_rout = (int16_t)s;
                    break;
                }
            }
        } else if (tok == vm_tok.cmd_endsub || tok == vm_tok.cmd_endfun) {
            cur_rout = -1;
        } else if (tok == vm_tok.cmd_option) {
            if (checkstring(p + 1, "DEFAULT")) cc.has_option_default = true;
        } else if (tok == vm_tok.cmd_const) {
            char *q = p + 1;
            while (*q && *q != '\'') {
                skipspace(q);
                char cname[MAXVARLEN + 1];
                int clen = 0, csuf = VM_T_DYN;
                if (!parse_var_name_only(&q, cname, &clen, &csuf)) break;
                if (cur_rout == -1)
                    record_decl_top(cname, (uint8_t)csuf, 0, false, prog_off(p));
                else
                    record_decl(cur_rout, cname, (uint8_t)csuf, 0, false, false, false, false);
                int pd = 0;
                while (*q) {
                    if (*q == '"') { q++; while (*q && *q != '"') q++; if (*q == '"') q++; continue; }
                    if (*q == '(' || (tokentype((unsigned char)*q) & T_FUN)) pd++;
                    else if (*q == ')') { if (pd > 0) pd--; }
                    else if (*q == ',' && pd == 0) { q++; break; }
                    else if (*q == '\'') break;
                    q++;
                }
                if (!*q || *q == '\'') break;
            }
        } else if (tok == vm_tok.cmd_type) {
            char *end = McpRecordDefinitionEnd(p + 1);
            if (end) { p = end; skipelement(p); continue; }
        } else if (cur_rout == -1 && tok == vm_tok.cmd_dim) {
            // Record global DIM types/records
            char *q = p + 1;
            skipspace(q);
            int imp_t = VM_T_DYN;
            if (*q == tokenAS) q++;
            skipspace(q);
            char *after = vm_check_type_spec(q, &imp_t);
            if (imp_t & T_IMPLIED) { imp_t = TypeMask(imp_t); q = after; }
            else imp_t = VM_T_DYN;
            while (*q) {
                skipspace(q);
                char gname[MAXVARLEN + 1];
                int glen = 0, gsuf = VM_T_DYN;
                if (!parse_var_name_only(&q, gname, &glen, &gsuf)) break;
                bool garr = false;
                skipspace(q);
                if (*q == '(') {
                    garr = true;
                    q = McpFindCloseBracket(q);
                    if (q && *q == ')') q++; else break;
                }
                int gtype = gsuf != VM_T_DYN ? gsuf : imp_t;
                int grec = 0;
                skipspace(q);
                if (*q == tokenAS) {
                    q++;
                    skipspace(q);
                    char *tafter = vm_check_type_spec(q, &gtype);
                    if (gtype & T_IMPLIED) { gtype = TypeMask(gtype); q = tafter; }
                    else { grec = McpRecordType(&q); gtype = grec ? T_RECORD : VM_T_DYN; }
                }
                if (gtype == VM_T_DYN && !cc.has_option_default && DefaultType == T_NBR && varcnt == 0 && !grec)
                    gtype = T_NBR;
                record_decl_top(gname, (uint8_t)gtype, (uint8_t)grec, garr, prog_off(p));
                int pd = 0;
                while (*q) {
                    if (*q == '"') { q++; while (*q && *q != '"') q++; if (*q == '"') q++; continue; }
                    if (*q == '(' || (tokentype((unsigned char)*q) & T_FUN)) pd++;
                    else if (*q == ')') { if (pd > 0) pd--; }
                    else if (*q == ',' && pd == 0) { q++; break; }
                    else if (*q == '\'') break;
                    q++;
                }
                if (!*q || *q == '\'') break;
            }
        } else if (cur_rout == -1 && tok == vm_tok.cmd_clear) {
            end_top_decls(NULL, prog_off(p));
        } else if (cur_rout == -1 && tok == vm_tok.cmd_erase) {
            char *q = p + 1;
            uint32_t eoff = prog_off(p);
            while (*q && *q != '\'') {
                skipspace(q);
                char ename[MAXVARLEN + 1];
                int elen = 0, esuf = 0;
                if (!parse_var_name_only(&q, ename, &elen, &esuf)) break;
                end_top_decls(ename, eoff);
                skipspace(q);
                if (*q == '(') {
                    q = McpFindCloseBracket(q);
                    if (q && *q == ')') q++; else break;
                }
                skipspace(q);
                if (*q == ',') { q++; continue; }
                break;
            }
        }
        skipelement(p);
    }
}

// ---------------------------------------------------------------------------
// Pass 2: Expression & Target Compilers
// ---------------------------------------------------------------------------

static inline char *skip_sp_ptr(char *p)
{
    while (*p == ' ') p++;
    return p;
}

static bool compile_expr(char **pp, int min_prec, int *out_type);

static void emit_coerce(int from_type, int to_type)
{
    if (from_type == to_type) return;
    if (from_type == T_INT && to_type == T_NBR) {
        emit(VM_OP_I2F, 0, 0);
    } else if (from_type == T_NBR && to_type == T_INT) {
        emit(VM_OP_F2I, 0, 0);
    } else if (from_type == VM_T_DYN && to_type == T_INT) {
        emit(VM_OP_DYN_TO_I, 0, 0);
    } else if (from_type == VM_T_DYN && to_type == T_NBR) {
        emit(VM_OP_DYN_TO_F, 0, 0);
    }
}

static bool split_call_args(char *p, char **arg_starts, char **arg_ends, int *argc_out, char **end_after_paren)
{
    int count = 0;
    skipspace(p);
    if (*p != '(') {
        *argc_out = 0;
        *end_after_paren = p;
        return true;
    }
    p++;
    skipspace(p);
    if (*p == ')') {
        *argc_out = 0;
        *end_after_paren = p + 1;
        return true;
    }
    while (count < MCP_VM_MAX_CALL_ARGS) {
        arg_starts[count] = p;
        int depth = 0;
        while (*p) {
            if (*p == '"') {
                p++;
                while (*p && *p != '"') p++;
                if (*p == '"') p++;
                continue;
            }
            if (*p == '(' || (tokentype((unsigned char)*p) & T_FUN)) depth++;
            else if (*p == ')') {
                if (depth == 0) break;
                depth--;
            } else if (*p == ',' && depth == 0) {
                break;
            }
            p++;
        }
        arg_ends[count] = p;
        count++;
        if (*p == ',') { p++; continue; }
        if (*p == ')') { *end_after_paren = p + 1; *argc_out = count; return true; }
        return false;
    }
    return false;
}

static int compiler_record_ptr_chain(char **pp, const char *upper_name, int len,
                                      int suffix_type, int *out_field_type,
                                      int *out_max_str_len, bool *is_var_ref)
{
    // Returns 1 if emitted pointer onto stack, 0 if fallback needed
    int rec_type = 0;
    bool is_arr = false;
    int vtype = infer_var_type(cc.cur_rout, upper_name, suffix_type, &rec_type, &is_arr);
    char *p = *pp;
    skipspace(p);

    if (!rec_type) return 0;

    bool is_glob = is_var_global_in_routine(cc.cur_rout, upper_name);
    uint16_t vid = intern_var_binding(upper_name, len, vtype, is_glob, is_arr, false, true);

    if (*p == '(') {
        // Array of records! Compile indices & use VM_OP_APTRN
        char *starts[MAXDIM], *ends[MAXDIM], *after;
        int nd = 0;
        if (!split_call_args(p, starts, ends, &nd, &after) || nd <= 0 || nd > MAXDIM) return 0;
        for (int i = 0; i < nd; i++) {
            char *ap = starts[i];
            int at = 0;
            if (!compile_expr(&ap, 0, &at)) return 0;
            skipspace(ap);
            if (ap != ends[i]) return 0;
            emit_coerce(at, T_INT);
        }
        emit(VM_OP_APTRN, (uint8_t)nd, vid);
        p = after;
    } else {
        emit(VM_OP_VPTR, 0, vid);
    }

    int cur_rec = rec_type;
    int ftype = T_RECORD;
    int fsize = 0;
    skipspace(p);
    while (*p == '.') {
        p++;
        skipspace(p);
        char fname[MAXVARLEN + 1];
        int flen = 0;
        if (!isnamestart((unsigned char)*p)) return 0;
        while ((isalnum((unsigned char)*p) || *p == '_') && flen < MAXVARLEN)
            fname[flen++] = (char)toupper((unsigned char)*p++);
        fname[flen] = 0;
        // Structure member types are fixed by TYPE; suffixes must raise an error in McpRecordMember
        if (*p == '%' || *p == '!' || *p == '$') return 0;

        size_t off = 0, stride = 0;
        int mt = 0, mrec = 0, mcap = 0, mdim = 0;
        short mupper[MAXDIM] = {0};
        if (!McpLookupRecordMember(cur_rec, fname, &off, &mt, &mrec, &mcap, &mdim, mupper, &stride))
            return 0;
        if (off > 0) emit(VM_OP_PTR_ADD, 0, (uint16_t)off);

        skipspace(p);
        if (mdim > 0) {
            if (*p != '(') return 0;
            char *starts[MAXDIM], *ends[MAXDIM], *after;
            int nd = 0;
            if (!split_call_args(p, starts, ends, &nd, &after) || nd != mdim) return 0;
            for (int i = 0; i < nd; i++) {
                char *ap = starts[i];
                int at = 0;
                if (!compile_expr(&ap, 0, &at)) return 0;
                skipspace(ap);
                if (ap != ends[i]) return 0;
                emit_coerce(at, T_INT);
            }
            if (McpAot.arrdims_len >= MCP_VM_MAX_ARRDIMS) { cc.failed = true; return 0; }
            uint16_t did = McpAot.arrdims_len++;
            McpVmArrDim *ad = &McpAot.arrdims[did];
            ad->stride = (uint16_t)stride;
            ad->ndims = (uint8_t)mdim;
            memcpy(ad->upper, mupper, sizeof(ad->upper));
            emit((mdim == 1) ? VM_OP_PTR_IDX1 : VM_OP_PTR_IDXN, (uint8_t)mdim, did);
            p = after;
        }
        cur_rec = mrec;
        ftype = mt;
        fsize = mcap;
        skipspace(p);
        if (ftype != T_RECORD) break;
    }

    if (ftype == T_RECORD || *p == '.') return 0;
    *pp = p;
    *out_field_type = ftype;
    *out_max_str_len = fsize;
    if (is_var_ref) *is_var_ref = false;
    return 1;
}

static bool is_single_simple_lvalue(char *start, char *end, char *upper_out, int *len_out,
                                    int *stype_out, bool *is_array_whole)
{
    char *p = start;
    skipspace(p);
    if (!parse_var_name_only(&p, upper_out, len_out, stype_out)) return false;
    skipspace(p);
    if (*p == '(') {
        p++;
        skipspace(p);
        if (*p == ')') {
            p++;
            skipspace(p);
            if (p == end) {
                *is_array_whole = true;
                return true;
            }
        }
        return false;
    }
    *is_array_whole = false;
    return p == end;
}

static bool compile_user_call(int sub_id, char **pp, bool is_stmt, int *out_type)
{
    McpVmRoutine *r = &McpAot.routines[sub_id];
    char *p = *pp;
    char *starts[MCP_VM_MAX_CALL_ARGS], *ends[MCP_VM_MAX_CALL_ARGS], *after;
    int argc = 0;

    skipspace(p);
    if (r->is_fun) {
        if (!split_call_args(p, starts, ends, &argc, &after)) return false;
    } else {
        // SUB arguments may be in (...) OR bare comma-separated until end of element/statement
        if (*p == '(') {
            if (!split_call_args(p, starts, ends, &argc, &after)) return false;
        } else if (*p == 0 || *p == '\'') {
            argc = 0;
            after = p;
        } else {
            while (*p && argc < MCP_VM_MAX_CALL_ARGS) {
                starts[argc] = p;
                int depth = 0;
                while (*p) {
                    if (*p == '"') {
                        p++;
                        while (*p && *p != '"') p++;
                        if (*p == '"') p++;
                        continue;
                    }
                    if (*p == '(' || (tokentype((unsigned char)*p) & T_FUN)) depth++;
                    else if (*p == ')') { if (depth > 0) depth--; }
                    else if (*p == ',' && depth == 0) break;
                    else if (*p == '\'' && depth == 0) break;
                    p++;
                }
                ends[argc] = p;
                argc++;
                if (*p == ',') { p++; continue; }
                break;
            }
            after = p;
        }
    }
    if (argc > r->param_count) return false;

    // For Tier-B calls needing record/array/missing complex bindings, fallback if array whole param
    uint32_t by_ref_mask = 0;
    for (int i = 0; i < argc; i++) {
        char *as = starts[i], *ae = ends[i];
        while (ae > as && ae[-1] == ' ') ae--;
        skipspace(as);
        const McpVmLocalDesc *ld = &McpAot.locals_pool[r->local_start + i];
        if (as == ae) {
            // Omitted optional argument
            if (ld->is_array || ld->record_type || ld->type == T_STR) return false;
            emit_push_i32(0);
            if (ld->type == T_NBR) emit(VM_OP_I2F, 0, 0);
            emit(VM_OP_CALL_ARG_VAL, (uint8_t)ld->type, (uint16_t)i);
            continue;
        }
        char vname[MAXVARLEN + 1];
        int vlen = 0, vsuf = VM_T_DYN;
        bool whole_arr = false;
        if (is_single_simple_lvalue(as, ae, vname, &vlen, &vsuf, &whole_arr)) {
            if (whole_arr) {
                // Whole array parameter -> only Tier-B supports it; use legacy statement/expr if non-fast
                return false;
            }
            int vrec = 0;
            bool varr = false;
            int vtype = infer_var_type(cc.cur_rout, vname, vsuf, &vrec, &varr);
            if (vrec || varr) return false;
            // Check not calling user function with same name without parens?
            if (find_routine_by_name(vname, 1) >= 0) goto compile_val_arg;

            int fast_slot = find_fast_local_slot(cc.cur_rout, vname, NULL);
            if (fast_slot >= 0 && vtype == ld->type && (ld->type == T_INT || ld->type == T_NBR)) {
                emit(VM_OP_LPTR, (uint8_t)ld->type, (uint16_t)fast_slot);
                emit(VM_OP_CALL_ARG_REF, (uint8_t)ld->type, (uint16_t)i);
                by_ref_mask |= 1u << i;
                continue;
            }
            if (vtype == ld->type && vtype != VM_T_DYN) {
                bool g = is_var_global_in_routine(cc.cur_rout, vname);
                uint16_t vid = intern_var_binding(vname, vlen, vtype, g, false, vtype == T_STR, false);
                emit(VM_OP_VPTR, (uint8_t)vtype, vid);
                emit(VM_OP_CALL_ARG_REF, (uint8_t)ld->type, (uint16_t)i);
                by_ref_mask |= 1u << i;
                continue;
            }
        } else if (!ld->is_array && !ld->record_type &&
                   (ld->type == T_INT || ld->type == T_NBR || ld->type == T_STR)) {
            char *ap = as;
            char aname[MAXVARLEN + 1];
            int alen = 0, asuf = VM_T_DYN;
            if (parse_var_name_only(&ap, aname, &alen, &asuf) &&
                find_routine_by_name(aname, 1) < 0) {
                char *after_n = ap;
                skipspace(after_n);
                int vrec = 0;
                bool varr = false;
                int vtype = infer_var_type(cc.cur_rout, aname, asuf, &vrec, &varr);
                if (vrec && (*after_n == '.' || *after_n == '(')) {
                    int ftype = 0, fmax = 0;
                    char *rp = after_n;
                    uint16_t save_pc = McpAot.code_len;
                    if (compiler_record_ptr_chain(&rp, aname, alen, asuf, &ftype, &fmax, NULL) &&
                        skip_sp_ptr(rp) == ae && ftype == ld->type) {
                        emit(VM_OP_CALL_ARG_REF, (uint8_t)ld->type, (uint16_t)i);
                        by_ref_mask |= 1u << i;
                        continue;
                    }
                    McpAot.code_len = save_pc;
                } else if (!vrec && *after_n == '(' && vtype == ld->type) {
                    char *idx_s[MAXDIM], *idx_e[MAXDIM], *after_p = NULL;
                    int nd = 0;
                    if (split_call_args(after_n, idx_s, idx_e, &nd, &after_p) &&
                        nd > 0 && nd <= MAXDIM && skip_sp_ptr(after_p) == ae) {
                        uint16_t save_pc = McpAot.code_len;
                        bool ok = true;
                        for (int k = 0; k < nd && ok; k++) {
                            char *kp = idx_s[k];
                            int kt = 0;
                            ok = compile_expr(&kp, 0, &kt) && skip_sp_ptr(kp) == idx_e[k] && kt != T_STR;
                            if (ok) emit_coerce(kt, T_INT);
                        }
                        if (ok) {
                            bool g = is_var_global_in_routine(cc.cur_rout, aname);
                            uint16_t vid = intern_var_binding(aname, alen, vtype, g, true, vtype == T_STR, false);
                            emit(VM_OP_APTRN, (uint8_t)nd, vid);
                            emit(VM_OP_CALL_ARG_REF, (uint8_t)ld->type, (uint16_t)i);
                            by_ref_mask |= 1u << i;
                            continue;
                        }
                        McpAot.code_len = save_pc;
                    }
                }
            }
        }
    compile_val_arg:;
        int atype = 0;
        char *ep = as;
        if (!compile_expr(&ep, 0, &atype)) return false;
        skipspace(ep);
        if (ep != ae) return false;
        if (ld->type == T_STR) {
            if (atype != T_STR) return false;
        } else if (atype == T_STR) {
            return false;
        } else if (ld->type == T_INT || ld->type == T_NBR) {
            emit_coerce(atype, ld->type);
        }
        emit(VM_OP_CALL_ARG_VAL, (uint8_t)ld->type, (uint16_t)i);
    }

    (void)by_ref_mask;
    if (r->tier_fast && is_stmt) {
        // Fast SUB call has no return value pushed
        emit(VM_OP_CALL_FAST, (uint8_t)argc, (uint16_t)sub_id);
    } else if (r->tier_fast) {
        emit(VM_OP_CALL_FAST, (uint8_t)argc, (uint16_t)sub_id);
    } else {
        // Note: if any arg was omitted string/array, already returned false above.
        emit(VM_OP_CALL_VARTBL, (uint8_t)argc, (uint16_t)sub_id);
    }
    if (is_stmt && r->is_fun) emit(VM_OP_POP, 0, 1);

    *pp = after;
    if (out_type) *out_type = r->return_type;
    return true;
}

static bool compile_builtin_call(uint8_t tok, char **pp, int *out_type)
{
    char *p = *pp;
    // Constant / zero-arg built-ins
    if (tok == vm_tok.fn_pi) {
        *pp = p + 1;
        emit_push_f32(3.14159265358979323846f);
        *out_type = T_NBR;
        return true;
    }
    if (tok == vm_tok.fn_timer) {
        *pp = p + 1;
        emit(VM_OP_BUILTIN, 0, VM_BI_TIMER);
        *out_type = T_INT;
        return true;
    }

    // Argument-taking functions: tok is e.g. "Sin(" where '(' was included in the token!
    if (!(tokentype(tok) & T_FUN)) {
        // Zero-arg T_FNA like Date$, MM.HRes etc. -> VM_OP_LEGACY_FUN
        uint16_t fid = add_legacy_fun(tok, p + 1, 0);
        emit(VM_OP_LEGACY_FUN, 0, fid);
        *pp = p + 1;
        int tt = tokentype(tok) & (T_INT | T_NBR | T_STR);
        *out_type = (tt == T_INT || tt == T_NBR || tt == T_STR) ? tt : VM_T_DYN;
        return true;
    }

    char *arg_start = p + 1;
    char *close = McpFindCloseBracket(p);
    if (!close || *close != ')') return false;

    // Parse comma-separated arguments inside (...)
    char *starts[4], *ends[4];
    int argc = 0;
    char *scan = arg_start;
    skipspace(scan);
    if (scan < close) {
        while (argc < 4 && scan <= close) {
            starts[argc] = scan;
            int pd = 0;
            while (scan < close) {
                if (*scan == '"') {
                    scan++;
                    while (scan < close && *scan != '"') scan++;
                    if (scan < close) scan++;
                    continue;
                }
                if (*scan == '(' || (tokentype((unsigned char)*scan) & T_FUN)) pd++;
                else if (*scan == ')') { if (pd > 0) pd--; }
                else if (*scan == ',' && pd == 0) break;
                scan++;
            }
            ends[argc] = scan;
            argc++;
            if (scan < close && *scan == ',') { scan++; continue; }
            break;
        }
    }

    // Check Choice(cond, a, b) -> MUST short-circuit!
    if (tok == vm_tok.fn_choice && argc == 3) {
        char *c0 = starts[0], *c1 = starts[1], *c2 = starts[2];
        int t0 = 0, t1 = 0, t2 = 0;
        if (!compile_expr(&c0, 0, &t0)) goto fallback_fun;
        if (skip_sp_ptr(c0) != ends[0] || t0 == T_STR) goto fallback_fun;
        uint8_t jz_op = (t0 == T_INT) ? VM_OP_JZ_I : (t0 == T_NBR ? VM_OP_JZ_F : VM_OP_JZ_DYN);
        uint16_t jz_false = emit(jz_op, 0, 0);
        uint16_t snap_pc = McpAot.code_len;
        if (!compile_expr(&c1, 0, &t1) || skip_sp_ptr(c1) != ends[1]) {
            McpAot.code_len = (uint16_t)(jz_false);
            goto fallback_fun;
        }
        uint16_t jmp_end = emit(VM_OP_JMP, 0, 0);
        patch_jmp(jz_false, McpAot.code_len);
        (void)snap_pc;
        if (!compile_expr(&c2, 0, &t2) || skip_sp_ptr(c2) != ends[2]) {
            McpAot.code_len = (uint16_t)(jz_false);
            goto fallback_fun;
        }
        patch_jmp(jmp_end, McpAot.code_len);
        *out_type = (t1 == t2 && t1 != VM_T_DYN) ? t1 : VM_T_DYN;
        *pp = close + 1;
        return true;
    }

    // Single-argument fast math / string / IO intrinsics
    if (argc == 1) {
        uint16_t bi = UINT16_MAX;
        int need_type = 0, ret_type = 0;
        if (tok == vm_tok.fn_abs) { bi = VM_BI_ABS; need_type = VM_T_DYN; ret_type = VM_T_DYN; }
        else if (tok == vm_tok.fn_sgn) { bi = VM_BI_SGN; need_type = VM_T_DYN; ret_type = T_INT; }
        else if (tok == vm_tok.fn_int) { bi = VM_BI_INT; need_type = VM_T_DYN; ret_type = T_INT; }
        else if (tok == vm_tok.fn_fix) { bi = VM_BI_FIX; need_type = VM_T_DYN; ret_type = T_INT; }
        else if (tok == vm_tok.fn_cint) { bi = VM_BI_CINT; need_type = VM_T_DYN; ret_type = T_INT; }
        else if (tok == vm_tok.fn_sqr) { bi = VM_BI_SQR; need_type = T_NBR; ret_type = T_NBR; }
        else if (tok == vm_tok.fn_sin) { bi = VM_BI_SIN; need_type = T_NBR; ret_type = T_NBR; }
        else if (tok == vm_tok.fn_cos) { bi = VM_BI_COS; need_type = T_NBR; ret_type = T_NBR; }
        else if (tok == vm_tok.fn_tan) { bi = VM_BI_TAN; need_type = T_NBR; ret_type = T_NBR; }
        else if (tok == vm_tok.fn_len) { bi = VM_BI_LEN; need_type = T_STR; ret_type = T_INT; }
        else if (tok == vm_tok.fn_asc) { bi = VM_BI_ASC; need_type = T_STR; ret_type = T_INT; }
        else if (tok == vm_tok.fn_chr) { bi = VM_BI_CHR; need_type = T_INT; ret_type = T_STR; }
        else if (tok == vm_tok.fn_keydown) { bi = VM_BI_KEYDOWN; need_type = T_INT; ret_type = T_INT; }

        if (bi != UINT16_MAX) {
            uint16_t save_pc = McpAot.code_len;
            char *ap = starts[0];
            int at = 0;
            if (compile_expr(&ap, 0, &at) && skip_sp_ptr(ap) == ends[0]) {
                if (need_type == T_STR && at != T_STR) { McpAot.code_len = save_pc; goto fallback_fun; }
                if (need_type != T_STR && at == T_STR) { McpAot.code_len = save_pc; goto fallback_fun; }
                if (need_type != VM_T_DYN) emit_coerce(at, need_type);
                else if (bi == VM_BI_ABS) ret_type = at;
                else if (at == T_INT && (bi == VM_BI_SGN || bi == VM_BI_INT || bi == VM_BI_FIX || bi == VM_BI_CINT)) {
                    // Nothing to do for INT/FIX/CINT on an int!
                    if (bi != VM_BI_SGN) { *out_type = T_INT; *pp = close + 1; return true; }
                }
                emit(VM_OP_BUILTIN, (uint8_t)at, bi);
                *out_type = ret_type;
                *pp = close + 1;
                return true;
            }
            McpAot.code_len = save_pc;
        }
    }

    // Two-arg intrinsics: MIN, MAX, LEFT$, RIGHT$, LGetByte
    if (argc == 2 && (tok == vm_tok.fn_min || tok == vm_tok.fn_max)) {
        uint16_t save_pc = McpAot.code_len;
        char *a0 = starts[0], *a1 = starts[1];
        int t0 = 0, t1 = 0;
        if (compile_expr(&a0, 0, &t0) && skip_sp_ptr(a0) == ends[0] && t0 != T_STR &&
            compile_expr(&a1, 0, &t1) && skip_sp_ptr(a1) == ends[1] && t1 != T_STR) {
            emit(VM_OP_BUILTIN, (uint8_t)((t0 & 0xF) | ((t1 & 0xF) << 4)),
                 tok == vm_tok.fn_min ? VM_BI_MIN2 : VM_BI_MAX2);
            *out_type = VM_T_DYN;
            *pp = close + 1;
            return true;
        }
        McpAot.code_len = save_pc;
    }

    if (argc == 2 && (tok == vm_tok.fn_left || tok == vm_tok.fn_right)) {
        uint16_t save_pc = McpAot.code_len;
        char *a0 = starts[0], *a1 = starts[1];
        int t0 = 0, t1 = 0;
        if (compile_expr(&a0, 0, &t0) && skip_sp_ptr(a0) == ends[0] && t0 == T_STR &&
            compile_expr(&a1, 0, &t1) && skip_sp_ptr(a1) == ends[1] && t1 != T_STR) {
            emit_coerce(t1, T_INT);
            emit(VM_OP_BUILTIN, 2, tok == vm_tok.fn_left ? VM_BI_LEFT : VM_BI_RIGHT);
            *out_type = T_STR;
            *pp = close + 1;
            return true;
        }
        McpAot.code_len = save_pc;
    }

    if ((argc == 2 || argc == 3) && tok == vm_tok.fn_mid) {
        uint16_t save_pc = McpAot.code_len;
        char *a0 = starts[0], *a1 = starts[1];
        int t0 = 0, t1 = 0, t2 = 0;
        if (compile_expr(&a0, 0, &t0) && skip_sp_ptr(a0) == ends[0] && t0 == T_STR &&
            compile_expr(&a1, 0, &t1) && skip_sp_ptr(a1) == ends[1] && t1 != T_STR) {
            emit_coerce(t1, T_INT);
            if (argc == 3) {
                char *a2 = starts[2];
                if (!compile_expr(&a2, 0, &t2) || skip_sp_ptr(a2) != ends[2] || t2 == T_STR) {
                    McpAot.code_len = save_pc;
                    goto fallback_fun;
                }
                emit_coerce(t2, T_INT);
            }
            emit(VM_OP_BUILTIN, (uint8_t)argc, VM_BI_MID);
            *out_type = T_STR;
            *pp = close + 1;
            return true;
        }
        McpAot.code_len = save_pc;
    }

    if (argc == 3 && tok == vm_tok.fn_rgb) {
        uint16_t save_pc = McpAot.code_len;
        bool ok = true;
        for (int i = 0; i < 3 && ok; i++) {
            char *ai = starts[i];
            int ti = 0;
            ok = compile_expr(&ai, 0, &ti) && skip_sp_ptr(ai) == ends[i] && ti != T_STR;
            if (ok) emit_coerce(ti, T_INT);
        }
        if (ok) {
            emit(VM_OP_BUILTIN, 3, VM_BI_RGB);
            *out_type = T_INT;
            *pp = close + 1;
            return true;
        }
        McpAot.code_len = save_pc;
    }

    // Fast PEEK(BYTE/SHORT/WORD/INTEGER/FLOAT addr)
    if (argc == 1 && tok == vm_tok.fn_peek) {
        char *q = starts[0];
        skipspace(q);
        uint16_t bi = UINT16_MAX;
        int rt = T_INT;
        char *after_kw = NULL;
        if ((after_kw = checkstring(q, "BYTE")) != NULL) { bi = VM_BI_PEEK_BYTE; rt = T_INT; }
        else if ((after_kw = checkstring(q, "SHORT")) != NULL) { bi = VM_BI_PEEK_SHORT; rt = T_INT; }
        else if ((after_kw = checkstring(q, "WORD")) != NULL) { bi = VM_BI_PEEK_WORD; rt = T_INT; }
        else if ((after_kw = checkstring(q, "INTEGER")) != NULL) { bi = VM_BI_PEEK_INT; rt = T_INT; }
        else if ((after_kw = checkstring(q, "FLOAT")) != NULL) { bi = VM_BI_PEEK_FLOAT; rt = T_NBR; }
        if (bi != UINT16_MAX) {
            uint16_t save_pc = McpAot.code_len;
            int at = 0;
            if (compile_expr(&after_kw, 0, &at) && skip_sp_ptr(after_kw) == ends[0] && at != T_STR) {
                emit_coerce(at, T_INT);
                emit(VM_OP_BUILTIN, 1, bi);
                *out_type = rt;
                *pp = close + 1;
                return true;
            }
            McpAot.code_len = save_pc;
        }
    }

fallback_fun:;
    // Fallback to legacy tokentbl[tok].fptr() setting ep = NUL-terminated args slice
    uint16_t arg_len = (uint16_t)(close - (p + 1));
    uint16_t fid = add_legacy_fun(tok, p + 1, arg_len);
    emit(VM_OP_LEGACY_FUN, 0, fid);
    *pp = close + 1;
    int tt = tokentype(tok) & (T_INT | T_NBR | T_STR);
    *out_type = (tt == T_INT || tt == T_NBR || tt == T_STR) ? tt : VM_T_DYN;
    return true;
}

static bool compile_primary(char **pp, int *out_type)
{
    char *p = *pp;
    skipspace(p);

    // 1. Unary NOT
    if ((uint8_t)*p == vm_tok.op_not) {
        p++;
        int vt = 0;
        if (!compile_primary(&p, &vt) || vt == T_STR) return false;
        emit(VM_OP_NOT, (uint8_t)vt, 0);
        *out_type = T_INT;
        *pp = p;
        return true;
    }

    // 2. Unary '+' / '-'
    if ((uint8_t)*p == vm_tok.op_add || (uint8_t)*p == vm_tok.op_sub) {
        bool neg = ((uint8_t)*p == vm_tok.op_sub);
        char *after_op = p + 1;
        skipspace(after_op);
        if (!(isdigit((unsigned char)*after_op) || *after_op == '.')) {
            p = after_op;
            int vt = 0;
            if (!compile_primary(&p, &vt) || vt == T_STR) return false;
            if (neg) {
                if (vt == T_INT) emit(VM_OP_INEG, 0, 0);
                else if (vt == T_NBR) emit(VM_OP_FNEG, 0, 0);
                else emit(VM_OP_DYN_NEG, 0, 0);
            }
            *out_type = vt;
            *pp = p;
            return true;
        }
        // Otherwise fall through so signed literal like -2147483648 parses with sign!
    }

    // 3. Parenthesized expression
    if (*p == '(') {
        p++;
        int vt = 0;
        if (!compile_expr(&p, 0, &vt)) return false;
        skipspace(p);
        if (*p != ')') return false;
        *out_type = vt;
        *pp = p + 1;
        return true;
    }

    // 4. Built-in function (T_FUN or T_FNA)
    if (tokentype((unsigned char)*p) & (T_FUN | T_FNA)) {
        *pp = p;
        return compile_builtin_call((uint8_t)*p, pp, out_type);
    }

    // 5. String literal
    if (*p == '"') {
        p++;
        char *start = p;
        while (*p && *p != '"') p++;
        int len = (int)(p - start);
        if (*p == '"') p++;
        uint16_t kidx = add_const_str_mm(start, len);
        emit(VM_OP_SPUSH_K, 0, kidx);
        *out_type = T_STR;
        *pp = p;
        return true;
    }

    // 6. Based integer literal (&H, &O, &B)
    if (*p == '&') {
        MMINT val = 0;
        char *np = p;
        if (McpDecodeBasedInteger(&np, &val) != MCP_INTEGER_OK) return false;
        emit_push_i32(val);
        *out_type = T_INT;
        *pp = np;
        return true;
    }

    // 7. Decimal integer or float literal (with optional tokenized leading +/-)
    if (isdigit((unsigned char)*p) || *p == '.' || (uint8_t)*p == vm_tok.op_add || (uint8_t)*p == vm_tok.op_sub) {
        char ts[24];
        int tlen = 0;
        bool is_int = true;
        if ((uint8_t)*p == vm_tok.op_add) { ts[tlen++] = '+'; p++; skipspace(p); }
        else if ((uint8_t)*p == vm_tok.op_sub) { ts[tlen++] = '-'; p++; skipspace(p); }
        while ((isdigit((unsigned char)*p) || toupper((unsigned char)*p) == 'E' ||
                *p == '-' || *p == '+' || *p == '.') && tlen < 22) {
            if (toupper((unsigned char)*p) == 'E' || *p == '.') is_int = false;
            ts[tlen++] = *p++;
        }
        ts[tlen] = 0;
        if (is_int) {
            errno = 0;
            char *ep = NULL;
            long v = strtol(ts, &ep, 10);
            if (errno == ERANGE || ep == ts) return false;
            emit_push_i32((int32_t)v);
            *out_type = T_INT;
        } else {
            char *ep = NULL;
            float f = McpParseFloat(ts, &ep);
            emit_push_f32(f);
            *out_type = T_NBR;
        }
        *pp = p;
        return true;
    }

    // 8. User FUNCTION call or Variable / Array / Record member
    if (isnamestart((unsigned char)*p)) {
        char *orig = p;
        char upper[MAXVARLEN + 1];
        int len = 0, suf = VM_T_DYN;
        if (!parse_var_name_only(&p, upper, &len, &suf)) return false;

        // Check user-defined FUNCTION first (matches MMBasic: FindSubFun(p, 1))
        char *after_name = p;
        skipspace(after_name);
        int sub_id = find_routine_by_name(upper, 1);
        if (sub_id >= 0 && (*after_name == '(' || McpAot.routines[sub_id].param_count == 0)) {
            if (*after_name == '(') {
                *pp = after_name;
                return compile_user_call(sub_id, pp, false, out_type);
            }
            // Zero-arg function without parens
            emit(McpAot.routines[sub_id].tier_fast ? VM_OP_CALL_FAST : VM_OP_CALL_VARTBL, 0, (uint16_t)sub_id);
            *out_type = McpAot.routines[sub_id].return_type;
            *pp = p;
            return true;
        }

        // Check TYPE record member chain (e.g., a.x, arr(i).x)
        int rec_type = 0;
        bool decl_arr = false;
        int vtype = infer_var_type(cc.cur_rout, upper, suf, &rec_type, &decl_arr);
        if (rec_type) {
            char *rp = after_name;
            int ftype = 0, fmax = 0;
            uint16_t save_pc = McpAot.code_len;
            if (compiler_record_ptr_chain(&rp, upper, len, suf, &ftype, &fmax, NULL)) {
                emit(ftype == T_INT ? VM_OP_PTR_LOAD_I : (ftype == T_NBR ? VM_OP_PTR_LOAD_F : VM_OP_PTR_LOAD_S), 0, 0);
                *out_type = ftype;
                *pp = rp;
                return true;
            }
            McpAot.code_len = save_pc;
            return false;
        }
        if (*after_name == '.') return false;

        // Check Tier-A fast local scalar
        if (*after_name != '(') {
            uint8_t ltype = 0;
            int fast_slot = find_fast_local_slot(cc.cur_rout, upper, &ltype);
            if (fast_slot >= 0) {
                emit(ltype == T_INT ? VM_OP_LGET_I : VM_OP_LGET_F, 0, (uint16_t)fast_slot);
                *out_type = ltype;
                *pp = p;
                return true;
            }
            bool is_glob = is_var_global_in_routine(cc.cur_rout, upper);
            uint16_t vid = intern_var_binding(upper, len, vtype, is_glob, false, vtype == T_STR, false);
            if (vtype == T_INT) emit(VM_OP_VGET_I, 0, vid);
            else if (vtype == T_NBR) emit(VM_OP_VGET_F, 0, vid);
            else if (vtype == T_STR) emit(VM_OP_VGET_S, 0, vid);
            else emit(VM_OP_VGET_DYN, 0, vid);
            *out_type = vtype;
            *pp = p;
            return true;
        }

        // Array element access: arr(idx1 [, idx2, ...])
        char *starts[MAXDIM], *ends[MAXDIM], *after_paren;
        int nd = 0;
        if (!split_call_args(after_name, starts, ends, &nd, &after_paren) || nd <= 0 || nd > MAXDIM) {
            (void)orig;
            return false;
        }
        uint16_t save_pc = McpAot.code_len;
        for (int i = 0; i < nd; i++) {
            char *ap = starts[i];
            int at = 0;
            if (!compile_expr(&ap, 0, &at) || skip_sp_ptr(ap) != ends[i] || at == T_STR) {
                McpAot.code_len = save_pc;
                return false;
            }
            emit_coerce(at, T_INT);
        }
        bool is_glob = is_var_global_in_routine(cc.cur_rout, upper);
        uint16_t vid = intern_var_binding(upper, len, vtype, is_glob, true, vtype == T_STR, false);
        if (nd == 1 && (vtype == T_INT || vtype == T_NBR || vtype == T_STR)) {
            emit(vtype == T_INT ? VM_OP_AGET1_I : (vtype == T_NBR ? VM_OP_AGET1_F : VM_OP_AGET1_S), 0, vid);
        } else if (nd == 2 && (vtype == T_INT || vtype == T_NBR)) {
            emit(vtype == T_INT ? VM_OP_AGET2_I : VM_OP_AGET2_F, 0, vid);
        } else {
            emit(VM_OP_AGETN, (uint8_t)nd, vid);
        }
        *out_type = vtype;
        *pp = after_paren;
        return true;
    }

    return false;
}

static bool map_op_token(uint8_t tok, uint8_t *dyn_op, uint8_t *int_op, uint8_t *flt_op, uint8_t *str_op, int *prec, int *rule_mask)
{
    if (!(tokentype(tok) & T_OPER)) return false;
    *prec = (int)tokentbl[tok - C_BASETOKEN].precedence;
    *rule_mask = tokentbl[tok - C_BASETOKEN].type & (T_NBR | T_INT);
    *int_op = *flt_op = *str_op = VM_OP_NOP;

    if (tok == vm_tok.op_add) { *dyn_op = VM_DYN_ADD; *int_op = VM_OP_IADD; *flt_op = VM_OP_FADD; *str_op = VM_OP_SADD; return true; }
    if (tok == vm_tok.op_sub) { *dyn_op = VM_DYN_SUB; *int_op = VM_OP_ISUB; *flt_op = VM_OP_FSUB; return true; }
    if (tok == vm_tok.op_mul) { *dyn_op = VM_DYN_MUL; *int_op = VM_OP_IMUL; *flt_op = VM_OP_FMUL; return true; }
    if (tok == vm_tok.op_div) { *dyn_op = VM_DYN_DIV; *flt_op = VM_OP_FDIV; return true; }
    if (tok == vm_tok.op_idiv) { *dyn_op = VM_DYN_IDIV; *int_op = VM_OP_IIDIV; return true; }
    if (tok == vm_tok.op_mod) { *dyn_op = VM_DYN_MOD; *int_op = VM_OP_IMOD; return true; }
    if (tok == vm_tok.op_exp) { *dyn_op = VM_DYN_POW; *int_op = VM_OP_IPOW; *flt_op = VM_OP_FPOW; return true; }
    if (tok == vm_tok.op_and) { *dyn_op = VM_DYN_AND; *int_op = VM_OP_IAND; return true; }
    if (tok == vm_tok.op_or)  { *dyn_op = VM_DYN_OR;  *int_op = VM_OP_IOR;  return true; }
    if (tok == vm_tok.op_xor) { *dyn_op = VM_DYN_XOR; *int_op = VM_OP_IXOR; return true; }
    if (tok == vm_tok.op_shl) { *dyn_op = VM_DYN_SHL; *int_op = VM_OP_ISHL; return true; }
    if (tok == vm_tok.op_shr) { *dyn_op = VM_DYN_SHR; *int_op = VM_OP_ISHR; return true; }
    if (tok == vm_tok.op_eq)  { *dyn_op = VM_DYN_EQ;  *int_op = VM_OP_IEQ;  *flt_op = VM_OP_FEQ; *str_op = VM_OP_SEQ; return true; }
    if (tok == vm_tok.op_ne)  { *dyn_op = VM_DYN_NE;  *int_op = VM_OP_INE;  *flt_op = VM_OP_FNE; *str_op = VM_OP_SNE; return true; }
    if (tok == vm_tok.op_lt)  { *dyn_op = VM_DYN_LT;  *int_op = VM_OP_ILT;  *flt_op = VM_OP_FLT; *str_op = VM_OP_SLT; return true; }
    if (tok == vm_tok.op_le || tok == vm_tok.op_le2) { *dyn_op = VM_DYN_LE; *int_op = VM_OP_ILE; *flt_op = VM_OP_FLE; *str_op = VM_OP_SLE; return true; }
    if (tok == vm_tok.op_gt)  { *dyn_op = VM_DYN_GT;  *int_op = VM_OP_IGT;  *flt_op = VM_OP_FGT; *str_op = VM_OP_SGT; return true; }
    if (tok == vm_tok.op_ge || tok == vm_tok.op_ge2) { *dyn_op = VM_DYN_GE; *int_op = VM_OP_IGE; *flt_op = VM_OP_FGE; *str_op = VM_OP_SGE; return true; }
    return false;
}

static bool compile_expr_prec(char **pp, int max_prec, int *out_type)
{
    int lt = 0;
    if (!compile_primary(pp, &lt)) return false;

    while (1) {
        char *p = *pp;
        skipspace(p);
        uint8_t dyn_op, int_op, flt_op, str_op;
        int prec = 0, rule_mask = 0;
        if (!map_op_token((uint8_t)*p, &dyn_op, &int_op, &flt_op, &str_op, &prec, &rule_mask) ||
            prec >= max_prec) {
            *pp = p;
            *out_type = lt;
            return true;
        }
        p++; // consume operator

        // Save left code position to allow superinstruction folding (IADD_K, x^2)
        uint16_t rhs_start_pc = McpAot.code_len;
        int rt = 0;
        if (!compile_expr_prec(&p, prec, &rt)) return false;
        *pp = p;

        if ((lt == T_STR) != (rt == T_STR) && lt != VM_T_DYN && rt != VM_T_DYN) return false;
        if ((lt == T_STR || rt == T_STR)) {
            if (str_op == VM_OP_NOP) return false;
            emit(str_op, 0, 0);
            lt = (dyn_op == VM_DYN_ADD) ? T_STR : T_INT;
            continue;
        }

        // Peephole x + const / x - const on int32
        if ((dyn_op == VM_DYN_ADD || dyn_op == VM_DYN_SUB) && lt == T_INT && rt == T_INT &&
            McpAot.code_len == rhs_start_pc + 1 && McpAot.code[rhs_start_pc].op == VM_OP_IPUSH16) {
            int32_t imm = McpAot.code[rhs_start_pc].s;
            if (dyn_op == VM_DYN_SUB) imm = -imm;
            if (imm >= -32768 && imm <= 32767) {
                McpAot.code[rhs_start_pc].op = VM_OP_IADD_K;
                McpAot.code[rhs_start_pc].a = 0;
                McpAot.code[rhs_start_pc].s = (int16_t)imm;
                lt = T_INT;
                continue;
            }
        }
        // Peephole x^2 -> DUP + IMUL/FMUL
        if (dyn_op == VM_DYN_POW && McpAot.code_len == rhs_start_pc + 1 &&
            McpAot.code[rhs_start_pc].op == VM_OP_IPUSH16 && McpAot.code[rhs_start_pc].s == 2 &&
            (lt == T_INT || lt == T_NBR)) {
            McpAot.code_len = rhs_start_pc;
            emit(VM_OP_DUP, 0, 0);
            emit(lt == T_INT ? VM_OP_IMUL : VM_OP_FMUL, 0, 0);
            continue;
        }

        if (lt != VM_T_DYN && rt != VM_T_DYN) {
            if (rule_mask == T_NBR) {
                if (lt == T_INT) {
                    emit(VM_OP_DYN_BINOP, dyn_op, (uint16_t)((lt & 0xF) | ((rt & 0xF) << 4)));
                    lt = T_NBR;
                    continue;
                }
                emit_coerce(rt, T_NBR);
                emit(flt_op, 0, 0);
                lt = T_NBR;
            } else if (rule_mask == T_INT) {
                if (lt == T_NBR) {
                    emit(VM_OP_DYN_BINOP, dyn_op, (uint16_t)((lt & 0xF) | ((rt & 0xF) << 4)));
                    lt = T_INT;
                    continue;
                }
                emit_coerce(rt, T_INT);
                emit(int_op, 0, 0);
                lt = T_INT;
            } else if (lt == T_INT && rt == T_INT) {
                if (dyn_op == VM_DYN_POW) {
                    emit(VM_OP_DYN_BINOP, VM_DYN_POW, (uint16_t)((T_INT) | (T_INT << 4)));
                    lt = VM_T_DYN;
                } else {
                    emit(int_op, 0, 0);
                    lt = T_INT;
                }
            } else if (lt == T_NBR && rt == T_NBR) {
                emit(flt_op, 0, 0);
                lt = (dyn_op >= VM_DYN_EQ) ? T_INT : T_NBR;
            } else {
                if (lt == T_NBR && rt == T_INT) {
                    emit(VM_OP_I2F, 0, 0);
                    emit(flt_op, 0, 0);
                } else {
                    emit(VM_OP_DYN_BINOP, dyn_op, (uint16_t)((lt & 0xF) | ((rt & 0xF) << 4)));
                }
                lt = (dyn_op >= VM_DYN_EQ) ? T_INT : T_NBR;
            }
        } else {
            emit(VM_OP_DYN_BINOP, dyn_op, (uint16_t)((lt & 0xF) | ((rt & 0xF) << 4)));
            lt = (dyn_op >= VM_DYN_EQ || rule_mask == T_INT) ? T_INT :
                 (rule_mask == T_NBR ? T_NBR : VM_T_DYN);
        }
    }
}

static bool compile_expr(char **pp, int min_prec, int *out_type)
{
    (void)min_prec;
    return compile_expr_prec(pp, 100, out_type);
}

// ---------------------------------------------------------------------------
// Pass 2: Statements & Control Flow Compilation
// ---------------------------------------------------------------------------

static bool compile_assignment_stmt(char *cmdline_ptr)
{
    char *p = cmdline_ptr;
    skipspace(p);
    char upper[MAXVARLEN + 1];
    int len = 0, suf = VM_T_DYN;
    if (!parse_var_name_only(&p, upper, &len, &suf)) return false;

    char *after_name = p;
    skipspace(after_name);

    int rec_type = 0;
    bool decl_arr = false;
    int vtype = infer_var_type(cc.cur_rout, upper, suf, &rec_type, &decl_arr);

    // Case 1: TYPE record field assignment (a.x = ... or arr(i).x = ...)
    if (rec_type && (*after_name == '.' || *after_name == '(')) {
        char *rp = after_name;
        int ftype = 0, fmax = 0;
        if (!compiler_record_ptr_chain(&rp, upper, len, suf, &ftype, &fmax, NULL)) return false;
        skipspace(rp);
        if ((uint8_t)*rp != (uint8_t)tokenEQUAL) return false;
        rp++;
        int rt = 0;
        if (!compile_expr(&rp, 0, &rt)) return false;
        skipspace(rp);
        if (*rp && *rp != '\'') return false;
        if (ftype == T_STR) {
            if (rt != T_STR) return false;
            emit(VM_OP_PTR_STORE_S, (uint8_t)fmax, 0);
        } else {
            if (rt == T_STR) return false;
            emit_coerce(rt, ftype);
            emit(ftype == T_INT ? VM_OP_PTR_STORE_I : VM_OP_PTR_STORE_F, 0, 0);
        }
        return true;
    }

    // Whole record copy / record member fallback -> legacy cmd_let
    if (*after_name == '.') return false;

    // Case 2: Scalar variable assignment
    if (*after_name != '(') {
        if ((uint8_t)*after_name != (uint8_t)tokenEQUAL) return false;
        char *rhs = after_name + 1;
        uint8_t ltype = 0;
        int fast_slot = find_fast_local_slot(cc.cur_rout, upper, &ltype);

        uint16_t rhs_start = McpAot.code_len;
        int rt = 0;
        if (!compile_expr(&rhs, 0, &rt)) return false;
        skipspace(rhs);
        if (*rhs && *rhs != '\'') return false;

        if (fast_slot >= 0) {
            if (rt == T_STR) return false;
            emit_coerce(rt, ltype);
            emit(ltype == T_INT ? VM_OP_LSET_I : VM_OP_LSET_F, 0, (uint16_t)fast_slot);
            return true;
        }

        if (rec_type) return false; // Whole record assignment -> McpAssignRecord in cmd_let

        bool is_glob = is_var_global_in_routine(cc.cur_rout, upper);
        uint16_t vid = intern_var_binding(upper, len, vtype, is_glob, false, vtype == T_STR, false);
        if (vtype == T_INT) {
            if (rt == T_STR) return false;
            emit_coerce(rt, T_INT);
            emit(VM_OP_VSET_I, 0, vid);
        } else if (vtype == T_NBR) {
            if (rt == T_STR) return false;
            emit_coerce(rt, T_NBR);
            emit(VM_OP_VSET_F, 0, vid);
        } else if (vtype == T_STR) {
            if (rt != T_STR) return false;
            emit(VM_OP_VSET_S, 0, vid);
        } else {
            emit(VM_OP_VSET_DYN, 0, vid);
        }
        return true;
    }

    // Case 3: Array element assignment arr(i, ...) = expr
    char *starts[MAXDIM], *ends[MAXDIM], *after_paren;
    int nd = 0;
    if (!split_call_args(after_name, starts, ends, &nd, &after_paren) || nd <= 0 || nd > MAXDIM)
        return false;
    skipspace(after_paren);
    if ((uint8_t)*after_paren != (uint8_t)tokenEQUAL) return false;

    for (int i = 0; i < nd; i++) {
        char *ap = starts[i];
        int at = 0;
        if (!compile_expr(&ap, 0, &at) || skip_sp_ptr(ap) != ends[i] || at == T_STR) return false;
        emit_coerce(at, T_INT);
    }
    bool is_glob = is_var_global_in_routine(cc.cur_rout, upper);
    uint16_t vid = intern_var_binding(upper, len, vtype, is_glob, true, vtype == T_STR, false);
    char *rhs = after_paren + 1;
    // Pin the destination array while evaluating RHS (ARRAYS.BAS GrowFromCaller guard)
    if (strchr(rhs, '(') != NULL || McpAot.routines_len > 0) emit(VM_OP_PIN_ARRAY, 0, vid);
    int rt = 0;
    if (!compile_expr(&rhs, 0, &rt)) return false;
    skipspace(rhs);
    if (*rhs && *rhs != '\'') return false;

    if (vtype == T_STR) {
        if (rt != T_STR) return false;
        emit(nd == 1 ? VM_OP_ASET1_S : VM_OP_ASETN, (uint8_t)nd, vid);
    } else if (vtype == T_INT || vtype == T_NBR) {
        if (rt == T_STR) return false;
        emit_coerce(rt, vtype);
        if (nd == 1) emit(vtype == T_INT ? VM_OP_ASET1_I : VM_OP_ASET1_F, 0, vid);
        else if (nd == 2) emit(vtype == T_INT ? VM_OP_ASET2_I : VM_OP_ASET2_F, 0, vid);
        else emit(VM_OP_ASETN, (uint8_t)nd, vid);
    } else {
        emit(VM_OP_ASETN, (uint8_t)nd, vid);
    }
    return true;
}

static bool compile_inc_stmt(char *p)
{
    skipspace(p);
    char upper[MAXVARLEN + 1];
    int len = 0, suf = VM_T_DYN;
    if (!parse_var_name_only(&p, upper, &len, &suf)) return false;
    skipspace(p);
    if (*p == '(' || *p == '.') return false; // Array/record INC falls back cleanly to cmd_inc
    int32_t delta = 1;
    bool const_delta = true;
    if (*p == ',') {
        p++;
        skipspace(p);
        uint16_t save_pc = McpAot.code_len;
        int dt = 0;
        if (!compile_expr(&p, 0, &dt)) return false;
        skipspace(p);
        if (*p && *p != '\'') return false;
        if (McpAot.code_len == save_pc + 1 && McpAot.code[save_pc].op == VM_OP_IPUSH16) {
            delta = McpAot.code[save_pc].s;
            McpAot.code_len = save_pc;
        } else {
            const_delta = false;
            McpAot.code_len = save_pc;
        }
    } else if (*p && *p != '\'') {
        return false;
    }

    uint8_t ltype = 0;
    int fast_slot = find_fast_local_slot(cc.cur_rout, upper, &ltype);
    if (fast_slot >= 0 && ltype == T_INT && const_delta && delta >= -128 && delta <= 127) {
        emit(VM_OP_LINC_I, (uint8_t)(int8_t)delta, (uint16_t)fast_slot);
        return true;
    }
    int rec_type = 0;
    bool decl_arr = false;
    int vtype = infer_var_type(cc.cur_rout, upper, suf, &rec_type, &decl_arr);
    if (!rec_type && !decl_arr && vtype == T_INT && const_delta && delta >= -128 && delta <= 127) {
        bool is_glob = is_var_global_in_routine(cc.cur_rout, upper);
        uint16_t vid = intern_var_binding(upper, len, T_INT, is_glob, false, false, false);
        emit(VM_OP_VINC_I, (uint8_t)(int8_t)delta, vid);
        return true;
    }
    return false;
}

static char *resolve_static_jump_target(char *operand)
{
    skipspace(operand);
    if (isdigit((unsigned char)*operand)) {
        char *ep = operand;
        long ln = strtol(operand, &ep, 10);
        skipspace(ep);
        if (*ep && *ep != '\'') return NULL;
        for (uint16_t i = 0; i < cc.linenum_count; i++) {
            if (cc.linenums[i].line_nbr == (uint16_t)ln)
                return (char *)ProgMemory + cc.linenums[i].stmt_off;
        }
        return NULL;
    }
    if (isnamestart((unsigned char)*operand)) {
        char lname[MAXVARLEN + 1];
        int len = 0;
        char *p = operand;
        while (isnamechar((unsigned char)*p) && len < MAXVARLEN)
            lname[len++] = (char)toupper((unsigned char)*p++);
        lname[len] = 0;
        skipspace(p);
        if (*p && *p != '\'') return NULL;
        for (uint16_t i = 0; i < cc.label_count; i++) {
            if (strcmp(cc.labels[i].name, lname) == 0 &&
                (cc.labels[i].rout_id == cc.cur_rout || cc.labels[i].rout_id == -1))
                return (char *)ProgMemory + cc.labels[i].stmt_off;
        }
    }
    return NULL;
}

static bool compile_single_statement(char *stmt_ptr, char *next_ptr);

static bool compile_inline_pure_stmt(char *stmt_ptr)
{
    skipspace(stmt_ptr);
    if (*stmt_ptr == 0 || *stmt_ptr == '\'') return true;

    uint8_t tok = (uint8_t)*stmt_ptr;
    char *cmdline_ptr = stmt_ptr + 1;
    skipspace(cmdline_ptr);

    if (tok == vm_tok.cmd_let) return compile_assignment_stmt(cmdline_ptr);
    if (tok == vm_tok.cmd_inc) return compile_inc_stmt(cmdline_ptr);
    if (tok == vm_tok.cmd_exitfor) {
        if (cc.for_sp <= 0 || (*cmdline_ptr && *cmdline_ptr != '\'')) return false;
        CForFrame *ff = &cc.for_stk[cc.for_sp - 1];
        if (ff->exit_count >= MAX_C_PATCHES) return false;
        ff->exit_patches[ff->exit_count++] = emit(VM_OP_JMP, 0, 0);
        return true;
    }
    if (tok == vm_tok.cmd_exit || tok == vm_tok.cmd_exitdo) {
        if ((tok == vm_tok.cmd_exitdo && (*cmdline_ptr == 0 || *cmdline_ptr == '\'')) ||
            (tok == vm_tok.cmd_exit && (checkstring(cmdline_ptr, "DO") || *cmdline_ptr == 0 || *cmdline_ptr == '\''))) {
            if (cc.do_sp <= 0) return false;
            CDoFrame *df = &cc.do_stk[cc.do_sp - 1];
            if (df->exit_count >= MAX_C_PATCHES) return false;
            df->exit_patches[df->exit_count++] = emit(VM_OP_JMP, 0, 0);
            return true;
        }
        return false;
    }
    if (tok == vm_tok.cmd_continue) {
        if ((uint8_t)*cmdline_ptr == (uint8_t)tokenFOR) {
            if (cc.for_sp <= 0) return false;
            CForFrame *ff = &cc.for_stk[cc.for_sp - 1];
            if (ff->cont_count >= MAX_C_PATCHES) return false;
            ff->cont_patches[ff->cont_count++] = emit(VM_OP_JMP, 0, 0);
            return true;
        }
        if (checkstring(cmdline_ptr, "DO")) {
            if (cc.do_sp <= 0) return false;
            emit(VM_OP_JMP, 1, cc.do_stk[cc.do_sp - 1].continue_pc);
            return true;
        }
        return false;
    }
    if (tok == vm_tok.cmd_exitsub || tok == vm_tok.cmd_exitfun) {
        if (cc.cur_rout < 0 || (*cmdline_ptr && *cmdline_ptr != '\'')) return false;
        emit(VM_OP_RET_SUB, 0, (uint16_t)cc.cur_rout);
        return true;
    }
    if (tok == vm_tok.cmd_goto) {
        char *target = resolve_static_jump_target(cmdline_ptr);
        if (!target) return false;
        uint16_t jpc = emit(VM_OP_JMP, 0, 0);
        add_jump_fixup(jpc, target);
        return true;
    }
    if (isnamestart((unsigned char)*stmt_ptr)) {
        char *p = stmt_ptr;
        int sub_id = find_routine_by_name(p, 0);
        int dummy_t = 0;
        if (sub_id >= 0 && compile_user_call(sub_id, &p, true, &dummy_t)) {
            skipspace(p);
            if (*p == 0 || *p == '\'') return true;
        }
    }
    return false;
}

static bool compile_if_stmt(char *stmt_ptr, char *cmdline_ptr, char *next_ptr)
{
    // Locate THEN or GOTO token cleanly at paren depth 0
    char *p = cmdline_ptr;
    char *then_tok = NULL, *else_tok = NULL;
    int pd = 0;
    while (*p) {
        if (*p == '"') { p++; while (*p && *p != '"') p++; if (*p == '"') p++; continue; }
        if (*p == '(' || (tokentype((unsigned char)*p) & T_FUN)) pd++;
        else if (*p == ')') { if (pd > 0) pd--; }
        else if (pd == 0) {
            if (!then_tok && ((uint8_t)*p == (uint8_t)tokenTHEN || (uint8_t)*p == (uint8_t)tokenGOTO)) {
                then_tok = p;
                break;
            }
        }
        p++;
    }
    if (!then_tok) return false;

    char *cond_end = then_tok;
    char *cond_p = cmdline_ptr;
    int ct = 0;
    uint16_t save_pc = McpAot.code_len;
    if (!compile_expr(&cond_p, 0, &ct) || skip_sp_ptr(cond_p) != cond_end || ct == T_STR) {
        McpAot.code_len = save_pc;
        return false;
    }

    char *after_then = then_tok + 1;
    skipspace(after_then);
    uint8_t jz_op = (ct == T_INT) ? VM_OP_JZ_I : (ct == T_NBR ? VM_OP_JZ_F : VM_OP_JZ_DYN);

    // Multi-line IF: nothing follows THEN on this element
    if (*after_then == 0 || *after_then == '\'') {
        if ((uint8_t)*then_tok != (uint8_t)tokenTHEN || cc.if_sp >= MAX_MULTILINE_IF) {
            McpAot.code_len = save_pc;
            return false;
        }
        uint16_t false_pc = emit(jz_op, 0, 0);
        CIfFrame *f = &cc.if_stk[cc.if_sp++];
        f->false_patch = false_pc;
        f->end_count = 0;
        return true;
    }

    // Check if there is an ELSE on the SAME element (not inside nested IF!).
    // Remember command tokens at the start of a THEN/ELSE clause share numeric byte
    // values with tokentbl[], so track expect_cmd before calling tokentype().
    p = after_then;
    pd = 0;
    int if_nest = 0;
    bool expect_cmd = true;
    while (*p) {
        if (*p == '\'') break;
        if (*p == '"') {
            p++;
            while (*p && *p != '"') p++;
            if (*p == '"') p++;
            expect_cmd = false;
            continue;
        }
        if (expect_cmd) {
            if (*p == ' ') { p++; continue; }
            if (pd == 0 && (uint8_t)*p == (uint8_t)cmdIF) if_nest++;
            expect_cmd = false;
            p++;
            continue;
        }
        if (*p == '(' || (tokentype((unsigned char)*p) & T_FUN)) pd++;
        else if (*p == ')') { if (pd > 0) pd--; }
        else if (pd == 0) {
            if ((uint8_t)*p == (uint8_t)tokenTHEN) {
                expect_cmd = true;
            } else if ((uint8_t)*p == (uint8_t)tokenELSE) {
                if (if_nest == 0) { else_tok = p; break; }
                if_nest--;
                expect_cmd = true;
            }
        }
        p++;
    }

    // IF cond GOTO/THEN linenum (with no ELSE)
    if (!else_tok && ((uint8_t)*then_tok == (uint8_t)tokenGOTO || isdigit((unsigned char)*after_then))) {
        char *target = resolve_static_jump_target(after_then);
        if (!target) { McpAot.code_len = save_pc; return false; }
        uint16_t jz = emit(jz_op, 0, 0);
        uint16_t jtarget = emit(VM_OP_JMP, 0, 0);
        add_jump_fixup(jtarget, target);
        // Remember if line had ':' statements after false, skip rest of line on false!
        char *eol = next_ptr;
        if (*eol == 0 && eol[1] != T_NEWLINE && eol[1] != 0) {
            char *line_end = cmdline_ptr;
            skipline(line_end);
            add_jump_fixup(jz, next_exec_stmt_on_or_after(line_end));
        } else {
            patch_jmp(jz, McpAot.code_len);
        }
        return true;
    }

    // Nested single-line IF inside THEN/ELSE or full single-line IF THEN cmd [ELSE cmd]
    // To keep nested single-line edge cases 100% exact, fallback if THEN or ELSE contains another IF
    if ((uint8_t)*after_then == (uint8_t)cmdIF || (else_tok && (uint8_t)*(else_tok + 1) == (uint8_t)cmdIF)) {
        McpAot.code_len = save_pc;
        return false;
    }

    uint16_t jz = emit(jz_op, 0, 0);
    // Compile THEN statement cleanly (up to ELSE or end of element)
    if (else_tok) {
        size_t then_len = (size_t)(else_tok - after_then);
        if (then_len == 0 || then_len >= STRINGSIZE) {
            McpAot.code_len = save_pc;
            return false;
        }
        char then_buf[STRINGSIZE];
        memcpy(then_buf, after_then, then_len);
        then_buf[then_len] = 0;
        char *after_else = else_tok + 1;
        skipspace(after_else);
        if (!compile_inline_pure_stmt(then_buf)) {
            McpAot.code_len = save_pc;
            return false;
        }
        uint16_t jmp_end = emit(VM_OP_JMP, 0, 0);
        patch_jmp(jz, McpAot.code_len);
        if (!compile_inline_pure_stmt(after_else)) {
            McpAot.code_len = save_pc;
            return false;
        }
        patch_jmp(jmp_end, McpAot.code_len);
        return true;
    } else {
        if (!compile_single_statement(after_then, next_ptr)) {
            McpAot.code_len = save_pc;
            return false;
        }
        // If there are ':' statements after this element on the same physical line, false skips to next line!
        char *after_elem = after_then;
        skipelement(after_elem);
        if (after_elem[0] == 0 && after_elem[1] != T_NEWLINE && after_elem[1] != 0) {
            char *line_end = after_elem;
            skipline(line_end);
            add_jump_fixup(jz, next_exec_stmt_on_or_after(line_end));
        } else {
            patch_jmp(jz, McpAot.code_len);
        }
        return true;
    }
}

static bool compile_for_stmt(char *cmdline_ptr)
{
    if (cc.for_sp >= MAXFORLOOPS) return false;
    char *p = cmdline_ptr;
    skipspace(p);
    // Find TO token at depth 0
    char *to_tok = NULL, *step_tok = NULL;
    int pd = 0;
    while (*p) {
        if (*p == '"') { p++; while (*p && *p != '"') p++; if (*p == '"') p++; continue; }
        if (*p == '(' || (tokentype((unsigned char)*p) & T_FUN)) pd++;
        else if (*p == ')') { if (pd > 0) pd--; }
        else if (pd == 0) {
            if (!to_tok && (uint8_t)*p == (uint8_t)tokenTO) to_tok = p;
            else if (to_tok && !step_tok && (uint8_t)*p == (uint8_t)tokenSTEP) { step_tok = p; break; }
        }
        p++;
    }
    if (!to_tok) return false;

    // Parse variable = start
    p = cmdline_ptr;
    char upper[MAXVARLEN + 1];
    int len = 0, suf = VM_T_DYN;
    if (!parse_var_name_only(&p, upper, &len, &suf)) return false;
    skipspace(p);
    if (*p == '(' || *p == '.') return false; // Array/record FOR fallback -> cmd_for
    if ((uint8_t)*p != (uint8_t)tokenEQUAL) return false;
    p++;

    uint8_t ltype = 0;
    int fast_slot = find_fast_local_slot(cc.cur_rout, upper, &ltype);
    int vtype = (fast_slot >= 0) ? ltype : infer_var_type(cc.cur_rout, upper, suf, NULL, NULL);
    if (vtype != T_INT && vtype != T_NBR) return false;

    uint16_t save_pc = McpAot.code_len;
    int st = 0, lt = 0, spt = 0;
    if (!compile_expr(&p, 0, &st) || skip_sp_ptr(p) != to_tok || st == T_STR) {
        McpAot.code_len = save_pc;
        return false;
    }
    emit_coerce(st, vtype);

    p = to_tok + 1;
    char *limit_end = step_tok ? step_tok : (to_tok + strlen(to_tok));
    if (!compile_expr(&p, 0, &lt) || skip_sp_ptr(p) != limit_end || lt == T_STR) {
        McpAot.code_len = save_pc;
        return false;
    }
    emit_coerce(lt, vtype);

    bool has_step = false, step_is_one = true;
    if (step_tok) {
        p = step_tok + 1;
        uint16_t sp_pc = McpAot.code_len;
        if (!compile_expr(&p, 0, &spt) || (*p && *p != '\'') || spt == T_STR) {
            McpAot.code_len = save_pc;
            return false;
        }
        emit_coerce(spt, vtype);
        has_step = true;
        step_is_one = (vtype == T_INT && McpAot.code_len == sp_pc + 1 &&
                       McpAot.code[sp_pc].op == VM_OP_IPUSH16 && McpAot.code[sp_pc].s == 1);
    }

    if (McpAot.for_descs_len >= MCP_VM_MAX_FOR_DESCS) { cc.failed = true; return false; }
    uint16_t did = McpAot.for_descs_len++;
    McpVmForDesc *fd = &McpAot.for_descs[did];
    memset(fd, 0, sizeof(*fd));
    if (fast_slot >= 0) {
        fd->var_id = (uint16_t)fast_slot;
        fd->is_fast_local = 1;
    } else {
        bool is_glob = is_var_global_in_routine(cc.cur_rout, upper);
        fd->var_id = intern_var_binding(upper, len, vtype, is_glob, false, false, false);
        fd->is_fast_local = 0;
    }
    fd->is_float = (vtype == T_NBR) ? 1 : 0;
    fd->has_step = has_step ? 1 : 0;
    fd->step_is_one = step_is_one ? 1 : 0;

    uint16_t init_pc = emit(VM_OP_FOR_INIT, 0, did);
    fd->back_pc = McpAot.code_len;

    CForFrame *ff = &cc.for_stk[cc.for_sp++];
    ff->desc_id = did;
    ff->body_pc = fd->back_pc;
    ff->next_pc = 0;
    ff->init_pc = init_pc;
    ff->exit_count = 0;
    ff->cont_count = 0;
    ff->var_len = (uint8_t)len;
    strcpy(ff->var_upper, upper);
    return true;
}

static bool compile_next_stmt(char *cmdline_ptr)
{
    char *p = cmdline_ptr;
    skipspace(p);
    if (!*p || *p == '\'') {
        if (cc.for_sp <= 0) return false;
        CForFrame *ff = &cc.for_stk[--cc.for_sp];
        McpVmForDesc *fd = &McpAot.for_descs[ff->desc_id];
        ff->next_pc = McpAot.code_len;
        emit(VM_OP_FOR_NEXT, 1, ff->desc_id);
        fd->next_pc = ff->next_pc;
        fd->skip_pc = McpAot.code_len;
        for (uint8_t i = 0; i < ff->cont_count; i++) patch_jmp(ff->cont_patches[i], ff->next_pc);
        for (uint8_t i = 0; i < ff->exit_count; i++) patch_jmp(ff->exit_patches[i], fd->skip_pc);
        return true;
    }

    // Handle NEXT v1, v2, ... matching stacked FOR frames in reverse order!
    while (*p && *p != '\'') {
        char upper[MAXVARLEN + 1];
        int len = 0, suf = 0;
        if (!parse_var_name_only(&p, upper, &len, &suf)) return false;
        if (cc.for_sp <= 0 || strcmp(cc.for_stk[cc.for_sp - 1].var_upper, upper) != 0)
            return false;
        CForFrame *ff = &cc.for_stk[--cc.for_sp];
        McpVmForDesc *fd = &McpAot.for_descs[ff->desc_id];
        ff->next_pc = McpAot.code_len;
        emit(VM_OP_FOR_NEXT, 1, ff->desc_id);
        fd->next_pc = ff->next_pc;
        fd->skip_pc = McpAot.code_len;
        for (uint8_t i = 0; i < ff->cont_count; i++) patch_jmp(ff->cont_patches[i], ff->next_pc);
        for (uint8_t i = 0; i < ff->exit_count; i++) patch_jmp(ff->exit_patches[i], fd->skip_pc);
        skipspace(p);
        if (*p == ',') p++;
        skipspace(p);
    }
    return true;
}

static bool is_select_relop(uint8_t tok)
{
    return tok == vm_tok.op_eq || tok == vm_tok.op_ne ||
           tok == vm_tok.op_lt || tok == vm_tok.op_le || tok == vm_tok.op_le2 ||
           tok == vm_tok.op_gt || tok == vm_tok.op_ge || tok == vm_tok.op_ge2;
}

static void emit_select_cmp(uint8_t sel_type, int rhs_type, uint8_t rel_op)
{
    uint8_t iop, fop, dop;
    if (rel_op == vm_tok.op_eq) { iop = VM_OP_IEQ; fop = VM_OP_FEQ; dop = VM_DYN_EQ; }
    else if (rel_op == vm_tok.op_ne) { iop = VM_OP_INE; fop = VM_OP_FNE; dop = VM_DYN_NE; }
    else if (rel_op == vm_tok.op_lt) { iop = VM_OP_ILT; fop = VM_OP_FLT; dop = VM_DYN_LT; }
    else if (rel_op == vm_tok.op_le || rel_op == vm_tok.op_le2) { iop = VM_OP_ILE; fop = VM_OP_FLE; dop = VM_DYN_LE; }
    else if (rel_op == vm_tok.op_gt) { iop = VM_OP_IGT; fop = VM_OP_FGT; dop = VM_DYN_GT; }
    else { iop = VM_OP_IGE; fop = VM_OP_FGE; dop = VM_DYN_GE; }

    if (sel_type == T_INT && rhs_type == T_INT) {
        emit(iop, 0, 0);
    } else if (sel_type == T_NBR && rhs_type == T_NBR) {
        emit(fop, 0, 0);
    } else if (sel_type == T_NBR && rhs_type == T_INT) {
        emit(VM_OP_I2F, 0, 0);
        emit(fop, 0, 0);
    } else {
        emit(VM_OP_DYN_BINOP, dop, 0);
    }
}

static void patch_jmp_chain(uint16_t head, uint16_t target)
{
    while (head != UINT16_MAX) {
        uint16_t next = McpAot.code[head].u;
        McpAot.code[head].u = target;
        head = next;
    }
}

static bool compile_single_statement(char *stmt_ptr, char *next_ptr)
{
    skipspace(stmt_ptr);
    if (*stmt_ptr == 0 || *stmt_ptr == '\'') return true;

    uint8_t tok = (uint8_t)*stmt_ptr;
    char *cmdline_ptr = stmt_ptr + 1;
    skipspace(cmdline_ptr);

    // 1. LET / Assignment
    if (tok == vm_tok.cmd_let) {
        uint16_t save_pc = McpAot.code_len;
        if (compile_assignment_stmt(cmdline_ptr)) return true;
        McpAot.code_len = save_pc;
        goto fallback_legacy;
    }

    // 2. INC
    if (tok == vm_tok.cmd_inc) {
        uint16_t save_pc = McpAot.code_len;
        if (compile_inc_stmt(cmdline_ptr)) return true;
        McpAot.code_len = save_pc;
        goto fallback_legacy;
    }

    // 3. IF / ELSEIF / ELSE / ENDIF
    if (tok == (uint8_t)cmdIF) {
        uint16_t save_pc = McpAot.code_len;
        if (compile_if_stmt(stmt_ptr, cmdline_ptr, next_ptr)) return true;
        McpAot.code_len = save_pc;
        goto fallback_legacy;
    }
    if (tok == (uint8_t)cmdELSEIF || tok == (uint8_t)cmdELSE_IF) {
        if (cc.if_sp <= 0) goto fallback_legacy;
        CIfFrame *f = &cc.if_stk[cc.if_sp - 1];
        if (f->end_count < MAX_C_PATCHES)
            f->end_patches[f->end_count++] = emit(VM_OP_JMP, 0, 0);
        patch_jmp(f->false_patch, McpAot.code_len);
        // Find THEN
        char *p = cmdline_ptr;
        while (*p && (uint8_t)*p != (uint8_t)tokenTHEN) p++;
        if (!*p) goto fallback_legacy;
        char *cp = cmdline_ptr;
        int ct = 0;
        if (!compile_expr(&cp, 0, &ct) || skip_sp_ptr(cp) != p || ct == T_STR)
            goto fallback_legacy;
        f->false_patch = emit(ct == T_INT ? VM_OP_JZ_I : (ct == T_NBR ? VM_OP_JZ_F : VM_OP_JZ_DYN), 0, 0);
        return true;
    }
    if (tok == (uint8_t)cmdELSE) {
        if (cc.if_sp <= 0) goto fallback_legacy;
        CIfFrame *f = &cc.if_stk[cc.if_sp - 1];
        if (f->end_count < MAX_C_PATCHES)
            f->end_patches[f->end_count++] = emit(VM_OP_JMP, 0, 0);
        patch_jmp(f->false_patch, McpAot.code_len);
        f->false_patch = UINT16_MAX;
        return true;
    }
    if (tok == (uint8_t)cmdENDIF || tok == (uint8_t)cmdEND_IF) {
        if (cc.if_sp <= 0) return true;
        CIfFrame *f = &cc.if_stk[--cc.if_sp];
        if (f->false_patch != UINT16_MAX) patch_jmp(f->false_patch, McpAot.code_len);
        for (uint8_t i = 0; i < f->end_count; i++) patch_jmp(f->end_patches[i], McpAot.code_len);
        return true;
    }

    // 4. FOR / NEXT / EXIT FOR / CONTINUE FOR
    if (tok == vm_tok.cmd_for) {
        uint16_t save_pc = McpAot.code_len;
        if (compile_for_stmt(cmdline_ptr)) return true;
        McpAot.code_len = save_pc;
        goto fallback_legacy;
    }
    if (tok == vm_tok.cmd_next) {
        uint16_t save_pc = McpAot.code_len;
        if (compile_next_stmt(cmdline_ptr)) return true;
        McpAot.code_len = save_pc;
        goto fallback_legacy;
    }
    if (tok == vm_tok.cmd_exitfor) {
        if (cc.for_sp <= 0) goto fallback_legacy;
        CForFrame *ff = &cc.for_stk[cc.for_sp - 1];
        if (ff->exit_count >= MAX_C_PATCHES) goto fallback_legacy;
        ff->exit_patches[ff->exit_count++] = emit(VM_OP_FOR_EXIT, 0, 0);
        return true;
    }

    // 5. DO / LOOP / WHILE / WEND / EXIT DO / CONTINUE DO
    if (tok == vm_tok.cmd_do || tok == vm_tok.cmd_while) {
        if (cc.do_sp >= MAXDOLOOPS) goto fallback_legacy;
        CDoFrame *df = &cc.do_stk[cc.do_sp++];
        memset(df, 0, sizeof(*df));
        df->is_while = (tok == vm_tok.cmd_while) ? 1 : 0;
        df->loop_start_pc = McpAot.code_len;
        df->continue_pc = df->loop_start_pc;
        df->top_jz_pc = UINT16_MAX;
        if (tok == vm_tok.cmd_while || (uint8_t)*cmdline_ptr == (uint8_t)tokenWHILE ||
            (uint8_t)*cmdline_ptr == (uint8_t)tokenUNTIL) {
            bool is_until = ((uint8_t)*cmdline_ptr == (uint8_t)tokenUNTIL);
            char *cp = (tok == vm_tok.cmd_while) ? cmdline_ptr : (cmdline_ptr + 1);
            int ct = 0;
            uint16_t save_pc = McpAot.code_len;
            if (!compile_expr(&cp, 0, &ct) || (*cp && *cp != '\'') || ct == T_STR) {
                McpAot.code_len = save_pc;
                cc.do_sp--;
                goto fallback_legacy;
            }
            df->has_top_cond = 1;
            uint8_t jop = is_until ? (ct == T_INT ? VM_OP_JNZ_I : (ct == T_NBR ? VM_OP_JNZ_F : VM_OP_JNZ_DYN))
                                   : (ct == T_INT ? VM_OP_JZ_I : (ct == T_NBR ? VM_OP_JZ_F : VM_OP_JZ_DYN));
            df->top_jz_pc = emit(jop, 0, 0);
        }
        return true;
    }
    if (tok == vm_tok.cmd_loop || tok == vm_tok.cmd_wend) {
        if (cc.do_sp <= 0) goto fallback_legacy;
        CDoFrame *df = &cc.do_stk[--cc.do_sp];
        if ((tok == vm_tok.cmd_wend && !df->is_while) || (tok == vm_tok.cmd_loop && df->is_while))
            goto fallback_legacy;
        if (df->has_top_cond) {
            emit(VM_OP_JMP, 1, df->loop_start_pc);
            if (df->top_jz_pc != UINT16_MAX) patch_jmp(df->top_jz_pc, McpAot.code_len);
        } else if ((uint8_t)*cmdline_ptr == (uint8_t)tokenWHILE || (uint8_t)*cmdline_ptr == (uint8_t)tokenUNTIL) {
            bool is_until = ((uint8_t)*cmdline_ptr == (uint8_t)tokenUNTIL);
            char *cp = cmdline_ptr + 1;
            int ct = 0;
            if (!compile_expr(&cp, 0, &ct) || (*cp && *cp != '\'') || ct == T_STR) goto fallback_legacy;
            uint8_t jop = is_until ? (ct == T_INT ? VM_OP_JZ_I : (ct == T_NBR ? VM_OP_JZ_F : VM_OP_JZ_DYN))
                                   : (ct == T_INT ? VM_OP_JNZ_I : (ct == T_NBR ? VM_OP_JNZ_F : VM_OP_JNZ_DYN));
            emit(jop, 1, df->loop_start_pc);
        } else {
            emit(VM_OP_JMP, 1, df->loop_start_pc);
        }
        for (uint8_t i = 0; i < df->exit_count; i++) patch_jmp(df->exit_patches[i], McpAot.code_len);
        return true;
    }
    if (tok == vm_tok.cmd_exit || tok == vm_tok.cmd_exitdo) {
        // EXIT / EXIT DO
        if ((tok == vm_tok.cmd_exitdo && (*cmdline_ptr == 0 || *cmdline_ptr == '\'')) ||
            (tok == vm_tok.cmd_exit && (checkstring(cmdline_ptr, "DO") || *cmdline_ptr == 0 || *cmdline_ptr == '\''))) {
            if (cc.do_sp <= 0) goto fallback_legacy;
            CDoFrame *df = &cc.do_stk[cc.do_sp - 1];
            if (df->exit_count >= MAX_C_PATCHES) goto fallback_legacy;
            df->exit_patches[df->exit_count++] = emit(VM_OP_JMP, 0, 0);
            return true;
        }
        goto fallback_legacy;
    }
    if (tok == vm_tok.cmd_continue) {
        if ((uint8_t)*cmdline_ptr == (uint8_t)tokenFOR) {
            if (cc.for_sp <= 0) goto fallback_legacy;
            CForFrame *ff = &cc.for_stk[cc.for_sp - 1];
            if (ff->cont_count >= MAX_C_PATCHES) goto fallback_legacy;
            ff->cont_patches[ff->cont_count++] = emit(VM_OP_JMP, 0, 0);
            return true;
        }
        if (checkstring(cmdline_ptr, "DO")) {
            if (cc.do_sp <= 0) goto fallback_legacy;
            emit(VM_OP_JMP, 1, cc.do_stk[cc.do_sp - 1].continue_pc);
            return true;
        }
        goto fallback_legacy;
    }

    // 5b. SELECT CASE / CASE / CASE ELSE / END SELECT
    if (tok == (uint8_t)cmdSELECT_CASE) {
        if (cc.sel_sp >= 16) goto fallback_legacy;
        CSelectFrame *sf = &cc.sel_stk[cc.sel_sp++];
        sf->end_patch_head = UINT16_MAX;
        sf->prev_fail_patch = UINT16_MAX;
        sf->type = VM_T_DYN;
        sf->is_legacy = false;
        sf->has_prev_body = false;
        sf->seen_else = false;

        uint16_t save_pc = McpAot.code_len;
        char *ep = cmdline_ptr;
        int st = 0;
        if (!compile_expr(&ep, 0, &st) || st == T_STR) {
            McpAot.code_len = save_pc;
            sf->is_legacy = true;
            goto fallback_legacy;
        }
        skipspace(ep);
        if (*ep && *ep != '\'') {
            McpAot.code_len = save_pc;
            sf->is_legacy = true;
            goto fallback_legacy;
        }
        sf->type = (uint8_t)st;
        return true;
    }
    if (tok == (uint8_t)cmdCASE) {
        if (cc.sel_sp <= 0 || cc.sel_stk[cc.sel_sp - 1].is_legacy) goto fallback_legacy;
        CSelectFrame *sf = &cc.sel_stk[cc.sel_sp - 1];
        if (sf->has_prev_body) {
            uint16_t ej = emit(VM_OP_JMP, 0, sf->end_patch_head);
            sf->end_patch_head = ej;
        }
        if (sf->prev_fail_patch != UINT16_MAX) {
            patch_jmp(sf->prev_fail_patch, McpAot.code_len);
            sf->prev_fail_patch = UINT16_MAX;
        }
        uint16_t match_head = UINT16_MAX;
        char *p = cmdline_ptr;
        bool ok = false;
        while (*p && *p != '\'') {
            skipspace(p);
            if (!*p || *p == '\'') break;
            char *after_is = checkstring(p, "IS");
            if (after_is || is_select_relop((uint8_t)*p)) {
                if (after_is) { p = after_is; skipspace(p); }
                if (!is_select_relop((uint8_t)*p)) { cc.failed = true; return false; }
                uint8_t rel_op = (uint8_t)*p++;
                skipspace(p);
                emit(VM_OP_DUP, 0, 0);
                int rt = 0;
                if (!compile_expr(&p, 0, &rt) || rt == T_STR) { cc.failed = true; return false; }
                emit_select_cmp(sf->type, rt, rel_op);
                uint16_t j = emit(VM_OP_JNZ_I, 0, match_head);
                match_head = j;
                ok = true;
            } else {
                emit(VM_OP_DUP, 0, 0);
                int t1 = 0;
                if (!compile_expr(&p, 0, &t1) || t1 == T_STR) { cc.failed = true; return false; }
                skipspace(p);
                if ((uint8_t)*p == (uint8_t)tokenTO) {
                    p++;
                    skipspace(p);
                    emit_select_cmp(sf->type, t1, vm_tok.op_ge);
                    uint16_t jz_skip = emit(VM_OP_JZ_I, 0, 0);
                    emit(VM_OP_DUP, 0, 0);
                    int t2 = 0;
                    if (!compile_expr(&p, 0, &t2) || t2 == T_STR) { cc.failed = true; return false; }
                    emit_select_cmp(sf->type, t2, vm_tok.op_le);
                    uint16_t j = emit(VM_OP_JNZ_I, 0, match_head);
                    match_head = j;
                    patch_jmp(jz_skip, McpAot.code_len);
                } else {
                    emit_select_cmp(sf->type, t1, vm_tok.op_eq);
                    uint16_t j = emit(VM_OP_JNZ_I, 0, match_head);
                    match_head = j;
                }
                ok = true;
            }
            skipspace(p);
            if (*p == ',') { p++; continue; }
            break;
        }
        if (!ok) { cc.failed = true; return false; }
        sf->prev_fail_patch = emit(VM_OP_JMP, 0, 0);
        uint16_t body_pop_pc = McpAot.code_len;
        patch_jmp_chain(match_head, body_pop_pc);
        emit(VM_OP_POP, 0, 0);
        sf->has_prev_body = true;
        return true;
    }
    if (tok == (uint8_t)cmdCASE_ELSE) {
        if (cc.sel_sp <= 0 || cc.sel_stk[cc.sel_sp - 1].is_legacy) goto fallback_legacy;
        CSelectFrame *sf = &cc.sel_stk[cc.sel_sp - 1];
        if (sf->has_prev_body) {
            uint16_t ej = emit(VM_OP_JMP, 0, sf->end_patch_head);
            sf->end_patch_head = ej;
        }
        if (sf->prev_fail_patch != UINT16_MAX) {
            patch_jmp(sf->prev_fail_patch, McpAot.code_len);
            sf->prev_fail_patch = UINT16_MAX;
        }
        emit(VM_OP_POP, 0, 0);
        sf->seen_else = true;
        sf->has_prev_body = true;
        return true;
    }
    if (tok == (uint8_t)cmdEND_SELECT) {
        if (cc.sel_sp <= 0) goto fallback_legacy;
        CSelectFrame *sf = &cc.sel_stk[--cc.sel_sp];
        if (sf->is_legacy) goto fallback_legacy;
        if (!sf->seen_else) {
            uint16_t skip_pop = UINT16_MAX;
            if (sf->has_prev_body) skip_pop = emit(VM_OP_JMP, 0, 0);
            if (sf->prev_fail_patch != UINT16_MAX) patch_jmp(sf->prev_fail_patch, McpAot.code_len);
            emit(VM_OP_POP, 0, 0);
            if (skip_pop != UINT16_MAX) patch_jmp(skip_pop, McpAot.code_len);
        }
        patch_jmp_chain(sf->end_patch_head, McpAot.code_len);
        return true;
    }

    // 6. GOTO / GOSUB / RETURN / IRETURN / END / STOP / END SUB / EXIT SUB / END FUN / EXIT FUN
    if (tok == vm_tok.cmd_goto || tok == vm_tok.cmd_gosub) {
        char *target = resolve_static_jump_target(cmdline_ptr);
        if (target) {
            uint16_t jpc = emit(tok == vm_tok.cmd_goto ? VM_OP_JMP : VM_OP_GOSUB, 0, 0);
            add_jump_fixup(jpc, target);
            return true;
        }
        goto fallback_legacy;
    }
    if (tok == vm_tok.cmd_return) {
        if (cc.cur_rout >= 0 && !McpAot.routines[cc.cur_rout].is_fun && (*cmdline_ptr == 0 || *cmdline_ptr == '\'')) {
            emit(VM_OP_RET_SUB, 0, (uint16_t)cc.cur_rout);
        } else {
            emit(VM_OP_RETURN, 0, 0);
        }
        return true;
    }
    if (tok == vm_tok.cmd_endsub || tok == vm_tok.cmd_exitsub ||
        tok == vm_tok.cmd_endfun || tok == vm_tok.cmd_exitfun) {
        if (cc.cur_rout >= 0) {
            emit(VM_OP_RET_SUB, 0, (uint16_t)cc.cur_rout);
            return true;
        }
        goto fallback_legacy;
    }
    if (tok == (uint8_t)cmdIRET) {
        emit(VM_OP_IRETURN, 0, 0);
        return true;
    }
    if (tok == vm_tok.cmd_end) {
        if (*cmdline_ptr == 0 || *cmdline_ptr == '\'') {
            emit(VM_OP_HALT, 0, 0);
            return true;
        }
        goto fallback_legacy;
    }

    // 7. LOCAL initialization inside Tier-A routine
    if (tok == vm_tok.cmd_local && cc.cur_rout >= 0 && McpAot.routines[cc.cur_rout].tier_fast) {
        char *p = cmdline_ptr;
        if (*p == tokenAS) p++;
        skipspace(p);
        int dummy = 0;
        char *after = vm_check_type_spec(p, &dummy);
        if (dummy & T_IMPLIED) p = after;
        while (*p && *p != '\'') {
            skipspace(p);
            char lname[MAXVARLEN + 1];
            int llen = 0, lsuf = 0;
            if (!parse_var_name_only(&p, lname, &llen, &lsuf)) break;
            uint8_t ltype = 0;
            int fast_slot = find_fast_local_slot(cc.cur_rout, lname, &ltype);
            if (fast_slot < 0) goto fallback_legacy;
            skipspace(p);
            if (*p == tokenAS) {
                p++;
                skipspace(p);
                p = vm_check_type_spec(p, &dummy);
                skipspace(p);
            }
            if ((uint8_t)*p == (uint8_t)tokenEQUAL) {
                p++;
                int rt = 0;
                if (!compile_expr(&p, 0, &rt) || rt == T_STR) goto fallback_legacy;
                emit_coerce(rt, ltype);
                emit(ltype == T_INT ? VM_OP_LSET_I : VM_OP_LSET_F, 0, (uint16_t)fast_slot);
            } else {
                emit_push_i32(0);
                if (ltype == T_NBR) emit(VM_OP_I2F, 0, 0);
                emit(ltype == T_INT ? VM_OP_LSET_I : VM_OP_LSET_F, 0, (uint16_t)fast_slot);
            }
            skipspace(p);
            if (*p == ',') { p++; continue; }
            break;
        }
        return true;
    }

    // 8. User SUB call
    if (isnamestart((unsigned char)*stmt_ptr)) {
        char sname[MAXVARLEN + 1];
        int slen = 0, ssuf = 0;
        char *p = stmt_ptr;
        if (parse_var_name_only(&p, sname, &slen, &ssuf)) {
            int sub_id = find_routine_by_name(sname, 0);
            if (sub_id >= 0) {
                uint16_t save_pc = McpAot.code_len;
                int dummy_t = 0;
                if (compile_user_call(sub_id, &p, true, &dummy_t)) return true;
                McpAot.code_len = save_pc;
                uint16_t lid = add_legacy_stmt(stmt_ptr, cmdline_ptr, next_ptr, 0, (uint16_t)sub_id);
                emit(VM_OP_LEGACY_CMD, 1, lid);
                return true;
            }
        }
    }

fallback_legacy:;
    {
        uint16_t lid = add_legacy_stmt(stmt_ptr, cmdline_ptr, next_ptr,
                                       (tok >= C_BASETOKEN) ? tok : 0, UINT16_MAX);
        emit(VM_OP_LEGACY_CMD, 0, lid);
        return true;
    }
}

static void record_span(char *stmt_ptr, uint16_t pc_start, uint16_t pc_end, uint16_t line_idx, int16_t rout_id)
{
    if (McpAot.spans_len >= MCP_VM_MAX_SPANS) { cc.failed = true; return; }
    McpVmSpan *sp = &McpAot.spans[McpAot.spans_len++];
    sp->stmt_off = prog_off(stmt_ptr);
    sp->pc_start = pc_start;
    sp->pc_end = pc_end;
    sp->line_idx = line_idx;
    sp->rout_id = (rout_id < 0) ? UINT16_MAX : (uint16_t)rout_id;
}

static void pass2_compile_range(char *start, bool top_level, int16_t rout_id)
{
    char *p = start;
    uint32_t start_off = prog_off(start);
    uint16_t line_idx = 0;
    if (McpAot.lines_len > 0) {
        uint16_t lo = 0, hi = McpAot.lines_len;
        while (lo < hi) {
            uint16_t mid = (uint16_t)(lo + (hi - lo) / 2);
            if (McpAot.lines[mid] <= start_off) { line_idx = mid; lo = mid + 1; }
            else hi = mid;
        }
    }
    cc.cur_rout = rout_id;
    cc.if_sp = cc.for_sp = cc.do_sp = cc.sel_sp = 0;

    while (1) {
        if ((p[0] == 0 && p[1] == 0) || (p[0] == (char)0xff && p[1] == (char)0xff)) break;
        if (*p == 0) p++;
        if (*p == T_NEWLINE) {
            uint32_t loff = prog_off(p);
            for (uint16_t l = line_idx; l < McpAot.lines_len; l++) {
                if (McpAot.lines[l] == loff) { line_idx = l; break; }
            }
            p++;
            if (*p == T_LINENBR) p += 3;
            skipspace(p);
            if (*p == T_LABEL) { p += (unsigned char)p[1] + 2; skipspace(p); }
        } else {
            skipspace(p);
        }

        if (*p == 0 || *p == '\'') { skipelement(p); continue; }
        uint8_t tok = (uint8_t)*p;
        if (tok == vm_tok.cmd_rem || tok == vm_tok.cmd_data) { skipline(p); continue; }
        if (tok == vm_tok.cmd_type) {
            char *end = McpRecordDefinitionEnd(p + 1);
            if (end) { p = end; skipelement(p); continue; }
        }

        if (top_level && (tok == (uint8_t)cmdSUB || tok == (uint8_t)cmdFUN)) {
            uint8_t end_tok = (tok == (uint8_t)cmdFUN) ? vm_tok.cmd_endfun : vm_tok.cmd_endsub;
            while (*p) {
                p = GetNextCommand(p, NULL, "No matching END declaration");
                if ((uint8_t)*p == end_tok) { skipelement(p); break; }
            }
            continue;
        }
        if (!top_level && ((tok == vm_tok.cmd_endsub && !McpAot.routines[rout_id].is_fun) ||
                           (tok == vm_tok.cmd_endfun && McpAot.routines[rout_id].is_fun))) {
            uint16_t s_pc = McpAot.code_len;
            emit(VM_OP_RET_SUB, 0, (uint16_t)rout_id);
            record_span(p, s_pc, McpAot.code_len, line_idx, rout_id);
            break;
        }

        char *next_ptr = p;
        skipelement(next_ptr);
        uint16_t s_pc = McpAot.code_len;
        cc.cur_stmt_off = prog_off(p);
        compile_single_statement(p, next_ptr);
        if (cc.failed) return;
        record_span(p, s_pc, McpAot.code_len, line_idx, rout_id);
        p = next_ptr;
    }
}

void McpCompileProgram(void)
{
    static uint32_t next_compile_gen = 1;
    if (McpAot.compiled) return;
    init_vm_tokens();

    memset(&McpAot, 0, sizeof(McpAot));
    memset(&cc, 0, sizeof(cc));
    McpAot.compile_gen = next_compile_gen++;
    if (next_compile_gen == 0) next_compile_gen = 1;

    pass1_scan_program();

    // Compile top-level main program first
    pass2_compile_range((char *)ProgMemory, true, -1);
    emit(VM_OP_HALT, 0, 0);

    // Compile every SUB / FUNCTION body
    for (uint16_t s = 0; s < McpAot.routines_len && !cc.failed; s++) {
        McpAot.routines[s].entry_pc = McpAot.code_len;
        pass2_compile_range((char *)ProgMemory + McpAot.routines[s].body_off, false, (int16_t)s);
        McpAot.routines[s].end_pc = McpAot.code_len;
    }

    // Build stmt_off-sorted span index for O(log N) jump fixups and pc_for_stmt()
    uint16_t nspans = McpAot.spans_len;
    for (uint16_t i = 0; i < nspans; i++) McpAot.span_by_stmt[i] = i;
    for (uint16_t gap = nspans >> 1; gap > 0; gap >>= 1) {
        for (uint16_t i = gap; i < nspans; i++) {
            uint16_t tmp = McpAot.span_by_stmt[i];
            uint32_t key = McpAot.spans[tmp].stmt_off;
            uint16_t j = i;
            while (j >= gap && McpAot.spans[McpAot.span_by_stmt[j - gap]].stmt_off > key) {
                McpAot.span_by_stmt[j] = McpAot.span_by_stmt[j - gap];
                j = (uint16_t)(j - gap);
            }
            McpAot.span_by_stmt[j] = tmp;
        }
    }

    // Resolve label/linenum/GOTO/GOSUB jump fixups using binary search on span_by_stmt[]
    for (uint16_t f = 0; f < cc.fixup_count && !cc.failed; f++) {
        uint32_t toff = cc.fixups[f].target_off;
        uint16_t lo = 0, hi = nspans;
        while (lo < hi) {
            uint16_t mid = (uint16_t)(lo + ((hi - lo) >> 1));
            if (McpAot.spans[McpAot.span_by_stmt[mid]].stmt_off < toff) lo = (uint16_t)(mid + 1);
            else hi = mid;
        }
        if (lo < nspans && McpAot.spans[McpAot.span_by_stmt[lo]].stmt_off == toff) {
            patch_jmp(cc.fixups[f].jmp_pc, McpAot.spans[McpAot.span_by_stmt[lo]].pc_start);
        } else {
            cc.failed = true;
        }
    }

    McpAot.failed = cc.failed;
    McpAot.compiled = true;
}

// ---------------------------------------------------------------------------
// Fast Expression / Target Helpers (for EVAL, prompt tknbuf, legacy commands)
// ---------------------------------------------------------------------------

enum {
    E_CODE_SIZE = 4096,
    E_CACHE_SLOTS = 256,
    E_EXPR_LEN = 96
};

struct expr_entry {
    const char *text;
    char *end;
    uint16_t start, length;
    int delimiter;
    uint8_t type;
};

static struct expr_entry expr_cache[E_CACHE_SLOTS];
static char *expr_targets[E_CACHE_SLOTS];

// Simple expression bytecode cache opcode set for fallback/prompt/EVAL
enum {
    EX_INT, EX_FLT, EX_VAR, EX_I_ADD, EX_I_SUB, EX_I_MUL, EX_I_MOD,
    EX_I_LT, EX_I_GT, EX_I_LE, EX_I_GE, EX_I_EQ, EX_I_NE,
    EX_F_ADD, EX_F_SUB, EX_F_MUL, EX_F_DIV
};

static struct {
    uint8_t op;
    uint8_t type;
    uint16_t len;
    int32_t i;
    float f;
    uint32_t ver;
    void *ptr;
    const char *name;
    uint8_t bucket;
} ex_code[E_CODE_SIZE];
static unsigned ex_used;

static void clear_expr_cache(void)
{
    memset(expr_cache, 0, sizeof(expr_cache));
    memset(expr_targets, 0, sizeof(expr_targets));
    ex_used = 0;
}

char *McpBytecodeExpression(char *text, int delimiter, MMFLOAT *number, MMINT *integer, int *type)
{
    (void)text; (void)delimiter; (void)number; (void)integer; (void)type;
    // All ProgMemory statements now compile via McpCompileProgram() + McpRunProgram().
    // Prompt/EVAL callers cleanly run doexpr() when NULL is returned.
    if (ex_used) clear_expr_cache();
    return NULL;
}

void *McpBytecodeTarget(char *text, int delimiter, char **end)
{
    char *p = text;
    skipspace(p);
    if (!isnamestart((unsigned char)*p)) return NULL;
    char *name_start = p;
    while (isalnum((unsigned char)*p) || *p == '_') p++;
    unsigned name_len = (unsigned)(p - name_start);
    if (*p == '$' || *p == '%' || *p == '!') p++;
    skipspace(p);
    // Let findvar handle arrays, records, CONST checks cleanly while maintaining fast variable lookup
    (void)name_len;
    if (*p == '.' || *p == '(') return NULL;
    if (delimiter && (unsigned char)*p != (unsigned char)delimiter) return NULL;
    if (!delimiter && *p && *p != '\'' && *p != ',') return NULL;

    uint32_t idx = (uint32_t)(uintptr_t)text;
    idx ^= idx >> 13;
    unsigned cslot = (idx ^ (idx >> 6)) & (E_CACHE_SLOTS - 1);
    int vslot = -1;
    if (expr_targets[cslot] == text) {
        // Quick lookup via McpFindVariableSlot
        vslot = McpFindVariableSlot(name_start, McpVariableBucket(name_start, name_len));
        if (vslot >= 0 && !(vartbl[vslot].type & T_CONST)) {
            VarIndex = vslot;
            FoundType = vartbl[vslot].type;
            FoundSize = vartbl[vslot].size;
            FoundRecord = vartbl[vslot].record_type;
            FoundArray = ArrayHasDimension(vartbl[vslot].dims[0]);
            if (!FoundRecord && !FoundArray) {
                *end = p;
                return (FoundType & T_STR) ? (void *)vartbl[vslot].val.s : (void *)&vartbl[vslot].val;
            }
        }
    }
    expr_targets[cslot] = text;
    return NULL;
}

#endif
