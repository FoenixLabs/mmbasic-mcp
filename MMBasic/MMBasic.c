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


//#include <stdio.h>
//#include <limits.h>
//#include <stdarg.h>

#include "../Version.h"
#include "Bytecode.h"

extern int ListCnt;
extern int MMCharPos;

// this is the command table that defines the various tokens for commands in the source code
// most of them are listed in the .h files so you should not add your own here but instead add
// them to the appropriate .h file
#define INCLUDE_COMMAND_TABLE
const struct s_tokentbl commandtbl[] = {
    #include "Functions.h"
    #include "Commands.h"
    #include "Operators.h"
#if defined(MX170) || defined(MX470)
    #include "../Micromite/Hardware_Commands.h"
#elif defined(MAXIMITE)
    #include "..\Maximite\Hardware_Commands.h"
#elif defined(MCP)
    #include "../mcp/Hardware_Commands.h"
#elif defined(DOS)
    #include "..\DOS\Source\Hardware_Commands.h"
#endif
    { "",   0,                  0, cmd_null,    }                   // this dummy entry is always at the end
};
#undef INCLUDE_COMMAND_TABLE



// this is the token table that defines the other tokens in the source code
// most of them are listed in the .h files so you should not add your own here
// but instead add them to the appropriate .h file
#define INCLUDE_TOKEN_TABLE
const struct s_tokentbl tokentbl[] = {
    #include "Functions.h"
    #include "Commands.h"
    #include "Operators.h"
#if defined(MX170) || defined(MX470)
    #include "../Micromite/Hardware_Commands.h"
#elif defined(MAXIMITE)
    #include "..\Maximite\Hardware_Commands.h"
#elif defined(MCP)
    #include "../mcp/Hardware_Commands.h"
#elif defined(DOS)
    #include "..\DOS\Source\Hardware_Commands.h"
#endif
    { "",   0,                  0, cmd_null,    }                   // this dummy entry is always at the end
};
#undef INCLUDE_TOKEN_TABLE


// Each table ends with a dummy row. Real tokens use 0x80 through 0xFE
// on MCP because 0xFF is reserved by the program scanner.
#if defined(MCP)
_Static_assert(sizeof(commandtbl) / sizeof(commandtbl[0]) <= UINT8_MAX - C_BASETOKEN + 1,
               "MCP command table exceeds one-byte token capacity");
_Static_assert(sizeof(tokentbl) / sizeof(tokentbl[0]) <= UINT8_MAX - C_BASETOKEN + 1,
               "MCP expression token table exceeds one-byte token capacity");
#endif

// These are initialised at startup.
int CommandTableSize, TokenTableSize;
#if defined(MCP)
static unsigned char argument_function_tokens[256];
#endif

static inline int argument_function_token(char token)
{
#if defined(MCP)
    return argument_function_tokens[(unsigned char)token];
#else
    return tokentype(token) & T_FUN;
#endif
}

struct s_vartbl *vartbl;                                            // this table stores all variables
int varcnt;                                                         // number of variables
int VarIndex;                                                       // Global set by findvar after a variable has been created or found
#if defined(MCP)
int FoundType, FoundSize, FoundRecord, FoundArray;
#endif
int LocalIndex;                                                     // used to track the level of local variables
char OptionExplicit;                                                // used to force the declaration of variables before their use
char DefaultType;                                                   // the default type if a variable is not specifically typed

char *subfun[MAXSUBFUN];                                            // table used to locate all subroutines and functions
char CurrentSubFunName[MAXVARLEN + 1];                              // the name of the current sub or fun
char CurrentInterruptName[MAXVARLEN + 1];                           // the name of the current interrupt function

jmp_buf mark;                                                       // longjump to recover from an error and abort
#if defined(MCP)
static jmp_buf *error_target;
static struct array_use {
    struct array_use *caller;
    unsigned char slots[(MAXVARS + 7) / 8];
} *array_use;

void McpResetErrorTarget(void)
{
    error_target = NULL;
    array_use = NULL;
}

int McpArrayUsedByCaller(int index)
{
    for(struct array_use *use = array_use ? array_use->caller : NULL; use; use = use->caller)
        if(use->slots[index / 8] & (1u << (index % 8))) return true;
#if defined(MCP_BYTECODE)
    if(McpVmArrayInUse(index)) return true;
#endif
    return false;
}

#if defined(MCP_BYTECODE)
void McpInvalidateGlobals(void)
{
    McpGlobalEpoch++;
}

void McpEnterVmErrorGuard(jmp_buf *target, jmp_buf **prev)
{
    *prev = error_target;
    error_target = target;
}

void McpRestoreVmErrorGuard(jmp_buf *prev)
{
    error_target = prev;
}
#endif
#else
jmp_buf ErrNext;                                                    // longjump to recover from an error and continue
#endif
char inpbuf[STRINGSIZE];                                            // used to store user keystrokes until we have a line
char tknbuf[STRINGSIZE];                                            // used to store the tokenised representation of the users input line

int NextData;                                                       // used to track the next item to read in DATA & READ stmts
char *NextDataLine;                                                 // used to track the next line to read in DATA & READ stmts
int OptionBase;                                                     // track the state of OPTION BASE



///////////////////////////////////////////////////////////////////////////////////////////////
// Global information used by operators and functions
//
int targ;                                                           // the type of the returned value
MMFLOAT farg1, farg2, fret;                                         // the two float arguments and returned value
MMINT iarg1, iarg2, iret;                                   // the two integer arguments and returned value
char *sarg1, *sarg2, *sret;                                         // the two string arguments and returned value

////////////////////////////////////////////////////////////////////////////////////////////////
// Global information used by functions
// functions use targ, fret and sret as defined for operators (above)
char *ep;                                                           // pointer to the argument to the function terminated with a zero byte.
                                                                    // it is NOT trimmed of spaces

////////////////////////////////////////////////////////////////////////////////////////////////
// Global information used by commands
//
int cmdtoken;                                                       // Token number of the command
char *cmdline;                                                      // Command line terminated with a zero char and trimmed of spaces
char *nextstmt;                                                     // Pointer to the next statement to be executed.
char *CurrentLinePtr;                                               // Pointer to the current line (used in error reporting)
char *ContinuePoint;                                                // Where to continue from if using the continue statement


/////////////////////////////////////////////////////////////////////////////////////////////////
// Functions only used within MMBasic.c
//
void getexpr(char *);
void checktype(int *, int);
char *getvalue(char *p, MMFLOAT *fa, MMINT *ia, char **sa, int *oo, int *ta);

#if defined(MCP)
// A zero marks the end of an ASCII BASIC identifier, including a member selector.
static const unsigned char variable_name_upper[256] = {
    ['0'] = '0', ['1'] = '1', ['2'] = '2', ['3'] = '3', ['4'] = '4',
    ['5'] = '5', ['6'] = '6', ['7'] = '7', ['8'] = '8', ['9'] = '9',
    ['A'] = 'A', ['B'] = 'B', ['C'] = 'C', ['D'] = 'D', ['E'] = 'E',
    ['F'] = 'F', ['G'] = 'G', ['H'] = 'H', ['I'] = 'I', ['J'] = 'J',
    ['K'] = 'K', ['L'] = 'L', ['M'] = 'M', ['N'] = 'N', ['O'] = 'O',
    ['P'] = 'P',
    ['Q'] = 'Q', ['R'] = 'R', ['S'] = 'S', ['T'] = 'T', ['U'] = 'U',
    ['V'] = 'V', ['W'] = 'W', ['X'] = 'X', ['Y'] = 'Y', ['Z'] = 'Z',
    ['_'] = '_',
    ['a'] = 'A', ['b'] = 'B', ['c'] = 'C', ['d'] = 'D', ['e'] = 'E',
    ['f'] = 'F', ['g'] = 'G', ['h'] = 'H', ['i'] = 'I', ['j'] = 'J',
    ['k'] = 'K', ['l'] = 'L', ['m'] = 'M', ['n'] = 'N', ['o'] = 'O',
    ['p'] = 'P',
    ['q'] = 'Q', ['r'] = 'R', ['s'] = 'S', ['t'] = 'T', ['u'] = 'U',
    ['v'] = 'V', ['w'] = 'W', ['x'] = 'X', ['y'] = 'Y', ['z'] = 'Z',
};

static char *variable_name_end(char *p)
{
    while(variable_name_upper[(unsigned char)*p]) p++;
    return p;
}

static void *find_mcp_variable(char *p, int action, char *name_end);
#endif

char tokenTHEN, tokenELSE, tokenGOTO, tokenEQUAL, tokenTO, tokenSTEP, tokenWHILE, tokenUNTIL, tokenGOSUB, tokenAS, tokenFOR;
char cmdIF, cmdENDIF, cmdEND_IF, cmdELSEIF, cmdELSE_IF, cmdELSE, cmdSELECT_CASE, cmdCASE, cmdCASE_ELSE, cmdEND_SELECT;
char cmdSUB, cmdFUN, cmdCFUN, cmdCSUB, cmdIRET;

/********************************************************************************************************************************************
 Program management
 Includes the routines to initialise MMBasic, start running the interpreter, and to run a program in memory
*********************************************************************************************************************************************/


// Initialise MMBasic
void MIPS16 InitBasic(void) {
    DefaultType = T_NBR;
    CommandTableSize =  (sizeof(commandtbl)/sizeof(struct s_tokentbl));
    TokenTableSize =  (sizeof(tokentbl)/sizeof(struct s_tokentbl));
#if defined(MCP)
    for (int i = 0; i < TokenTableSize - 1; i++)
        argument_function_tokens[C_BASETOKEN + i] = (tokentbl[i].type & T_FUN) != 0;
#endif

    ClearProgram();

    // load the commonly used tokens
    // by looking them up once here performance is improved considerably
    tokenTHEN  = GetTokenValue("Then");
    tokenELSE  = GetTokenValue("Else");
    tokenGOTO  = GetTokenValue("GoTo");
    tokenEQUAL = GetTokenValue("=");
    tokenTO    = GetTokenValue("To");
    tokenSTEP  = GetTokenValue("Step");
    tokenWHILE = GetTokenValue("While");
    tokenUNTIL = GetTokenValue("Until");
    tokenGOSUB = GetTokenValue("GoSub");
    tokenAS    = GetTokenValue("As");
    tokenFOR   = GetTokenValue("For");

    cmdIF      = GetCommandValue("If");
    cmdENDIF   = GetCommandValue("EndIf");
    cmdEND_IF  = GetCommandValue("End If");
    cmdELSEIF  = GetCommandValue("ElseIf");
    cmdELSE_IF = GetCommandValue("Else If");
    cmdELSE    = GetCommandValue("Else");
#if !defined(LITE)
    cmdSELECT_CASE = GetCommandValue("Select Case");
    cmdCASE        = GetCommandValue("Case");
    cmdCASE_ELSE   = GetCommandValue("Case Else");
    cmdEND_SELECT  = GetCommandValue("End Select");
#endif
    cmdSUB = GetCommandValue("Sub");
    cmdFUN = GetCommandValue("Function");
#if !defined(DOS) && !defined(MCP)
    cmdIRET = GetCommandValue("IReturn");
#endif
#if defined(MICROMITE)
    cmdCFUN = GetCommandValue("CFunction");
    cmdCSUB = GetCommandValue("CSub");
#endif
}



// run a program
// this will continuously execute a program until the end (marked by TWO zero chars)
// the argument p must point to the first line to be executed
void ExecuteProgram(char *p) {
#if !defined(MCP) || !defined(MCP_BYTECODE)
    int i;
#endif
#if !defined(MCP)
    int SaveLocalIndex = 0;
#endif
    skipspace(p);                                                   // just in case, skip any white space
    while(1) {
#if defined(MCP) && defined(MCP_BYTECODE)
        if(!TraceOn && !McpAot.failed && p >= (char *)ProgMemory && p < (char *)ProgMemory + PROG_FLASH_SIZE) {
            McpRunProgram(p);
            if(!McpAot.failed && !TraceOn) return;
            if(TraceOn && nextstmt) p = nextstmt;
        }
        struct McpVmStatement instruction = McpVmFetch(p);
        if(instruction.line) {
            CurrentLinePtr = instruction.line;
#else
        if(*p == 0) p++;                                            // step over the zero byte marking the beginning of a new element
        if(*p == T_NEWLINE) {
            CurrentLinePtr = p;                                     // and pointer to the line for error reporting
#endif
#if !defined(MX170)
            TraceBuff[TraceBuffIndex] = CurrentLinePtr;                          // used by TRACE LIST
            if(++TraceBuffIndex >= TRACE_BUFF_SIZE) TraceBuffIndex = 0;
#endif
            if(TraceOn && CurrentLinePtr < (char *)ProgMemory + Option.ProgFlashSize) {
                inpbuf[0] = '[';
                IntToStr(inpbuf + 1, CountLines(CurrentLinePtr), 10);
                strcat(inpbuf, "]");
                MMPrintString(inpbuf);
                uSec(1000);
            }
#if !defined(MCP) || !defined(MCP_BYTECODE)
            p++;                                                    // and step over the token
#endif
        }
#if defined(MCP) && defined(MCP_BYTECODE)
        if(instruction.opcode != MCP_VM_SKIP) {
            nextstmt = instruction.next;
            {
#else
        if(*p == T_LINENBR) p += 3;                                 // and step over the number
        skipspace(p);                                               // and skip any trailing white space
        if(p[0] == T_LABEL) {                                       // got a label
            p += p[1] + 2;                                          // skip over the label
            skipspace(p);                                           // and any following spaces
        }

        if(*p) {                                                    // if p is pointing to a command
            nextstmt = cmdline = p + 1;
            skipspace(cmdline);
            skipelement(nextstmt);
            if(*p && *p != '\'') {                                  // ignore a comment line
#endif
#if defined(MCP)
                // A user function may execute BASIC recursively. Give each active
                // statement its own recovery target so the caller can still skip errors.
                jmp_buf current_error;
                jmp_buf *previous_error = error_target;
                struct array_use *previous_use = array_use;
                struct array_use used = { .caller = previous_use };
                array_use = &used;
                int saved_local = LocalIndex, saved_gosub = gosubindex;
                char *saved_next = nextstmt;
                char *saved_line = CurrentLinePtr;
                error_target = &current_error;
                if(setjmp(current_error) == 0) {
#else
                if(setjmp(ErrNext) == 0) {                          // return to the else leg of this if error and OPTION ERROR SKIP/IGNORE is in effect
                    SaveLocalIndex = LocalIndex;                    // save this if we need to cleanup after an error
#endif
#if defined(MCP) && defined(MCP_BYTECODE)
                    McpVmDispatch(&instruction, false);
#else
                    if(*(char*)p >= C_BASETOKEN && *(char*)p - C_BASETOKEN < CommandTableSize - 1 && (commandtbl[*(char*)p - C_BASETOKEN].type & T_CMD)) {
                        cmdtoken = *(char*)p;
                        targ = T_CMD;
                        commandtbl[*(char*)p - C_BASETOKEN].fptr(); // execute the command
                    } else {
                        if (!isnamestart(*p)) error("Invalid character: @", (int)(*p));
                        i = FindSubFun(p, false);                   // it could be a defined command
                        if(i >= 0) {                                // >= 0 means it is a user defined command
                            DefinedSubFun(false, p, i, NULL, NULL, NULL, NULL);
                        }
                        else
                            error("Unknown command");
                    }
#endif
                } else {
#if defined(MCP)
                    if(LocalIndex > saved_local) ClearVars(saved_local + 1);
                    LocalIndex = saved_local;
                    gosubindex = saved_gosub;
                    nextstmt = saved_next;
                    CurrentLinePtr = saved_line;
#else
                    LocalIndex = SaveLocalIndex;                    // restore so that we can clean up any memory leaks
#endif
                    ClearTempMemory();
                }
#if defined(MCP)
                error_target = previous_error;
                array_use = previous_use;
#endif
                if(OptionErrorSkip > 0) OptionErrorSkip--;          // if OPTION ERROR SKIP decrement the count - we do not error if it is greater than zero
                if(TempMemoryIsChanged) ClearTempMemory();          // at the end of each command we need to clear any temporary string vars
                CheckAbort();
                check_interrupt();                                  // check for an MMBasic interrupt and handle it
            }
            p = nextstmt;
        }
#if defined(MCP) && defined(MCP_BYTECODE)
        else p = instruction.next;
#endif
        if((p[0] == 0 && p[1] == 0) || (p[0] == 0xff && p[1] == 0xff)) return;      // the end of the program is marked by TWO zero chars, empty flash by two 0xff
    }
}


/********************************************************************************************************************************************
 Code associated with processing user defined subroutines and functions
********************************************************************************************************************************************/


#if defined(MCP)
enum { ROUTINE_BUCKETS = 64 };
static uint16_t routine_head[ROUTINE_BUCKETS], routine_next[MAXSUBFUN];
static bool routine_index_ready;

void McpClearRoutineIndex(void)
{
    routine_index_ready = false;
}

static unsigned routine_bucket(const char *name)
{
    if (!*name) return 0;
    unsigned first = toupper((unsigned char)name[0]);
    unsigned second = isnamechar((unsigned char)name[1]) ? toupper((unsigned char)name[1]) : 0;
    return (first * 17u + second) & (ROUTINE_BUCKETS - 1);
}

static void index_routines(int count)
{
    memset(routine_head, 0, sizeof(routine_head));
    // Prepend in reverse order so name matching sees routines in program order.
    while (count) {
        int index = --count;
        char *name = subfun[index] + 1;
        skipspace(name);
        unsigned bucket = routine_bucket(name);
        routine_next[index] = routine_head[bucket];
        routine_head[bucket] = index + 1;
    }
    routine_index_ready = true;
}

static unsigned first_routine(const char *name)
{
    if (!routine_index_ready) return 0;
    unsigned link = routine_head[routine_bucket(name)];
    return link ? link - 1 : MAXSUBFUN;
}

static unsigned next_routine(unsigned index)
{
    if (!routine_index_ready) return index + 1;
    unsigned link = routine_next[index];
    return link ? link - 1 : MAXSUBFUN;
}
#endif

// Collect definitions from a tokenized program. A staged program reports
// preparation errors at the CHAIN statement, so it doesn't supply a line pointer.
static int collect_subroutines(char **program, char **table, int count, int ErrAbort, char **line)
{
    char *p = *program;
#if defined(MCP)
    int type_token = GetCommandValue("Type");
#endif
    while(*p != 0xff) {
        p = GetNextCommand(p, line, NULL);
        if(!*p) break;
#if defined(MCP)
        if(*p == type_token) {
            char *end = McpRecordDefinitionEnd(p + 1);
            if(end) {
                p = end;
                continue;
            }
        }
#endif
        if(*p == cmdSUB || *p == cmdFUN || *p == cmdCFUN || *p == cmdCSUB) {
            if(count >= MAXSUBFUN) {
                if(ErrAbort) error("Too many subroutines and functions");
                continue;
            }
            table[count++] = p++;
            skipspace(p);
            if(!isnamestart(*p)) {
                if(ErrAbort) error("Invalid identifier");
                count--;
            }
        }
        skipelement(p);
    }
    if(count < MAXSUBFUN) table[count] = NULL;
    *program = p;
    return count;
}

static void validate_subroutines(char **table, char **line)
{
    for(int i = 0; i < MAXSUBFUN && table[i]; i++) {
        for(int j = i + 1; j < MAXSUBFUN && table[j]; j++) {
            char *a = table[i] + 1, *b = table[j] + 1;
            skipspace(a);
            skipspace(b);
            while(1) {
                if(!isnamechar(*a) && !isnamechar(*b)) {
                    if(line) *line = table[i];
                    error("Duplicate name");
                    return;
                }
                if(toupper(*a) != toupper(*b)) break;
                a++;
                b++;
            }
        }
    }
}

// Scan one program area and look for embedded fonts in Micromite builds.
int MIPS16 PrepareProgramExt(char *p, int i, unsigned char **CFunPtr, int ErrAbort)
{
    i = collect_subroutines(&p, subfun, i, ErrAbort, &CurrentLinePtr);
#if defined(MICROMITE)
    while(*p == 0) p++;
    p++;                                                            // step over the terminating 0xff
    *CFunPtr = (unsigned char *)(((unsigned int)p + 0b11) & ~0b11);
    CurrentLinePtr = NULL;

    unsigned int *cfp = *(unsigned int **)CFunPtr;
    while(*cfp != 0xffffffff) {
        if(*cfp < FONT_TABLE_SIZE)
            FontTable[*cfp] = (unsigned char *)(cfp + 2);
        cfp++;
        cfp += (*cfp + 4) / sizeof(unsigned int);
    }
#endif
    return i;
}

void MIPS16 PrepareProgram(int ErrAbort)
{
#if defined(MCP)
    McpClearRoutineIndex();
    McpClearArgumentCache();
#if defined(MCP_BYTECODE)
    McpResetVm();
#endif
#endif
    for(int i = FONT_BUILTIN_NBR; i < FONT_TABLE_SIZE; i++)
        FontTable[i] = NULL;

    int count = 0;
    CFunctionFlash = CFunctionLibrary = NULL;
    if(Option.ProgFlashSize != PROG_FLASH_SIZE)
        count = PrepareProgramExt(ProgMemory + Option.ProgFlashSize, 0, &CFunctionLibrary, ErrAbort);
#if defined(MCP)
    McpPrepareRecordTypes();
#endif
    count = PrepareProgramExt(ProgMemory, count, &CFunctionFlash, ErrAbort);
    if(ErrAbort) validate_subroutines(subfun, &CurrentLinePtr);
#if defined(MCP)
    index_routines(count);
#endif
}

#if defined(MCP)
static char *chain_subfun[MAXSUBFUN];
static int chain_subfun_count;

void McpPrepareChain(char *program)
{
    McpStageChainRecordTypes(program);
    chain_subfun_count = collect_subroutines(&program, chain_subfun, 0, true, NULL);
    validate_subroutines(chain_subfun, NULL);
}
#endif


// searches the subfun[] table to locate a defined sub or fun
// returns with the index of the sub/function in the table or -1 if not found
// if type = 0 then look for a sub otherwise a function
int FindSubFun(char *p, int type) {
    char *p1, *p2;
    int i;

#if defined(MCP)
    for(i = first_routine(p); i < MAXSUBFUN && subfun[i] != NULL; i = next_routine(i)) {
#else
    for(i = 0;  i < MAXSUBFUN && subfun[i] != NULL; i++) {
#endif
        p2 = subfun[i];                                             // point to the command token
        if(type == 0) {                                             // if it is a sub and we want a fun or vice versa skip this one
            if(!(*p2 == cmdSUB || *p2 == cmdCSUB)) continue;
        } else {
            if(!(*p2 == cmdFUN || *p2 == cmdCFUN)) continue;
        }
        p2++; skipspace(p2);                                        // point to the identifier
        if(toupper(*p) != toupper(*p2)) continue;                   // quick first test
        p1 = p + 1;  p2++;
        while(isnamechar(*p1) && toupper(*p1) == toupper(*p2)) { p1++; p2++; };
        if((*p1 == '$' && *p2 == '$') || (*p1 == '%' && *p2 == '%') || (*p1 == '!' && *p2 == '!') || (!isnamechar(*p1) && !isnamechar(*p2))) return i;          // found it !
    }
    return -1;
}



// This function is responsible for executing a defined subroutine or function.
// As these two are similar they are processed in the one lump of code.
//
// The arguments when called are:
//   isfun    = true if we are executing a function
//   cmd      = pointer to the command name used by the caller (in program memory)
//   index    = index into subfun[i] which points to the definition of the sub or funct
//   fa, integer_result, sa and typ are pointers to where the return value is to be stored (used by functions only)
void DefinedSubFun(int isfun, char *cmd, int index, MMFLOAT *fa, MMINT *integer_result, char **sa, int *typ) {
    char *p, *s, *tp, *ttp, tcmdtoken;
    char *CallersLinePtr, *SubLinePtr = NULL;
    char *argbuf1; char **argv1; int argc1;
    char *argbuf2; char **argv2; int argc2;
    char fun_name[MAXVARLEN + 1];
    int i;
    int ArgType, FunType;
    int *argtype;
    union u_argval {
      MMFLOAT f;                                                  // the value if it is a float
        MMINT i;                                            // the value if it is an integer
        MMFLOAT *fa;                                                // pointer to the allocated memory if it is an array of floats
        MMINT *ia;                                          // pointer to the allocated memory if it is an array of integers
        char *s;                                                    // pointer to the allocated memory if it is a string
    } *argval;
    int *argVarIndex;
#if defined(MCP)
    int return_record = 0;
    unsigned char arg_record[MAX_ARG_COUNT] = {0};
    unsigned char arg_size[MAX_ARG_COUNT];
    unsigned char arg_array[MAX_ARG_COUNT] = {0};
#endif

    CallersLinePtr = CurrentLinePtr;
    SubLinePtr = subfun[index];                                     // used for error reporting
    p =  SubLinePtr + 1;                                            // point to the sub or function definition
    skipspace(p);
    ttp = p;

    // copy the sub/fun name from the definition into temp storage and terminate
    // p is left pointing to the end of the name (ie, start of the argument list in the definition)
    CurrentLinePtr = SubLinePtr;                                    // report errors at the definition
    tp = fun_name;
    *tp++ = *p++; while(isnamechar(*p)) *tp++ = *p++;
    if(*p == '$' || *p == '%' || *p == '!') {
        if(!isfun) {
            error("Type specification is invalid: @", (int)(*p));
        }
        *tp++ = *p++;
    }
    *tp = 0;

    if(isfun && *p != '(' && (*SubLinePtr != cmdCFUN)) error("Function definition");

    // find the end of the caller's identifier, tp is left pointing to the start of the caller's argument list
    CurrentLinePtr = CallersLinePtr;                                // report errors at the caller
    tp = cmd + 1;
    while(isnamechar(*tp)) tp++;
    if(*tp == '$' || *tp == '%' || *tp == '!') {
        if(!isfun) error("Type specification");
        tp++;
    }
    if(toupper(*(p-1)) != toupper(*(tp-1))) error("Inconsistent type suffix");

    // if this is a function we check to find if the function's type has been specified with AS <type> and save it
    CurrentLinePtr = SubLinePtr;                                    // report errors at the definition
    FunType = T_NOTYPE;
    if(isfun) {
        ttp = skipvar(ttp, false);                                  // point to after the function name and bracketed arguments
        skipspace(ttp);
        if(*ttp == tokenAS) {                                       // are we using Microsoft syntax (eg, AS INTEGER)?
            ttp++;                                                  // step over the AS token
            ttp = CheckIfTypeSpecified(ttp, &FunType, true);        // get the type
#if defined(MCP)
            if(!(FunType & T_IMPLIED)) {
                return_record = McpRecordType(&ttp);
                if(!return_record) error("Variable type");
                checkend(ttp);
            }
#else
            if(!(FunType & T_IMPLIED)) error("Variable type");
#endif
        }
#if defined(MCP)
        if(return_record && *typ != T_RECORD) error("A structure result requires a structure assignment");
        if(!return_record && *typ == T_RECORD) error("Expected a structure result");
        if(return_record && return_record != FoundRecord) error("Structure types must match");
#endif
        FunType |= (V_FIND | V_DIM_VAR | V_LOCAL | V_EMPTY_OK);
    }


    // from now on
    // tp  = the caller's argument list
    // p   = the argument list for the definition
    skipspace(tp); skipspace(p);

#if defined(MICROMITE)
    // if this is a CFUNCTION we can skip all the rest and just execute the CFUNCTION and return its value
    if(*SubLinePtr == cmdCFUN) {
        skipspace(p);
        if(*p != '(')
            *typ = T_INT;
        else {                                                      // find the type
            char *pp = p;
            while(*pp != ')' && *pp != 0) pp++;
            if(*pp == 0) error("Syntax");
            pp++; skipspace(pp);
            CheckIfTypeSpecified(pp, typ, false);
            *typ &= ~T_IMPLIED;
        }
        switch(*typ) {                                              // return the correct type of value
            union {
                float ftmp;
                int itmp;
            } u;
            case T_INT:  *integer_result = CallCFunction(SubLinePtr, tp, p, CallersLinePtr); break;
            case T_NBR:  u.itmp = (int)CallCFunction(SubLinePtr, tp, p, CallersLinePtr);
                         *fa = u.ftmp;
                         #if !defined(MX170)
                           RoundDoubleFloat(fa);
                         #endif
                         break;
            case T_STR:  *sa = (char *)((unsigned int)CallCFunction(SubLinePtr, tp, p, CallersLinePtr)); break;
        }
        TempMemoryIsChanged = true;                                 // signal that temporary memory should be checked
        return;
    }

    // similar if this is a CSUB
    if(*SubLinePtr == cmdCSUB) {
        CallCFunction(SubLinePtr, tp, p, CallersLinePtr);           // run the CSUB
        TempMemoryIsChanged = true;                                 // signal that temporary memory should be checked
        return;
    }
#endif

    // from now on we have a user defined sub or function (not a C routine)

    if(gosubindex >= MAXGOSUB) error("Too many nested SUB/FUN");
    errorstack[gosubindex] = CallersLinePtr;
    gosubstack[gosubindex++] = isfun ? NULL : nextstmt;             // NULL signifies that this is returned to by ending ExecuteProgram()

#if defined(MCP)
    // The split text can grow as separators are added.
    enum { ARGUMENT_TEXT_SIZE = STRINGSIZE + STRINGSIZE / 2 };
    struct {
        union u_argval values[MAX_ARG_COUNT];
        int types[MAX_ARG_COUNT], indices[MAX_ARG_COUNT];
        char *caller_args[MAX_ARG_COUNT], *definition_args[MAX_ARG_COUNT];
        char caller_text[ARGUMENT_TEXT_SIZE];
        char definition_text[ARGUMENT_TEXT_SIZE];
    } *arguments = McpTryGetTempMemory(sizeof(*arguments));
    if (arguments) {
        argval = arguments->values;
        argtype = arguments->types;
        argVarIndex = arguments->indices;
        argbuf1 = arguments->caller_text;
        argv1 = arguments->caller_args;
        argbuf2 = arguments->definition_text;
        argv2 = arguments->definition_args;
    } else
#else
    enum { ARGUMENT_TEXT_SIZE = STRINGSIZE };
#endif
    {
        // Smaller allocations can still succeed if the MCP heap is fragmented.
        argval = GetTempMemory(MAX_ARG_COUNT * sizeof(union u_argval));
        argtype = GetTempMemory(MAX_ARG_COUNT * sizeof(int));
        argVarIndex = GetTempMemory(MAX_ARG_COUNT * sizeof(int));
        argbuf1 = GetTempMemory(ARGUMENT_TEXT_SIZE);
        argv1 = GetTempMemory(MAX_ARG_COUNT * sizeof(char *));
        argbuf2 = GetTempMemory(ARGUMENT_TEXT_SIZE);
        argv2 = GetTempMemory(MAX_ARG_COUNT * sizeof(char *));
    }

    // now split up the arguments in the caller
    CurrentLinePtr = CallersLinePtr;                                // report errors at the caller
    argc1 = 0;
    if(*tp) makeargs(&tp, MAX_ARG_COUNT, argbuf1, argv1, &argc1, (*tp == '(') ? "(," : ",");

    // split up the arguments in the definition
    CurrentLinePtr = SubLinePtr;                                    // any errors must be at the definition
    argc2 = 0;
    if(*p) makeargs(&p, MAX_ARG_COUNT, argbuf2, argv2, &argc2, (*p == '(') ? "(," : ",");

    // error checking
    if(argc2 && (argc2 & 1) == 0) error("Argument list");
    CurrentLinePtr = CallersLinePtr;                                // report errors at the caller
    if(argc1 > argc2 || (argc1 && (argc1 & 1) == 0)) error("Argument list");

    // step through the arguments supplied by the caller and get the value supplied
    // these can be:
    //    - missing (ie, caller did not supply that parameter)
    //    - a variable, in which case we need to get a pointer to that variable's data and save its index so later we can get its type
    //    - an expression, in which case we evaluate the expression and get its value and type
    for(i = 0; i < argc2; i += 2) {                                 // count through the arguments in the definition of the sub/fun
        if(i < argc1 && *argv1[i]) {
            // check if the argument is a valid variable
            if(i < argc1 && isnamestart(*argv1[i]) && *skipvar(argv1[i], false) == 0) {
                // yes, it is a variable (or perhaps a user defined function which looks the same)?
                if(!(FindSubFun(argv1[i], 1) >= 0 && strchr(argv1[i], '(') != NULL)) {
                    // yes, this is a valid variable.  set argvalue to point to the variable's data and argtype to its type
#if defined(MCP)
                    argval[i].s = findvar(argv1[i], V_EMPTY_OK | V_RECORD_OK);
                    arg_record[i] = FoundRecord;
                    arg_size[i] = FoundSize;
                    arg_array[i] = FoundArray;
#else
                    argval[i].s = findvar(argv1[i], V_FIND | V_EMPTY_OK);        // get a pointer to the variable's data
#endif
                    argtype[i] = FoundType;                                      // and the value's type
                    argVarIndex[i] = VarIndex;
                    if(argtype[i] & T_CONST) {
                        argtype[i] = 0;                                          // we don't want to point to a constant
                    } else {
                        argtype[i] |= T_PTR;                                     // flag this as a pointer
                    }
                }
            }

            // if argument is present and is not a pointer to a variable then evaluate it as an expression
            if(argtype[i] == 0) {
                MMINT ia;
                evaluate(argv1[i], &argval[i].f, &ia, &s, &argtype[i], false);   // get the value and type of the argument
                if(argtype[i] & T_INT)
                    argval[i].i = ia;
                else if(argtype[i] & T_STR) {
                    argval[i].s = GetTempStrMemory();
                    Mstrcpy(argval[i].s, s);
                }
            }
        }
    }

    // now we step through the parameters in the definition of the sub/fun
    // for each one we create the local variable and compare its type to that supplied in the callers list
    CurrentLinePtr = SubLinePtr;                                    // any errors must be at the definition
    LocalIndex++;
    for(i = 0; i < argc2; i += 2) {                                 // count through the arguments in the definition of the sub/fun
        ArgType = T_NOTYPE;
#if defined(MCP)
        int parameter_record = 0;
#endif
        tp = skipvar(argv2[i], false);                              // point to after the variable
        skipspace(tp);
        if(*tp == tokenAS) {                                        // are we using Microsoft syntax (eg, AS INTEGER)?
            *tp++ = 0;                                              // terminate the string and step over the AS token
            tp = CheckIfTypeSpecified(tp, &ArgType, true);          // and get the type
#if defined(MCP)
            if(!(ArgType & T_IMPLIED)) parameter_record = McpRecordType(&tp);
            if(!(ArgType & T_IMPLIED) && !parameter_record) error("Variable type");
            checkend(tp);
#else
            if(!(ArgType & T_IMPLIED)) error("Variable type");
#endif
        }
#if defined(MCP)
        if(parameter_record != arg_record[i]) error("Structure argument type mismatch");
        if(parameter_record) {
            char *dimensions = strchr(argv2[i], '(');
            // Record parameters accept either a record or an explicitly empty array subscript.
            if(dimensions) {
                dimensions++;
                skipspace(dimensions);
                if(*dimensions != ')') error("Argument list");
            }
            if((dimensions != NULL) != arg_array[i]) error("Structure argument dimensions");
            McpDeclareRecord(argv2[i], V_DIM_VAR | V_LOCAL | V_EMPTY_OK | V_RECORD_ALIAS,
                             parameter_record);
            vartbl[VarIndex].val.s = argval[i].s;
            if(arg_array[i])
                memcpy(vartbl[VarIndex].dims, vartbl[argVarIndex[i]].dims, sizeof(vartbl[VarIndex].dims));
            continue;
        }
#endif
        ArgType |= (V_FIND | V_DIM_VAR | V_LOCAL | V_EMPTY_OK);
        tp = findvar(argv2[i], ArgType);                            // declare the local variable
        if(ArrayHasDimension(vartbl[VarIndex].dims[0])) error("Argument list");    // if it is an array it must be an empty array

        CurrentLinePtr = CallersLinePtr;                            // report errors at the caller

        // if the definition called for an array, special processing and checking will be required
        if(vartbl[VarIndex].dims[0] == -1) {
            int j;
#if defined(MCP)
            if(!arg_array[i]) error("Expected an array");
#else
            if(vartbl[argVarIndex[i]].dims[0] == 0) error("Expected an array");
#endif
            if(TypeMask(vartbl[VarIndex].type) != TypeMask(argtype[i])) error("Incompatible type: $", argv1[i]);
            vartbl[VarIndex].val.s = NULL;
            for(j = 0; j < MAXDIM; j++)                             // copy the dimensions of the supplied variable into our local variable
                vartbl[VarIndex].dims[j] = vartbl[argVarIndex[i]].dims[j];
        }

#if defined(MCP)
        if(arg_array[i] && vartbl[VarIndex].dims[0] == 0) error("Expected a scalar argument");
#endif
        // if this is a pointer check and the type is NOT the same as that requested in the sub/fun definition
        if((argtype[i] & T_PTR) && TypeMask(vartbl[VarIndex].type) != TypeMask(argtype[i])) {
            if((TypeMask(vartbl[VarIndex].type) & T_STR) || (TypeMask(argtype[i]) & T_STR))
                error("Incompatible type: $", argv1[i]);
            // make this into an ordinary argument
#if defined(MCP)
            if(argtype[i] & T_NBR)
                argval[i].f = *(MMFLOAT *)argval[i].s;
            else
                argval[i].i = *(MMINT *)argval[i].s;
#else
            if(vartbl[argVarIndex[i]].type & T_PTR) {
                argval[i].i = *vartbl[argVarIndex[i]].val.ia;       // get the value if the supplied argument is a pointer
            } else {
                argval[i].i = *(MMINT *)argval[i].s;        // get the value if the supplied argument is an ordinary variable
            }
#endif
            argtype[i] &= ~T_PTR;                                   // and remove the pointer flag
        }

        // if this is a pointer (note: at this point the caller type and the required type must be the same)
        if(argtype[i] & T_PTR) {
            // the argument supplied was a variable so we must setup the local variable as a pointer
            if((vartbl[VarIndex].type & T_STR) && vartbl[VarIndex].val.s != NULL) {
                FreeMemory(vartbl[VarIndex].val.s);                            // free up the local variable's memory if it is a pointer to a string
                }
            vartbl[VarIndex].val.s = argval[i].s;                              // point to the data of the variable supplied as an argument
            vartbl[VarIndex].type |= T_PTR;                                    // set the type to a pointer
#if defined(MCP)
            vartbl[VarIndex].size = arg_size[i];
#else
            vartbl[VarIndex].size = vartbl[argVarIndex[i]].size;               // just in case it is a string copy the size
#endif
        // this is not a pointer
        } else if(argtype[i] != 0) {                                           // in getting the memory argtype[] is initialised to zero
            // the parameter was an expression or a just straight variables with different types (therefore not a pointer))
            if((vartbl[VarIndex].type & T_STR) && (argtype[i] & T_STR)) {      // both are a string
                Mstrcpy(vartbl[VarIndex].val.s, argval[i].s);
                ClearSpecificTempMemory(argval[i].s);
            } else if((vartbl[VarIndex].type & T_NBR) && (argtype[i] & T_NBR)) // both are a float
                vartbl[VarIndex].val.f = argval[i].f;
            else if((vartbl[VarIndex].type & T_NBR) && (argtype[i] & T_INT))   // need a float but supplied an integer
                vartbl[VarIndex].val.f = argval[i].i;
            else if((vartbl[VarIndex].type & T_INT) && (argtype[i] & T_INT))   // both are integers
                vartbl[VarIndex].val.i = argval[i].i;
            else if((vartbl[VarIndex].type & T_INT) && (argtype[i] & T_NBR))   // need an integer but was supplied with a MMFLOAT
                vartbl[VarIndex].val.i = FloatToInteger(argval[i].f);
            else
                error("Incompatible type: $", argv1[i]);
        }
    }

    // Temp memory used in setting up the arguments can be deleted now.
#if defined(MCP)
    if (arguments) ClearSpecificTempMemory(arguments);
    else
#endif
    {
        ClearSpecificTempMemory(argval); ClearSpecificTempMemory(argtype); ClearSpecificTempMemory(argVarIndex);
        ClearSpecificTempMemory(argbuf1); ClearSpecificTempMemory(argv1);
        ClearSpecificTempMemory(argbuf2); ClearSpecificTempMemory(argv2);
    }

    // set the CurrentSubFunName which is used to create static variables
    strcpy(CurrentSubFunName, fun_name);

    // if it is a defined command we simply point to the first statement in our command and allow ExecuteProgram() to carry on as before
    // exit from the sub is via cmd_return which will decrement LocalIndex
    if(!isfun) {
        skipelement(p);
        nextstmt = p;                                               // point to the body of the subroutine
        return;
    }

    // if it is a defined function we have a lot more work to do.  We must:
    //   - Create a local variable for the function's name
    //   - Save the globals being used by the current command that caused the function to be called
    //   - Invoke another instance of ExecuteProgram() to execute the body of the function
    //   - When that returns we need to restore the global variables
    //   - Get the variable's value and save that in the return value globals (fret or sret)
    //   - Return to the expression parser
#if defined(MCP)
    if(return_record) {
        McpDeclareRecord(fun_name, FunType | V_FUNCT | V_RECORD_ALIAS, return_record);
        int result_index = VarIndex;
        LocalIndex--;                                               // the caller owns the returned temporary
        tp = GetTempMemory(McpRecordSize(return_record));
        LocalIndex++;
        vartbl[result_index].val.s = tp;
    } else
#endif
    tp = findvar(fun_name, FunType | V_FUNCT);                      // declare the local variable
    FunType = vartbl[VarIndex].type;
    if(FunType & T_STR) {
        FreeMemory(vartbl[VarIndex].val.s);                         // free the memory if it is a string
        vartbl[VarIndex].type |= T_PTR;
        LocalIndex--;                                               // allocate the memory at the previous level
        vartbl[VarIndex].val.s = tp = GetTempMemory(STRINGSIZE);    // and use our own memory
        LocalIndex++;
    }
    skipelement(p);                                                 // point to the body of the function

    ttp = nextstmt;                                                 // save the globals used by commands
    tcmdtoken = cmdtoken;
    s = cmdline;

    ExecuteProgram(p);                                              // execute the function's code
    CurrentLinePtr = CallersLinePtr;                                // report errors at the caller

    cmdline = s;                                                    // restore the globals
    cmdtoken = tcmdtoken;
    nextstmt = ttp;

    // return the value of the function's variable to the caller
    if(FunType & T_NBR)
        *fa = *(MMFLOAT *)tp;
    else if(FunType & T_INT)
        *integer_result = *(MMINT *)tp;
    else
        *sa = tp;                                                   // for a string we just need to return the local memory
    *typ = FunType;                                                 // save the function type for the caller
#if defined(MCP)
    FoundRecord = return_record;
#endif
  ClearVars(LocalIndex--);                                          // delete any local variables
    TempMemoryIsChanged = true;                                     // signal that temporary memory should be checked
  gosubindex--;
}



/********************************************************************************************************************************************
 take an input line and turn it into a line with tokens suitable for saving into memory
********************************************************************************************************************************************/

//take an input string in inpbuf[] and copy it to tknbuf[] and:
// - convert the line number to a binary number
// - convert a label to the token format
// - convert keywords to tokens
// - convert the colon to a zero char
//the result in tknbuf[] is terminated with double zero chars
// if the arg console is true then do not add a line number

void MIPS16 TokeniseTo(int console, char *output) {
    char *p, *op, *tp;
    int i;
    int firstnonwhite;
    int labelvalid;

    // first, make sure that only printable characters are in the line
    p = inpbuf;
    while(*p) {
        *p = *p & 0x7f;
        if(*p < ' ' || *p == 0x7f)  *p = ' ';
        p++;
    }

    // setup the input and output buffers
    p = inpbuf;
    op = output;
    if(!console) *op++ = T_NEWLINE;

    // get the line number if it exists
    tp = p;
    skipspace(tp);
    for(i = 0; i < 8; i++) if(!isxdigit(tp[i])) break;              // test if this is eight hex digits
    if(isdigit(*tp) && i < 8) {                                     // if it a digit and not an 8 digit hex number (ie, it is CFUNCTION data) then try for a line number
        i = strtol(tp, &tp, 10);
        if(!console && i > 0 && i <= MAXLINENBR) {
            *op++ = T_LINENBR;
            *op++ = (i>>8);
            *op++ = (i & 0xff);
        }
        p = tp;
    }

    // process the rest of the line
    firstnonwhite = true;
    labelvalid = true;
    while(*p) {
#if defined(MCP)
        if(strlen(p) + 5 > STRINGSIZE - (size_t)(op - output)) error("Line is too long");
#endif

        // just copy a space
        if(*p == ' ') {
            *op++ = *p++;
            continue;
        }

        // first look for quoted text and copy it across
        // this will also accept a string without the closing quote and it will add the quote in
        if(*p == '"') {
            do {
                *op++ = *p++;
            } while(*p != '"' && *p);
            *op++ = '"';
            if(*p == '"') p++;
            continue;
        }

        // copy anything after a comment (')
        if(*p == '\'') {
            do {
                *op++ = *p++;
            } while(*p);
            continue;
        }

        // check for multiline separator (colon) and replace with a zero char
        if(*p == ':') {
            *op++ = 0;
            p++;
            while(*p == ':') {                                      // insert a space between consecutive colons
#if defined(MCP)
                if(op - output > STRINGSIZE - 5) error("Line is too long");
#endif
                *op++ = ' ';
                *op++ = 0;
                p++;
            }
            firstnonwhite = true;
            continue;
        }

#if defined(MCP)
        // Preserve the member spelling after an array subscript, even if the name is a keyword.
        if(*p == '.' && isnamestart(p[1]) && p > inpbuf && p[-1] == ')') {
            *op++ = *p++;
            do { *op++ = *p++; } while(isnamechar(*p));
            continue;
        }
#endif
        // not white space or string or comment  - try a number
        if(isdigit(*p) || *p == '.') {                              // valid chars at the start of a number
            while(isdigit(*p) || *p == '.' || *p == 'E' || *p == 'e')
                if (*p == 'E' || *p == 'e') {   // check for '+' or '-' as part of the exponent
                    *op++ = *p++;                                   // copy the number
                    if (*p == '+' || *p == '-') {                   // BUGFIX by Gerard Sexton
                        *op++ = *p++;                               // copy the '+' or '-'
                    }
                } else {
                    *op++ = *p++;                                   // copy the number
                }
            firstnonwhite = false;
            continue;
        }

        // not white space or string or comment or number - see if we can find a label or a token identifier
        if(firstnonwhite) {                                         // first entry on the line must be a command
            // these variables are only used in the search for a command code
            char *tp2, *match_p = NULL;
            int match_i = -1, match_l = 0;
            // first test if it is a print shortcut char (?) - this needs special treatment
            if(*p == '?') {
                match_i = GetCommandValue("Print") - C_BASETOKEN;
                if(*++p == ' ') p++;                                // eat a trailing space
                match_p = p;
            } else {
                // now try for a command in the command table
                // this works by scanning the entire table looking for the match with the longest command name
                // this is needed because we need to differentiate between END and END SUB for example.
                // without looking for the longest match we might think that we have a match when we found just END.
                for(i = 0 ; i < CommandTableSize - 1; i++) {
                    tp2 = p;
                    tp = commandtbl[i].name;
                    while(toupper(*tp2) == toupper(*tp) && *tp != 0) {
                        if(*tp == ' ')
                            skipspace(tp2);                         // eat up any extra spaces between keywords
                        else
                            tp2++;
                        tp++;
                        if(*tp == '(') skipspace(tp2);              // eat up space between a keyword and bracket
                    }
                    // we have a match
                    if(*tp == 0 && (!isnamechar(*tp2) || (commandtbl[i].type & T_FUN))) {
                        if(*(tp - 1) != '(' && isnamechar(*tp2)) continue;   // skip if not the function
                        // save the details if it is the longest command found so far
                        if(strlen(commandtbl[i].name) > match_l) {
                            match_p = tp2;
                            match_l = strlen(commandtbl[i].name);
                            match_i = i;
                        }
                    }
                }
            }

#if defined(MCP)
            // These additions can already occur as names in older MCP programs.
            if(match_i >= 0 && (commandtbl[match_i].fptr == cmd_inc ||
                               (commandtbl[match_i].fptr == cmd_name && match_l == 6) ||
                               commandtbl[match_i].fptr == cmd_type ||
                               commandtbl[match_i].fptr == cmd_sort ||
                               commandtbl[match_i].fptr == cmd_long_string ||
                               commandtbl[match_i].fptr == cmd_redim ||
                               commandtbl[match_i].fptr == cmd_chain ||
                               commandtbl[match_i].fptr == cmd_fm)) {
                char *after_name = skipvar(p, true);
                skipspace(after_name);
                if(*after_name == '=' || (labelvalid && *after_name == ':')) match_i = -1;
                else if(commandtbl[match_i].fptr == cmd_type) {
                    char *tail = match_p;
                    skipspace(tail);
                    if(*tail == '(' || *tail == '$' || *tail == '%' || *tail == '!') match_i = -1;
                }
            }
            if(match_i >= 0 && commandtbl[match_i].fptr == cmd_lmid) {
                // LMID starts with a whole-array argument. Ordinary indexed
                // assignments to an existing array named LMID remain valid.
                char *arg = match_p;
                if(isnamestart(*arg)) {
                    while(isnamechar(*arg)) arg++;
                    if(*arg == '$' || *arg == '%' || *arg == '!') arg++;
                    skipspace(arg);
                    if(*arg == '(') {
                        arg++;
                        skipspace(arg);
                        if(*arg == ')') {
                            arg++;
                            skipspace(arg);
                            if(*arg != ',') match_i = -1;
                        } else match_i = -1;
                    } else match_i = -1;
                } else match_i = -1;
            }
#endif
            if(match_i > -1) {
                // we have found a command
                *op++ = match_i + C_BASETOKEN;                      // insert the token found
                p = match_p;                                        // step over the command in the source
                if(match_i + C_BASETOKEN == GetCommandValue("Rem")) // check if it is a REM command
                    while(*p) *op++ = *p++;                         // and in that case just copy everything
                else {
                    if(isalpha(*(p-1)) && *p == ' ')                // if the command is followed by a space
                        p++;                                        // skip over it (llist will restore the space)
                }
                firstnonwhite = false;
                labelvalid = false;                                 // we do not want any labels after this
                continue;
            }

            // next test if it is a label
            if(labelvalid && isnamestart(*p)) {
                for(i = 0, tp = p + 1; i < MAXVARLEN - 1; i++, tp++)
                    if(!isnamechar(*tp)) break;                     // search for the first invalid char
                if(*tp == ':') {                                    // Yes !!  It is a label
                    labelvalid = false;                             // we do not want any more labels
                    *op++ = T_LABEL;                                // insert the token
                    *op++ = tp - p;                                 // insert the length of the label
                    for(i = tp - p; i > 0; i--) *op++ = *p++;       // copy the label
                    p++;                                            // step over the terminating colon
                    continue;
                }
            }
        } else {
            // check to see if it is a function or keyword
            char *tp2 = NULL;
            for(i = 0 ; i < TokenTableSize - 1; i++) {
                tp2 = p;
                tp = tokentbl[i].name;
                // check this entry
                while(toupper(*tp2) == toupper(*tp) && *tp != 0) {
                    tp++; tp2++;
                    if(*tp == '(') skipspace(tp2);
                }
                if(*tp == 0 && (!isnameend(*(tp - 1)) || !isnamechar(*tp2))) break;
            }
            if(i != TokenTableSize - 1) {
                // we have a  match
                i += C_BASETOKEN;
                *op++ = i;                                          // insert the token found
                p = tp2;                                            // and step over it in the source text
//                if(isalpha(*(p-1)) && *p == ' ') {                  // if the token is an alpha string followed by a space
//                    p++;                                            // skip over it (llist will restore the space)
//                }
                if(i == tokenTHEN || i == tokenELSE)
                    firstnonwhite = true;                           // a command is valid after a THEN or ELSE
                else
                    firstnonwhite = false;
                continue;
            }
        }

        // not white space or string or comment or token identifier or number
        // try for a variable name which could be a user defined subroutine or an implied let
        if(isnamestart(*p)) {                                       // valid chars at the start of a variable name
            if(firstnonwhite) {                                     // first entry on the line?
                tp = skipvar(p, true);                              // find the char after the variable
                skipspace(tp);
                if(*tp == '=')                                      // is it an implied let?
                    *op++ = GetCommandValue("Let");                 // find let's token value and copy into memory
                }
            while(isnamechar(*p)) *op++ = *p++;                     // copy the variable name
            firstnonwhite = false;
            labelvalid = false;                                     // we do not want any labels after this
            continue;
        }

        // special case where the character to copy is an opening parenthesis
        // we search back to see if the previous non space char was the end of an identifier and, if it is, we remove any spaces following the identifier
        // this enables the programmer to put spaces after a function name or array identifier without causing a confusing error
        if(*p == '(') {
            tp = op - 1;
            if(*tp == ' ') {
                while(*tp == ' ') tp--;
                if(isnameend(*tp)) op = tp + 1;
            }
        }

        // something else, so just copy the one character
        *op++ = *p++;
       labelvalid = false;                                          // we do not want any labels after this
       firstnonwhite = false;

    }
    // end of loop, trim any trailing blanks (but not part of a line number)
    while(op > output + 3 && *(op - 1) == ' ') *--op = 0;
    // make sure that it is terminated properly
    *op++ = 0;  *op++ = 0;  *op++ = 0;                              // terminate with  zero chars
}

void MIPS16 tokenise(int console) {
    TokeniseTo(console, tknbuf);
}




/********************************************************************************************************************************************
 routines for evaluating expressions
 the main functions are getnumber(), getinteger() and getstring()
********************************************************************************************************************************************/



// A convenient way of evaluating an expression
// it takes two arguments:
//     p = pointer to the expression in memory (leading spaces will be skipped)
//     t = pointer to the type
//         if *t = T_STR or T_NBR or T_INT will throw an error if the result is not the correct type
//         if *t = T_NOTYPE it will not throw an error and will return the type found in *t
// it returns with a void pointer to a float, integer or string depending on the value returned in *t
// this will check that the expression is terminated correctly and throw an error if not
void *DoExpression(char *p, int *t) {
    static MMFLOAT f;
    static MMINT integer;
    static char *s;

    evaluate(p, &f, &integer, &s, t, false);
    if(*t & T_INT) return &integer;
    if(*t & T_NBR) return &f;
    if(*t & T_STR) return s;

    error("Internal fault (sorry)");
    return NULL;                                                    // to keep the compiler happy
}



// evaluate an expression.  p points to the start of the expression in memory
// returns either the float or string in the pointer arguments
// *t points to an integer which holds the type of variable we are looking for
//  if *t = T_STR or T_NBR or T_INT will throw an error if the result is not the correct type
//  if *t = T_NOTYPE it will not throw an error and will return the type found in *t
// this will check that the expression is terminated correctly and throw an error if not.  flags & E_NOERROR will suppress that check
char *evaluate(char *p, MMFLOAT *fa, MMINT *ia, char **sa, int *ta, int flags) {
    int t = *ta;
    char *s;
#if defined(MCP) && defined(MCP_BYTECODE)
    char *end = McpBytecodeExpression(p, 0, fa, ia, ta);
    if (end) {
        *sa = NULL;
        return end;
    }
    p = McpVmEvaluate(p, fa, ia, &s, &t);
#else
    int o;
    p = getvalue(p, fa, ia, &s, &o, &t);                            // get the left hand side of the expression, the operator is returned in o
    while(o != E_END) p = doexpr(p, fa, ia, &s, &o, &t);            // get the right hand side of the expression and evaluate the operator in o
#endif

    // check that the types match and convert them if we can
    if((*ta & T_NBR || *ta & T_INT) && t & T_STR) error("Expected a number");
    if(*ta & T_STR && (t & T_NBR || t & T_INT)) error("Expected a string");
    if((*ta & T_NBR) && (t & T_INT)) *fa = *ia;
    if((*ta & T_INT) && (t & T_NBR)) *ia = FloatToInteger(*fa);
    *ta = t;
    *sa = s;

    // check that the expression is terminated correctly
    if(!(flags & E_NOERROR)) {
        skipspace(p);
        if(!(*p == 0 || *p == ',' || *p == ')' || *p == '\''))  error("Expression syntax");
    }
    return p;
}


// evaluate an expression to get a number
MMFLOAT getnumber(char *p) {
    int t = T_NBR;
    MMFLOAT f;
    MMINT integer;
    char *s;

    evaluate(p, &f, &integer, &s, &t, false);
    if(t & T_INT) return (MMFLOAT)integer;
    return f;
}


// evaluate an expression and return a 64 bit integer
MMINT getinteger(char *p) {
    int t = T_INT;
    MMFLOAT f;
    MMINT integer;
    char *s;

    evaluate(p, &f, &integer, &s, &t, false);
    if(t & T_NBR) return FloatToInteger(f);
    return integer;
}



// evaluate an expression and return an integer
// this will throw an error is the integer is outside a specified range
// this will correctly round the number if it is a fraction of an integer
int getint(char *p, int min, int max) {
    MMINT i;
    i = getinteger(p);
    if(i < min || i > max) error("% is invalid (valid is % to %)", (int)i, min, max);
    return i;
}



// evaluate an expression to get a string
char *getstring(char *p) {
    int t = T_STR;
    MMFLOAT f;
    MMINT integer;
    char *s;

    evaluate(p, &f, &integer, &s, &t, false);
    return s;
}



// evaluate an expression to get a string using the C style for a string
// as against the MMBasic style returned by getstring()
char *getCstring(char *p) {
    char *tp;
    tp = GetTempStrMemory();                                        // this will last for the life of the command
    Mstrcpy(tp, getstring(p));                                      // get the string and save in a temp place
    MtoC(tp);                                                       // convert to a C style string
    return tp;
}



// recursively evaluate an expression observing the rules of operator precedence
char *doexpr(char *p, MMFLOAT *fa, MMINT *ia, char **sa, int *oo, int *ta) {
    MMFLOAT fa1, fa2;
    MMINT ia1, ia2;
    int o1, o2;
    int t1, t2;
    char *sa1, *sa2;

    TestStackOverflow();                                            // throw an error if we have overflowed the PIC32's stack

    fa1 = *fa;
    ia1 = *ia;
    sa1 = *sa;
    t1 = TypeMask(*ta);
    o1 = *oo;
    p = getvalue(p, &fa2, &ia2, &sa2, &o2, &t2);
    while(1) {
        if(o2 == E_END || tokentbl[o1].precedence <= tokentbl[o2].precedence) {
            if((t1 & T_STR) != (t2 & T_STR)) error("Incompatible types in expression");
            targ = tokentbl[o1].type & (T_NBR | T_INT);
            if(targ == T_NBR) {                                     // if the operator does not work with ints convert the args to floats
                if(t1 & T_INT) { fa1 = ia1; t1 = T_NBR; }           // at this time the only example of this is op_div (/)
                if(t2 & T_INT) { fa2 = ia2; t2 = T_NBR; }
            }
            if(targ == T_INT) {                                     // if the operator does not work with floats convert the args to ints
                if(t1 & T_NBR) { ia1 = FloatToInteger(fa1); t1 = T_INT; }
                if(t2 & T_NBR) { ia2 = FloatToInteger(fa2); t2 = T_INT; }
            }
            if(targ == (T_NBR | T_INT)) {                               // if the operator will work with both floats and ints
                if(t1 & T_NBR && t2 & T_INT) { fa2 = ia2; t2 = T_NBR; } // if one arg is float convert the other to a float
                if(t1 & T_INT && t2 & T_NBR) { fa1 = ia1; t1 = T_NBR; }
            }
            if(!(tokentbl[o1].type & T_OPER) || !(tokentbl[o1].type & t1)) {
                error("Invalid operator");
            }
            farg1 = fa1; farg2 = fa2;                               // setup the float args (incase it is a float)
            sarg1 = sa1; sarg2 = sa2;                               // ditto string args
            iarg1 = ia1; iarg2 = ia2;                               // ditto integer args
            targ = t1;                                              // this is what both args are
            tokentbl[o1].fptr();                                    // call the operator function
            *fa = fret;
            *ia = iret;
            *sa = sret;
            *oo = o2;
            *ta = targ;
            return p;
        }
        // the next operator has a higher precedence, recursive call to evaluate it
        else
            p = doexpr(p, &fa2, &ia2, &sa2, &o2, &t2);
    }
}

#if defined(MCP)
enum McpIntegerStatus McpDecodeBasedInteger(char **p, MMINT *result) {
    char *text = *p + 1;
    int shift;
    switch(toupper(*text++)) {
        case 'H': shift = 4; break;
        case 'O': shift = 3; break;
        case 'B': shift = 1; break;
        default: return MCP_INTEGER_PREFIX;
    }
    MMUINT bits = 0;
    while(isxdigit(*text)) {
        int ch = toupper(*text);
        unsigned digit = ch >= 'A' ? ch - 'A' + 10 : ch - '0';
        if(digit >= (1u << shift)) break;
        if(bits > (UINT32_MAX >> shift)) return MCP_INTEGER_RANGE;
        bits = (bits << shift) | digit;
        text++;
    }
    *p = text;
    *result = (MMINT)bits;
    return MCP_INTEGER_OK;
}

MMINT McpParseBasedInteger(char **p) {
    MMINT result = 0;
    enum McpIntegerStatus status = McpDecodeBasedInteger(p, &result);
    if(status != MCP_INTEGER_OK) error(status == MCP_INTEGER_PREFIX ? "Type prefix" : "Number too large");
    return result;
}

static bool decimal_operand(char *p) {
    skipspace(p);
    return isdigit(*p) || *p == '.';
}
#endif

// get a value, either from a constant, function or variable
// also returns the next operator to the right of the value or E_END if no operator
char *getvalue(char *p, MMFLOAT *fa, MMINT *ia, char **sa, int *oo, int *ta) {
    MMFLOAT f = 0;
    MMINT integer = 0;
    char *s = NULL;
    int t = T_NOTYPE;
    char *tp, *p1, *p2;
    int i;

    TestStackOverflow();                                            // throw an error if we have overflowed the PIC32's stack

    skipspace(p);

    // special processing for the NOT operator
    // just get the next value and invert its logical value
    if(tokenfunction(*p) == op_not) {
        int ro;
        p++; t = T_NOTYPE;
        p = getvalue(p, &f, &integer, &s, &ro, &t);                     // get the next value
        if(t &T_NBR)
            f = (MMFLOAT)((f != 0)?0:1);                            // invert the value returned
        else if(t & T_INT)
            integer = ((integer != 0)?0:1);
       else
            error("Expected a number");
        skipspace(p);
        *fa = f;                                                    // save what we have
        *ia = integer;
        *sa = s;
        *ta = t;
        *oo = ro;
        return p;                                                   // return straight away as we already have the next operator
    }

    // A signed decimal literal is parsed together with its sign on MCP.
    // For other operands, evaluate the value first and then negate it.
#if defined(MCP)
    if(tokenfunction(*p) == op_subtract && !decimal_operand(p + 1)) {
#else
    if(tokenfunction(*p) == op_subtract) {
#endif
        int ro;
        p++; t = T_NOTYPE;
        p = getvalue(p, &f, &integer, &s, &ro, &t);                     // get the next value
        if(t & T_NBR)
            f = -f;                                                 // negate the MMFLOAT returned
        else if(t & T_INT)
            integer = (MMINT)(0 - (MMUINT)integer);                          // negate with the native integer width
       else
            error("Expected a number");
        skipspace(p);
        *fa = f;                                                    // save what we have
        *ia = integer;
        *sa = s;
        *ta = t;
        *oo = ro;
        return p;                                                   // return straight away as we already have the next operator
    }

    // if a function execute it and save the result
    if(tokentype(*p) & (T_FUN | T_FNA)) {
        int tmp;
        tp = p;
        // if it is a function with arguments we need to locate the closing bracket and copy the argument to
        // a temporary variable so that functions like getarg() will work.
        if(tokentype(*p) & T_FUN) {
            p1 = p + 1;
            p = getclosebracket(p);                                 // find the closing bracket
            p2 = ep = GetTempStrMemory();                           // this will last for the life of the command
            while(p1 != p) *p2++ = *p1++;
        }
        p++;                                                        // point to after the function (without argument) or after the closing bracket
        tmp = targ = TypeMask(tokentype(*tp));                      // set the type of the function (which might need to know this)
        tokenfunction(*tp)();                                       // execute the function
        if((tmp & targ) == 0) error("Internal fault (sorry)");      // as a safety check the function must return a type the same as set in the header
        t = targ;                                                   // save the type of the function
        f = fret; integer = iret; s = sret;                             // save the result
    }
    // if opening bracket then first evaluate the contents of the bracket
    else if(*p == '(') {
        p++;                                                        // step over the bracket
        p = evaluate(p, &f, &integer, &s, &t, true);                    // recursively get the contents
        if(*p != ')') error("No closing bracket");
        ++p;                                                        // step over the closing bracket
    }
    // if it is a variable or a defined function, find it and get its value
    else if(isnamestart(*p)) {
        // first check if it is terminated with a bracket
#if defined(MCP)
        char *name_end = variable_name_end(p + 1);
        tp = name_end;
#else
        tp = p + 1;
        while(isnamechar(*tp)) tp++;                                // search for the end of the identifier
#endif
        if(*tp == '$' || *tp == '%' || *tp == '!') tp++;
        i = -1;
        if(*tp == '(') i = FindSubFun(p, 1);                        // if terminated with a bracket it could be a function
        if(i >= 0) {                                                // >= 0 means it is a user defined function
            char *SaveCurrentLinePtr = CurrentLinePtr;              // in case the code in DefinedSubFun messes with this
            DefinedSubFun(true, p, i, &f, &integer, &s, &t);
            CurrentLinePtr = SaveCurrentLinePtr;
#if defined(MCP)
            p = getclosebracket(tp) + 1;
            if(*p == '.') error("Assign a structure result before selecting a member");
#endif
        } else {
#if defined(MCP)
            s = find_mcp_variable(p, V_FIND, name_end);
#else
            s = (char *)findvar(p, V_FIND);
#endif
            t = TypeMask(FoundType);
            if(t & T_NBR) f = (*(MMFLOAT *)s);
            if(t & T_INT) integer = (*(MMINT *)s);
#if defined(MCP)
            p = *tp == '(' || *tp == '.' || *tp == ' ' ? skipvar(p, false) : tp;
#endif
        }
#if !defined(MCP)
        p = skipvar(p, false);
#endif
    }
    // if it is a string constant, return a pointer to that.  Note: tokenise() guarantees that strings end with a quote
    else if(*p == '"') {
        p++;                                                        // step over the quote
        p1 = s = GetTempStrMemory();                                // this will last for the life of the command
        tp = strchr(p, '"');
        while(p != tp) *p1++ = *p++;
        p++;
        CtoM(s);                                                    // convert to a MMBasic string
        t = T_STR;
    }
    // if it is a numeric constant starting with the & character then get its base and convert to an integer
    else if(*p == '&') {
#if defined(MCP)
        integer = McpParseBasedInteger(&p);
#else
        p++; integer = 0;
        switch(toupper(*p++)) {
            case 'H':   while(isxdigit(*p)) {
                            integer = (integer << 4) | ((toupper(*p) >= 'A') ? toupper(*p) - 'A' + 10 : *p - '0');
                            p++;
                        } break;
            case 'O':   while(*p >= '0' && *p <= '7') {
                            integer = (integer << 3) | (*p++ - '0');
                        } break;
            case 'B':   while(*p == '0' || *p == '1') {
                            integer = (integer << 1) | (*p++ - '0');
                        } break;
            default:    error("Type prefix");
        }
#endif
        t = T_INT;
    }
    // is it an ordinary numeric constant?  get its value if yes
    // a leading + or - might have been converted to a token so we need to check for them also
    else if(isdigit(*p) || *p == '+' || (tokenfunction(*p) == op_subtract) || *p == '-' || (tokenfunction(*p) == op_add) || *p == '+' || *p == '.') {
        char ts[21], *tsp;
        int is_integer = true;
        tsp = ts;

        // copy the first digit of the string to a temporary place
        if(tokenfunction(*p) == op_add) {
            *tsp++ = '+'; p++;
        } else if(tokenfunction(*p) == op_subtract) {
            *tsp++ = '-'; p++;
#if defined(MCP)
            skipspace(p);
#endif
        } else {
            if(*p == '.') is_integer = false;
            *tsp++ = *p++;
        }

        // now concatenate the remaining digits
        while(((*p >= '0' && *p <= '9') || toupper(*p) == 'E' || *p == '-' || *p == '+' || *p == '.') && (tsp - ts) < 20) {
            if(toupper(*p) == 'E' || *p == '.') is_integer = false;
            *tsp++ = *p++;                                          // copy the string to a temporary place
        }
        *tsp = 0;                                                   // terminate it
        if(is_integer) {
#if defined(MCP)
            errno = 0;
            integer = strtol(ts, &tsp, 10);
            if(errno == ERANGE) error("Number too large");
#else
            integer = strtoll(ts, &tsp, 10);
#endif
            t = T_INT;
        } else {
#if defined(MCP)
            f = McpParseFloat(ts, &tsp);
#else
            f = (MMFLOAT)strtod(ts, &tsp);
#endif
            t = T_NBR;
        }
    }
    else
        error("Syntax");

    skipspace(p);
    *fa = f;                                                        // save what we have
    *ia = integer;
    *sa = s;
    *ta = t;

    // get the next operator, if there is not an operator set the operator to end of expression (E_END)
    if(tokentype(*p) & T_OPER)
        *oo = *p++ - C_BASETOKEN;
    else
        *oo = E_END;

    return p;
}

// search through program memory looking for a line number. Stops when it has a matching or larger number
// returns a pointer to the T_NEWLINE token or a pointer to the two zero characters representing the end of the program
char *findline(int nbr, int mustfind) {
    char *p;
    int i;

    if(CurrentLinePtr >= (char *)ProgMemory + Option.ProgFlashSize)
        p = ProgMemory + Option.ProgFlashSize;
    else
        p = ProgMemory;
    while(1) {
        if(p[0] == 0 && p[1] == 0) {
            i = MAXLINENBR;
            break;
        }

        if(p[0] == T_NEWLINE) {
            p++;
            continue;
        }

        if(p[0] == T_LINENBR) {
            i = (p[1] << 8) | p[2];
            if(mustfind) {
                if(i == nbr) break;
            } else {
                if(i >= nbr) break;
            }
            p += 3;
            continue;
        }

        if(p[0] == T_LABEL) {
            p += p[1] + 2;
            continue;
        }

        p++;
    }
    if(mustfind && i != nbr)
        error("Line number");
    return p;
}


// search through program memory looking for a label.
// returns a pointer to the T_NEWLINE token or throws an error if not found
// non cached version
char *findlabel(char *labelptr) {
    char *p, *lastp = ProgMemory + 1;
    int i;
    char label[MAXVARLEN + 1];

    // first, just exit we have a NULL argument
    if(labelptr == NULL) return NULL;

    // convert the label to the token format and load into label[]
    // this assumes that the first character has already been verified as a valid label character
    label[1] = *labelptr++;
    for(i = 2; ; i++) {
        if(!isnamechar(*labelptr)) break;                           // the end of the label
        if(i > MAXVARLEN ) error("Label too long");                 // too long, not a correctly formed label
        label[i] = *labelptr++;
    }
    label[0] = i - 1;                                               // the length byte

    // point to the main program memory or the library
    if(CurrentLinePtr >= (char *)ProgMemory + Option.ProgFlashSize)
        p = ProgMemory + Option.ProgFlashSize;
    else {
        p = ProgMemory;
    }

    // now do the search
    while(1) {
        if(p[0] == 0 && p[1] == 0)                                  // end of the program
            error("Cannot find label");

        if(p[0] == T_NEWLINE) {
            lastp = p;                                              // save in case this is the right line
            p++;                                                    // and step over the line number
            continue;
        }

        if(p[0] == T_LINENBR) {
            p += 3;                                                 // and step over the line number
            continue;
        }

        if(p[0] == T_LABEL) {
            p++;                                                    // point to the length of the label
            if(mem_equal(p, label, label[0] + 1))                   // compare the strings including the length byte
                return lastp;                                       // and if successful return pointing to the beginning of the line
            p += p[0] + 1;                                          // still looking! skip over the label
            continue;
        }

        p++;
    }
}



// returns true if 'line' is a valid line in the program
int IsValidLine(int nbr) {
    char *p;
    p = findline(nbr, false);
    if(*p == T_NEWLINE) p++;
    if(*p == T_LINENBR) {
        if(((p[1] << 8) | p[2]) == nbr) return true;
    }
    return false;
}


// count the number of lines up to and including the line pointed to by the argument
// used for error reporting in programs that do not use line numbers
int MIPS16 CountLines(char *target) {
    char *p;
    int cnt;

    p = ProgMemory;
    cnt = 0;

    while(1) {
        if(*p == 0xff || (p[0] == 0 && p[1] == 0))                  // end of the program
            return cnt;

        if(*p == T_NEWLINE) {
            p++;                                                 // and step over the line number
            cnt++;
            if(p >= target) return cnt;
            continue;
        }

        if(*p == T_LINENBR) {
            p += 3;                                                 // and step over the line number
            continue;
        }

        if(*p == T_LABEL) {
            p += p[0] + 2;                                          // still looking! skip over the label
            continue;
        }

        if(p++ > target) return cnt;

    }
}



/********************************************************************************************************************************************
routines for storing and manipulating variables
********************************************************************************************************************************************/


// find or create a variable
// the action parameter can be the following (these can be ORed together)
// - V_FIND    a straight forward find, if the variable is not found it is created and set to zero
// - V_NOFIND_ERR    throw an error if not found
// - V_NOFIND_NULL   return a null pointer if not found
// - V_DIM_VAR    dimension an array
// - V_LOCAL   create a local variable
//
// there are four types of variable:
//  - T_NOTYPE a free slot that was used but is now free for reuse
//  - T_STR string variable
//  - T_NBR holds a float
//  - T_INT integer variable
//
// A variable can have a number of characteristics
//  - T_PTR the variable points to another variable's data
//  - T_IMPLIED  the variables type does not have to be specified with a suffix
//  - T_CONST the contents of this variable cannot be changed
//  - T_FUNCT this variable represents the return value from a function
//
// storage of the variable's data:
//      if it is type T_NBR or T_INT the value is held in the variable slot
//      for T_STR a block of memory of MAXSTRLEN size (or size determined by the LENGTH keyword) will be malloc'ed and the pointer stored in the variable slot.
#if defined(MCP)
// Index live slots by the first four bytes of their padded, uppercase names.
// Links hold slot numbers plus one so zero can mark the end of a bucket.
enum { VARIABLE_BUCKETS = 256, MCP_LOCAL_LEVELS = 64 };
static uint16_t variable_head[VARIABLE_BUCKETS], variable_next[MAXVARS];
static uint32_t live_variables[(MAXVARS + 31) / 32];
static uint16_t local_var_head[MCP_LOCAL_LEVELS], local_var_next[MAXVARS];
static int max_local_level;
static int local_var_overflow;

static int highest_free_variable(void)
{
    if (!varcnt) return 0;
    unsigned last = varcnt - 1;
    unsigned word = last / 32;
    uint32_t available = ~live_variables[word] & (UINT32_MAX >> (31 - last % 32));
    for (;;) {
        if (available) return word * 32 + 31 - __builtin_clz(available);
        if (!word) return varcnt;
        available = ~live_variables[--word];
    }
}

static unsigned variable_bucket(uint32_t prefix)
{
    prefix ^= prefix >> 13;
    return (prefix ^ (prefix >> 8) ^ (prefix >> 16)) & (VARIABLE_BUCKETS - 1);
}

static void lookup_variable(const char *name, int namelen, uint32_t prefix, unsigned bucket,
                            int *local, int *global)
{
    for (unsigned link = variable_head[bucket]; link; link = variable_next[link - 1]) {
        const struct s_vartbl *candidate = &vartbl[link - 1];
        if (candidate->level && candidate->level != LocalIndex) continue;
        uint32_t candidate_prefix;
        memcpy(&candidate_prefix, candidate->name, sizeof(candidate_prefix));
        if (prefix != candidate_prefix ||
            (namelen > 4 && memcmp(name + 4, candidate->name + 4, namelen - 4)) ||
            (namelen < MAXVARLEN && candidate->name[namelen])) continue;
        if (candidate->level == LocalIndex) {
            *local = link - 1;
            break;
        }
        *global = link - 1;
    }
}

#if defined(MCP_BYTECODE)
uint32_t McpVariableVersions[VARIABLE_BUCKETS];
uint32_t McpGlobalVersions[VARIABLE_BUCKETS];
uint32_t McpGlobalEpoch = 1;

unsigned McpVariableBucket(const char *name, unsigned length)
{
    unsigned char bytes[sizeof(uint32_t)] = {0};
    for (unsigned i = 0; i < length && i < sizeof(bytes); i++)
        bytes[i] = variable_name_upper[(unsigned char)name[i]];
    uint32_t prefix;
    memcpy(&prefix, bytes, sizeof(prefix));
    return variable_bucket(prefix);
}

int McpFindVariableSlot(const char *name, unsigned bucket)
{
    const char *end = name + 1;
    while (isalnum((unsigned char)*end) || *end == '_') end++;
    unsigned length = end - name;
    char upper[MAXVARLEN];
    memset(upper, 0, sizeof(uint32_t));
    for (unsigned i = 0; i < length; i++)
        upper[i] = variable_name_upper[(unsigned char)name[i]];
    uint32_t prefix;
    memcpy(&prefix, upper, sizeof(prefix));
    int local = -1, global = -1;
    lookup_variable(upper, length, prefix, bucket, &local, &global);
    return local >= 0 ? local : global;
}

void *McpFindOrCreateFastVar(McpVmVar *v, int is_write, int is_create, int expected_type)
{
    const char *upper_name = McpAot.var_names + v->name_off;
    uint32_t prefix = 0;
    unsigned len = v->name_len;
    memcpy(&prefix, upper_name, len < 4 ? len : 4);
    int local = -1, global = -1;
    lookup_variable(upper_name, (int)len, prefix, v->bucket, &local, &global);
    int slot = (v->flags & VM_VAR_GLOBAL)
        ? ((LocalIndex == 0) ? local : global)
        : (local >= 0 ? local : global);
    if (slot < 0) {
        if (!is_create && OptionExplicit) error("$ not declared", upper_name);
        if (v->flags & VM_VAR_IS_ARRAY) error("Array not dimensioned");
        char buf[MAXVARLEN + 4];
        memcpy(buf, upper_name, len);
        if (expected_type == T_INT) buf[len++] = '%';
        else if (expected_type == T_NBR) buf[len++] = '!';
        else if (expected_type == T_STR) buf[len++] = '$';
        buf[len] = 0;
        int saved_local = LocalIndex;
        if (v->flags & VM_VAR_GLOBAL) LocalIndex = 0;
        findvar(buf, V_FIND);
        LocalIndex = saved_local;
        slot = VarIndex;
    }
    struct s_vartbl *var = &vartbl[slot];
    if ((var->type & T_CONST) && is_write) error("Cannot change a constant");
    v->slot = (uint16_t)slot;
    v->resolved_type = (uint8_t)TypeMask(var->type);
    v->max_len = var->size;
    memcpy(v->dims, var->dims, sizeof(v->dims));
    int nd = 0;
    while (nd < MAXDIM && ArrayHasDimension(var->dims[nd])) nd++;
    v->ndims = (uint8_t)nd;
    if (nd >= 1) v->dim0_span = ArrayBound(var->dims[0]) - OptionBase;
    if (nd >= 2) v->stride1 = ArrayBound(var->dims[1]) + 1 - OptionBase;
    if (var->record_type) v->elem_size = (uint16_t)McpRecordSize(var->record_type);
    else if (var->type & T_STR) v->elem_size = (uint16_t)(var->size + 1u);
    else v->elem_size = 4u;
    if ((var->type & (T_STR | T_RECORD)) || ArrayHasDimension(var->dims[0])) {
        v->ptr = &var->val.s;
        v->data_ptr = var->val.s;
    } else if (var->type & T_PTR) {
        v->ptr = var->val.s;
        v->data_ptr = var->val.s;
    } else {
        v->ptr = &var->val;
        v->data_ptr = &var->val;
    }
    v->epoch = (v->flags & VM_VAR_GLOBAL) ? McpGlobalEpoch : 0;
    return v->ptr;
}
#endif

static void index_variable(int slot, unsigned bucket)
{
    uint16_t *link = &variable_head[bucket];
    // Keep the same slot order as the interpreter's original table search.
    while (*link && *link < slot + 1) link = &variable_next[*link - 1];
    variable_next[slot] = *link;
    *link = slot + 1;
    live_variables[slot / 32] |= UINT32_C(1) << (slot % 32);
    if (vartbl[slot].level > 0) {
        int lv = vartbl[slot].level;
        if (lv < MCP_LOCAL_LEVELS) {
            local_var_next[slot] = local_var_head[lv];
            local_var_head[lv] = slot + 1;
            if (lv > max_local_level) max_local_level = lv;
        } else {
            local_var_overflow++;
        }
    }
#if defined(MCP_BYTECODE)
    if (++McpVariableVersions[bucket] == 0) McpClearBytecode();
    if (vartbl[slot].level == 0) {
        McpGlobalVersions[bucket]++;
        McpGlobalEpoch++;
    }
#endif
}

void McpUnindexVariable(int slot)
{
    uint32_t prefix;
    memcpy(&prefix, vartbl[slot].name, sizeof(prefix));
    unsigned bucket = variable_bucket(prefix);
    uint16_t *link = &variable_head[bucket];
    while (*link && *link != slot + 1) link = &variable_next[*link - 1];
    if (*link) {
        *link = variable_next[slot];
        live_variables[slot / 32] &= ~(UINT32_C(1) << (slot % 32));
        if (vartbl[slot].level > 0) {
            int lv = vartbl[slot].level;
            if (lv < MCP_LOCAL_LEVELS) {
                uint16_t *ll = &local_var_head[lv];
                while (*ll && *ll != slot + 1) ll = &local_var_next[*ll - 1];
                if (*ll) *ll = local_var_next[slot];
                local_var_next[slot] = 0;
            } else if (local_var_overflow > 0) {
                local_var_overflow--;
            }
        }
#if defined(MCP_BYTECODE)
        if (++McpVariableVersions[bucket] == 0) McpClearBytecode();
        if (vartbl[slot].level == 0) {
            McpGlobalVersions[bucket]++;
            McpGlobalEpoch++;
        }
#endif
    }
}

static void *find_base_variable(char *p, char *name_end, int action, int record_type)
#else
void *findvar(char *p, int action)
#endif
{
    char name[MAXVARLEN + 1];
    int i, j, size, ifree, nbr, vtype, vindex, namelen, tmp;
    char *s, *x;
#if !defined(MCP)
    void *mptr;
#endif
    int dim[MAXDIM], dnbr;

    TestStackOverflow();                                            // test if we have overflowed the PIC32's stack

    vtype = dnbr = 0;
#if defined(MCP)
    namelen = name_end - p;
    if(namelen > MAXVARLEN) error("Variable name too long");
    if(*name_end == '.') error("Dots separate structure members");
    // The bucket key uses a zero-padded four-byte prefix.
    memset(name, 0, sizeof(uint32_t));
    s = name;
    while(p != name_end) *s++ = variable_name_upper[(unsigned char)*p++];
#else
    // first zero the array used for holding the dimension values
    for(i = 0; i < MAXDIM; i++) dim[i] = 0;
    // check the first char for a legal variable name
    skipspace(p);
    if(!isnamestart(*p)) error("Variable name");

    // copy the variable name into name
    s = name; namelen = 0;
    do {
        *s++ = toupper(*p++);
        if(++namelen > MAXVARLEN) error("Variable name too long");
    } while(isnamechar(*p));

    // make sure there are multiple of 4 bytes with valid name or set to 0
    while(namelen % 4) {
        *s++=0;
        namelen++;
    }
#endif

    // check the terminating char and set the type
    if(*p == '$') {
        if((action & T_IMPLIED) && !(action & T_STR)) error("Conflicting variable type");
        vtype = T_STR;
        p++;
    } else if(*p == '%') {
        if((action & T_IMPLIED) && !(action & T_INT)) error("Conflicting variable type");
        vtype = T_INT;
        p++;
    } else if(*p == '!') {
        if((action & T_IMPLIED) && !(action & T_NBR)) error("Conflicting variable type");
        vtype = T_NBR;
        p++;
#if defined(MCP)
    } else if(record_type) {
        vtype = T_RECORD;
#endif
    } else if((action & V_DIM_VAR) && DefaultType == T_NOTYPE && !(action & T_IMPLIED))
        error("Variable type not specified");
    else
        vtype = 0;

#if defined(MCP)
    if(record_type && vtype != T_RECORD) error("A structure variable cannot have a type suffix");
#endif
    // check if this is an array
    if(*p == '(') {
#if defined(MCP)
        if((action & V_DIM_VAR) && getclosebracket(p)[1] == '.')
            error("Dots separate structure members");
#endif
        char *pp = p + 1;
        skipspace(pp);
        if(action & V_EMPTY_OK && *pp == ')')                       // if this is an empty array.  eg  ()
            dnbr = -1;                                              // flag this
        else {                                                      // else, get the dimensions
            // start a new block - getargs macro must be the first executable stmt in a block
            // split the argument into individual elements
            // find the value of each dimension and store in dims[]
            // the bracket in "(," is a signal to getargs that the list is in brackets
            getargs(&p, MAXDIM * 2, "(,");
            if((argc & 0x01) == 0) error("Dimensions");
            dnbr = argc/2 + 1;
            if(dnbr > MAXDIM) error("Dimensions");
            for(i = 0; i < argc; i += 2) {
                MMFLOAT f;
                MMINT in;
                char *s;
                int targ = T_NOTYPE;
                evaluate(argv[i], &f, &in, &s, &targ, false);       // get the value and type of the argument
#if defined(MCP)
                if(targ == T_STR) error("Dimensions");
#else
                if(targ == T_STR) dnbr = MAXDIM;                    // force an error to be thrown later (with the correct message)
#endif
                if(targ == T_NBR) in = FloatToInt32(f);
#if defined(MCP)
                if(in > 32767 || in < OptionBase) error("Dimensions");
#endif
                dim[i/2] = in;
                if(dim[i/2] < OptionBase) error("Dimensions");
            }
        }
    }
    *s = 0;                                                         // terminate the new variable name

    // we now have the variable name and, if it is an array, the parameters
    // search the table looking for a match
    // we exit the search with:  i  being the index of the variable and  tmp  the index if we are in a sub/fun (otherwise -1)
    //
    // If we ARE NOT in a sub/fun  i < varcnt    means that a previously created variable was found
    //                             i >= varcnt   means that no matching variable was found
    //                             tmp           will always be -1
    //
    // If we ARE in a sub/fun      tmp           will be the index of a matching global variable (or -1 if no global found)
    //                             i < varcnt    means that a local variable was found
    //                             i >= varcnt   a local variable was not found (in that case check tmp which might have the index of a global)
    //
    // In either case              ifree         will contain the index of a free slot which can be used if we need to create the variable

#if defined(MCP)
    uint32_t prefix;
    memcpy(&prefix, name, sizeof(prefix));
    unsigned bucket = variable_bucket(prefix);
    i = varcnt;
    tmp = -1;
    lookup_variable(name, namelen, prefix, bucket, &i, &tmp);
#else
    ifree = varcnt;
    for(tmp = -1, i = 0; i < varcnt; i++) {
        if(vartbl[i].type == T_NOTYPE)
            ifree = i;
        else {
//            if(*name != *vartbl[i].name) continue;                // preliminary quick check
//            s = name;  x = vartbl[i].name; j = namelen;
//            while(j > 0 && *s == *x) {                            // compare each letter
//                j--; s++; x++;
//            }
//            if(j == 0 && (*x == 0 || namelen == MAXVARLEN)) {     // found a matching name
            unsigned int *ip, *tp;
            ip=(unsigned int *)name;
            tp=(unsigned int *)vartbl[i].name;
            if(*ip++ != *tp++) continue;                            // preliminary quick check on first 4 chars
            j = namelen-4;
            while(j > 0 && *ip == *tp) {                            // compare 4 chars at a time
                j-=4; ip++; tp++;
            }
            if(j == 0 && (*(char *)tp == 0 || namelen == MAXVARLEN)) {       // found a matching name
                if(vartbl[i].level == 0)                            // if it is a global
                    if(LocalIndex == 0)                             // if we are NOT in a subroutine
                        break;                                      // exit with the index
                    else
                        tmp = i;                                    // otherwise just remember the index
                else                                                // else we are in a subroutine or function
                    if(vartbl[i].level == LocalIndex)               // and if the level match
                        break;                                      // just exit with the index
            }
        }
    }

#endif

    if(action & V_LOCAL) {
        // if we declared the variable as LOCAL within a sub/fun and an existing local was found
        if(i < varcnt) error("$ already declared", name);
    } else if(action & V_DIM_VAR) {
        // if are using DIM to declare a global variable and an existing global variable was found
        if(i < varcnt || tmp >= 0) error("$ already declared", name);
    } else
        // we are not declaring the variable
        // if the variable was not found and there is a global - we must be in a sub so use the global
        if(i >= varcnt && tmp >= 0) i = tmp;                        // use the global if it was found and a local was not


    // if we found an existing and matching variable
    // set the global VarIndex indicating the index in the table
    if(i < varcnt && *vartbl[i].name != 0) {
        VarIndex = vindex = i;

        // check that the dimensions match
        for(i = 0; i < MAXDIM && vartbl[vindex].dims[i] != 0; i++);
        if(dnbr == -1) {
            if(i == 0) error("Array dimensions");
        } else {
            if(i != dnbr) error("Array dimensions");
        }

#if defined(MCP)
        FoundArray = dnbr == -1;
        if(vartbl[vindex].type & T_RECORD) {
            if(!(action & V_RECORD_OK) || vtype & (T_INT | T_NBR | T_STR))
                error("Expected a structure member");
            if(record_type && vartbl[vindex].record_type != record_type)
                error("Structure types must match");
        } else
#endif
        if(vtype == 0) {
            if(!(vartbl[vindex].type & (DefaultType | T_IMPLIED))) error("$ already declared", name);
        } else {
            if(!(vartbl[vindex].type & vtype)) error("$ already declared", name);
        }

        // if it is a non arrayed variable or an empty array it is easy, just calculate and return a pointer to the value
        if(dnbr == -1 || vartbl[vindex].dims[0] == 0) {
            if(dnbr == -1 || vartbl[vindex].type & (T_PTR | T_STR
#if defined(MCP)
                                                   | T_RECORD
#endif
                                                   ))
                return vartbl[vindex].val.s;                        // if it is a string or pointer just return the pointer to the data
            else
                if(vartbl[vindex].type & (T_INT))
                    return &(vartbl[vindex].val.i);                 // must be an integer, point to its value
                else
                    return &(vartbl[vindex].val.f);                 // must be a straight number (float), point to its value
         }

        // if we reached this point it must be a reference to an existing array
        // check that we are not using DIM and that all parameters are within the dimensions
        if(action & V_DIM_VAR) error("Cannot re dimension array");
        for(i = 0; i < dnbr; i++) {
            if(dim[i] > ArrayBound(vartbl[vindex].dims[i]) || dim[i] < OptionBase)
                error("Index out of bounds");
        }

        // then calculate the index into the array.  Bug fix by Gerard Sexton.
        nbr = dim[0] - OptionBase;
        j = 1;
        for(i = 1; i < dnbr; i++) {
            j *= ArrayExtent(vartbl[vindex].dims[i - 1]);
            nbr += (dim[i] - OptionBase) * j;
        }
        // finally return a pointer to the value
#if defined(MCP)
        if(vartbl[vindex].type & T_RECORD)
            return vartbl[vindex].val.s + nbr * McpRecordSize(vartbl[vindex].record_type);
#endif
        if(vartbl[vindex].type & T_NBR)
            return vartbl[vindex].val.s + (nbr * sizeof(MMFLOAT));
        else
            if(vartbl[vindex].type & T_INT)
                return vartbl[vindex].val.s + (nbr * sizeof(MMINT));
            else
                return vartbl[vindex].val.s + (nbr * (vartbl[vindex].size + 1));
    }

    // we reached this point if no existing variable has been found
    if(action & V_NOFIND_ERR) error("Cannot find $", name);
    if(action & V_NOFIND_NULL) return NULL;
    if((OptionExplicit || dnbr != 0) && !(action & V_DIM_VAR))
        error("$ is not declared", name);
    if(vtype == 0) {
        if(action & T_IMPLIED)
            vtype = (action & (T_NBR | T_INT | T_STR));
        else
            vtype = DefaultType;
    }

    // now scan the sub/fun table to make sure that there is not a sub/fun with the same name
    if(!(action & V_FUNCT)) {                                       // don't do this if we are defining the local variable for a function name
#if defined(MCP)
        for(i = first_routine(name); i < MAXSUBFUN && subfun[i] != NULL; i = next_routine(i)) {
#else
        for(i = 0;  i < MAXSUBFUN && subfun[i] != NULL; i++) {
#endif
            x = subfun[i];                                          // point to the command token
            x++; skipspace(x);                                      // point to the identifier
            s = name;                                               // point to the new variable
            if(*s != toupper(*x)) continue;                         // quick first test
            while(1) {
                if(!isnamechar(*s) && !isnamechar(*x)) error("A sub/fun has the same name: $", name);
                if(*s != toupper(*x) || *s == 0 || !isnamechar(*x) || s - name >= MAXVARLEN) break;
                s++; x++;
            }
        }
    }

    // set a default string size
    size = MAXSTRLEN;

    // if it is an array we must be dimensioning it
    // if it is a string array we skip over the dimension values and look for the LENGTH keyword
    // and if found find the string size and change the vartbl entry
      if(action & V_DIM_VAR) {
          if(vtype & T_STR) {
            i = 0;
            if(*p == '(') {
                do {
                    if(*p == '(') i++;
                    if(tokentype(*p) & T_FUN) i++;
                    if(*p == ')') i--;
                    p++;
                } while(i);
            }
            skipspace(p);
            if((s = checkstring(p, "LENGTH")) != NULL)
                size = getint(s, 1, MAXSTRLEN) ;
            else
                if(!(*p == ',' || *p == 0 || tokenfunction(*p) == op_equal || tokenfunction(*p) == op_invalid)) error("Unexpected text: $", p);
        }
    }


#if defined(MCP)
    if(!vtype) error("Variable type not specified");
    void *data = NULL;
    short bounds[MAXDIM] = {0};
    FoundArray = false;
    // Keep the existing highest-empty-slot allocation order.
    ifree = highest_free_variable();
    if(ifree == varcnt) m_alloc(M_VAR, (varcnt + 1) * sizeof(struct s_vartbl));
    for(i = 0; i < dnbr; i++) bounds[i] = ArrayStoreBound(dim[i]);
    if(dnbr >= 0 && (dnbr || record_type || (vtype & T_STR)) && !(action & V_RECORD_ALIAS)) {
        size_t stride = record_type ? McpRecordSize(record_type) :
                        (vtype & T_STR) ? size + 1u :
                        (vtype & T_INT) ? sizeof(MMINT) : sizeof(MMFLOAT);
        data = McpTryGetMemory(McpArrayBytes(bounds, stride));
        if(!data) error("Not enough memory");
    }
#endif

    // at this point we need to create the variable
    // as a result of the previous search ifree is the index to the entry that we should use

     // if we are adding to the top, increment the number of vars and inform the memory manager
    if(ifree == varcnt) {
#if !defined(MCP)
        m_alloc(M_VAR, (varcnt + 1) * sizeof(struct s_vartbl));
#endif
        varcnt++;
    }
    VarIndex = vindex = ifree;

    // initialise it: save the name, set the initial value to zero and set the type
#if defined(MCP)
    memcpy(vartbl[ifree].name, name, namelen < 4 ? 4 : namelen);
    if(namelen < MAXVARLEN) vartbl[ifree].name[namelen] = 0;
#else
    s = name;  x = vartbl[ifree].name; j = namelen;
    while(j--) *x++ = *s++;
    if(namelen < MAXVARLEN) *x = 0;
#endif
    vartbl[ifree].type = vtype | (action & (T_IMPLIED | T_CONST));
    if(action & V_LOCAL)
        vartbl[ifree].level = LocalIndex;
    else
        vartbl[ifree].level = 0;
#if defined(MCP)
    struct s_vartbl *variable = &vartbl[ifree];
    index_variable(ifree, bucket);
    memcpy(variable->dims, bounds, sizeof(bounds));
    variable->record_type = record_type;
    variable->size = (vtype & T_STR) ? size : 0;
    if(action & V_RECORD_ALIAS) variable->type |= T_PTR;
    if(dnbr == -1) variable->dims[0] = -1;
    if(dnbr || record_type || (vtype & T_STR)) {
        variable->val.s = data;
        if(dnbr > 0 || record_type) DimUsed = true;
        return data;
    }
#else
    for(j = 0; j < MAXDIM; j++) vartbl[ifree].dims[j] = 0;
#endif
    // the easy request is for is a non array numeric variable, so just initialise to
    // zero and return the pointer
    if(dnbr == 0) {
        if(vtype & T_NBR) {
            vartbl[ifree].val.f = 0;
            return &(vartbl[ifree].val.f);
        } else if(vtype & T_INT) {
            vartbl[ifree].val.i = 0;
            return &(vartbl[ifree].val.i);
        }
    }

#if defined(MCP)
    error("Invalid variable type");
    return NULL;
#else
    // if this is a definition of an empty array (only used in the parameter list for a sub/function)
    if(dnbr == -1) {
        vartbl[vindex].dims[0] = -1;                                // let the caller know that this is an empty array and needs more work
        return vartbl[vindex].val.s;                                // just return a pointer to the data element as it will be replaced in the sub/fun with a pointer
    }

    // if this is an array copy the array dimensions and calculate the overall size
    // for a non array string this will leave nbr = 1 which is just what we want
    for(nbr = 1, i = 0; i < dnbr; i++) {
        if(dim[i] <= OptionBase) error("Dimensions");
        vartbl[vindex].dims[i] = dim[i];
        nbr *= (dim[i] + 1 - OptionBase);
    }

    // we now have a string, an array of strings or an array of numbers
    // all need some memory to be allocated (note: GetMemory() zeros the memory)

    // First, set the important characteristics of the variable to indicate that the
    // variable is not allocated.  Thus, if GetMemory() fails with "not enough memory",
    // the variable will remain not allocated
    vartbl[ifree].val.s = NULL;
    vartbl[ifree].type = T_NOTYPE;
    i = *vartbl[ifree].name;   *vartbl[ifree].name = 0;
  j = vartbl[ifree].dims[0]; vartbl[ifree].dims[0] = 0;


  // Now, grab the memory
    if(vtype & T_NBR)
        mptr = GetMemory(nbr * sizeof(MMFLOAT));
    else
        if(vtype & T_INT)
            mptr = GetMemory(nbr * sizeof(MMINT));
        else
            mptr = GetMemory(nbr * (size + 1));

    // If we reached here the memory request was successful, so restore the details of
    // the variable that were saved previously and set the variables pointer to the
    // allocated memory
    vartbl[ifree].type = vtype | (action & (T_IMPLIED | T_CONST));
    *vartbl[ifree].name = i;
    vartbl[ifree].dims[0] = j;
    vartbl[ifree].size = size;
    vartbl[ifree].val.s = mptr;
    return mptr;
#endif
}

#if defined(MCP)
static void track_array_access(int slot)
{
    if (array_use) array_use->slots[slot / 8] |= 1u << (slot % 8);
}

static void reference_variable(const struct s_vartbl *var)
{
    FoundType = var->type;
    FoundSize = var->size;
    FoundRecord = var->record_type;
}

#if defined(MCP_BYTECODE)
void McpTrackArrayAccess(int slot)
{
    track_array_access(slot);
}

void McpReferenceVariableSlot(const struct s_vartbl *var, int slot)
{
    VarIndex = slot;
    FoundArray = false;
    reference_variable(var);
}
#endif

static void *mcp_find_base(char *p, char *name_end, int action, int record_type)
{
    void *data = find_base_variable(p, name_end, action, record_type);
    if (data) {
        const struct s_vartbl *var = &vartbl[VarIndex];
        reference_variable(var);
        if (ArrayHasDimension(var->dims[0])) track_array_access(VarIndex);
    }
    return data;
}

void *McpDeclareRecord(char *name, int action, int id)
{
    skipspace(name);
    if(!isnamestart(*name)) error("Variable name");
    return mcp_find_base(name, variable_name_end(name + 1), action | V_RECORD_OK | T_IMPLIED, id);
}

static void *find_mcp_variable(char *p, int action, char *name_end)
{
    if(!name_end) {
        skipspace(p);
        if(!isnamestart(*p)) error("Variable name");
        name_end = variable_name_end(p + 1);
    }
    if(!(action & V_DIM_VAR)) {
        char *selector = name_end;
        if(*selector == '(' && strchr(selector, '.')) selector = getclosebracket(selector) + 1;
        if(*selector == '.') {
            char root[STRINGSIZE];
            size_t length = selector - p;
            if(length >= sizeof(root)) error("Variable name too long");
            memcpy(root, p, length);
            root[length] = 0;
            void *data = mcp_find_base(root, root + (name_end - p), V_NOFIND_NULL | V_RECORD_OK, 0);
            if(!data || !FoundRecord) error("Dots separate structure members");
            int owner = VarIndex;
            data = McpRecordMember(data, FoundRecord, selector, action);
            VarIndex = owner;
            return data;
        }
    }
    return mcp_find_base(p, name_end, action, 0);
}

void *findvar(char *p, int action)
{
    return find_mcp_variable(p, action, NULL);
}
#endif




/********************************************************************************************************************************************
 utility routines
 these routines form a library of functions that any command or function can use when dealing with its arguments
 by centralising these routines it is hoped that bugs can be more easily found and corrected (unlike bwBasic !)
*********************************************************************************************************************************************/

#if defined(MCP)
enum { ARGUMENT_CACHE_SLOTS = 512, ARGUMENT_CACHE_BYTES = 32 * 1024 };

static struct argument_split {
    const char *text;
    uint32_t separators;
    uint16_t start;
    uint8_t bytes, count;
} argument_splits[ARGUMENT_CACHE_SLOTS];

static unsigned char argument_data[ARGUMENT_CACHE_BYTES];
static unsigned argument_data_used;

void McpClearArgumentCache(void)
{
    memset(argument_splits, 0, sizeof(argument_splits));
    argument_data_used = 0;
}

static struct argument_split *argument_slot(const char *text, const char *delim, uint32_t *key)
{
    uintptr_t offset = (uintptr_t)text - (uintptr_t)ProgMemory;
    if (offset >= PROG_FLASH_SIZE) return NULL;
    uint32_t separators = (unsigned char)delim[0];
    if (separators && delim[1]) {
        separators |= (uint32_t)(unsigned char)delim[1] << 8;
        if (delim[2]) {
            if (delim[3]) return NULL;
            separators |= (uint32_t)(unsigned char)delim[2] << 16;
        }
    }
    *key = separators;
    unsigned hash = offset ^ (offset >> 9) ^ separators ^ (separators >> 8) ^ (separators >> 16);
    return &argument_splits[hash & (ARGUMENT_CACHE_SLOTS - 1)];
}

static void remember_arguments(struct argument_split *split, const char *text, uint32_t key,
                               const char *argbuf, unsigned bytes, char *argv[], unsigned count)
{
    // Keep the cached offsets and lengths in one byte. Long lists still parse normally.
    if (!count || bytes > UINT8_MAX || count > UINT8_MAX) return;
    unsigned size = bytes + count;
    if (argument_data_used + size > sizeof(argument_data)) McpClearArgumentCache();
    unsigned start = argument_data_used;
    unsigned char *data = argument_data + start;
    memcpy(data, argbuf, bytes);
    for (unsigned i = 0; i < count; i++) data[bytes + i] = argv[i] - argbuf;
    *split = (struct argument_split){ text, key, start, bytes, count };
    argument_data_used += (size + 1) & ~1u;
}
#endif

// take a line of basic code and split it into arguments
// this function should always be called via the macro getargs
//
// a new argument is created by any of the chars in the string delim (not in brackets or quotes)
// with this function commands have much less work to do to evaluate the arguments
//
// The arguments are:
//   pointer to a pointer which points to the string to be broken into arguments.
//   the maximum number of arguments that are expected.  an error will be thrown if more than this are found.
//   buffer where the returned strings are to be stored
//   pointer to an array of strings that will contain (after the function has returned) the values of each argument
//   pointer to an integer that will contain (after the function has returned) the number of arguments found
//   pointer to a string that contains the characters to be used in spiting up the line.  If the first char of that
//       string is an opening bracket '(' this function will expect the arg list to be enclosed in brackets.
void makeargs(char **p, int maxargs, char *argbuf, char *argv[], int *argc, char *delim)
{
    TestStackOverflow();
    char *tp = *p, *op = argbuf;
#if defined(MCP)
    uint32_t key;
    struct argument_split *split = argument_slot(tp, delim, &key);
    if (split && split->text == tp && split->separators == key) {
        int count = split->count;
        if (count > maxargs) error("Syntax");
        const unsigned char *data = argument_data + split->start;
        unsigned bytes = split->bytes;
        // Callers can edit their arguments. Never hand out cache-backed pointers.
        memcpy(argbuf, data, bytes);
        const unsigned char *offsets = data + bytes;
        for (int i = 0; i < count; i++) argv[i] = argbuf + offsets[i];
        *argc = count;
        return;
    }
#endif
    int count = 0;
    int inarg = false, expect_cmd = false;
    int expect_bracket = *delim == '(';

    skipspace(tp);
    if (expect_bracket) {
        if (*tp != '(') error("Syntax");
        delim++;
        tp++;
    }

    // Most callers use one to three separators. Read those once per list.
    char sep1 = delim[0];
    char sep2 = sep1 ? delim[1] : 0;
    char sep3 = sep2 ? delim[2] : 0;
    const char *extra_separators = sep3 && delim[3] ? delim + 3 : NULL;

    char c;
    while ((c = *tp) != 0) {
        if ((expect_bracket && c == ')') || c == '\'') break;

        if (!expect_cmd &&
            (c == sep1 || c == sep2 || c == sep3 ||
             (extra_separators && strchr(extra_separators, c)))) {
            if (c == tokenTHEN || c == tokenELSE) expect_cmd = true;
            if (inarg) {
                while (op > argbuf && op[-1] == ' ') op--;
                *op++ = 0;
            } else if (count) {
                if (count >= maxargs) error("Syntax");
                argv[count++] = op;
                *op++ = 0;
            }

            inarg = false;
            if (count >= maxargs) error("Syntax");
            argv[count++] = op;
            *op++ = c;
            *op++ = 0;
            tp++;
            continue;
        }

        if (c == tokenTHEN || c == tokenELSE) expect_cmd = true;

        if (!inarg) {
            if (c == ' ') {
                tp++;
                continue;
            }
            if (count >= maxargs) error("Syntax");
            argv[count++] = op;
            inarg = true;
        }

        if (c == '(' || (!expect_cmd && argument_function_token(c))) {
            size_t bytes = getclosebracket(tp) - tp + 1;
            memcpy(op, tp, bytes);
            op += bytes;
            tp += bytes;
            continue;
        }

        if (c == '"') {
            char *end = strchr(tp + 1, '"');
            if (!end) error("Syntax");
            size_t bytes = end - tp + 1;
            memcpy(op, tp, bytes);
            op += bytes;
            tp += bytes;
            continue;
        }

        *op++ = c;
        tp++;
        expect_cmd = false;
    }
    if (expect_bracket && c != ')') error("Syntax");
    while (op > argbuf + 1 && op[-1] == ' ') op--;
    *op = 0;
    *argc = count;
#if defined(MCP)
    if (split) remember_arguments(split, *p, key, argbuf, op - argbuf + 1, argv, count);
#endif
}



// throw an error
// displays the error message and aborts the program
// the message can contain variable text which is indicated by a special character in the message string
//  $ = insert a string at this place
//  @ = insert a character
//  % = insert a number
// the optional data to be inserted is the second argument to this function
// this uses longjump to skip back to the command input and cleanup the stack
void MIPS16 error(char *msg, ...) {
    char *p, *tp, tstr[STRINGSIZE * 2];
    va_list ap;

    // first build the error message in the global string MMErrMsg
#if defined(MCP)
    McpSyncVmCurrentLinePtr();
    McpNetAbortPendingPrint();
    McpCloseProgramFile();
    McpDiscardChainRecordTypes();
#endif
    if(MMerrno == 0) MMerrno = 16;                                  // indicate an error
    memset(tstr, 0, STRINGSIZE * 2);                                // clear any previous string
    if(*msg) {
        va_start(ap, msg);
        while(*msg) {
            tp = &tstr[strlen(tstr)];                               // point to the end of the string
            if(*msg == '$')                                         // insert a string
                strcpy(tp, va_arg(ap, char *));
            else if(*msg == '@')                                    // insert a character
                *tp = (va_arg(ap, int));
            else if(*msg == '%')                                    // insert an integer
                IntToStr(tp, va_arg(ap, int), 10);
            else
                *tp = *msg;
            msg++;
        }
    }

    // copy the error message into the global MMErrMsg truncating at any tokens or if the string is too long
    for(p = MMErrMsg, tp = tstr; *tp < 127 && (tp - tstr) < MAXERRMSG - 1; ) *p++ = *tp++;
    *p = 0;

#if defined(MCP)
    McpEditorStageError();
    McpFileManagerError();
#endif
#if defined(MCP)
    if(OptionErrorSkip && error_target) longjmp(*error_target, 1);
    McpFileManagerRunError();
#else
    if(OptionErrorSkip) longjmp(ErrNext, 1);                        // if OPTION ERROR SKIP/IGNORE is in force
#endif

    LoadOptions();                                                  // make sure that the option struct is in a clean state

#if defined(MX470)
    if(Option.DISPLAY_CONSOLE) {
        SetFont(PromptFont);
        gui_fcolour = PromptFC;
        gui_bcolour = PromptBC;
        if(CurrentX != 0) MMPrintString("\r\n");                    // error message should be on a new line
    }
#endif
    if(MMCharPos > 1) MMPrintString("\r\n");
    if(CurrentLinePtr) {
        tp = p = ProgMemory;
        if(*CurrentLinePtr != T_NEWLINE && CurrentLinePtr < (char *)ProgMemory + Option.ProgFlashSize) {
            // normally CurrentLinePtr points to a T_NEWLINE token but in this case it does not
            // so we have to search for the start of the line and set CurrentLinePtr to that
          while(*p != 0xff) {
              while(*p) p++;                                        // look for the zero marking the start of an element
              if(p >= CurrentLinePtr || p[1] == 0) {                // the previous line was the one that we wanted
                  CurrentLinePtr = tp;
                  break;
                }
              if(p[1] == T_NEWLINE) {
                  tp = ++p;                                         // save because it might be the line we want
              }
              p++;                                                  // step over the zero marking the start of the element
              skipspace(p);
              if(p[0] == T_LABEL) p += p[1] + 2;                    // skip over the label
            }
        }

       // we now have CurrentLinePtr pointing to the start of the line
//        dump(CurrentLinePtr, 80);
        llist(tknbuf, CurrentLinePtr);
        p = tknbuf; skipspace(p);
        MMPrintString(MMCharPos > 1 ? "\r\n[" : "[");
        if(CurrentLinePtr < (char *)ProgMemory + Option.ProgFlashSize) {
            IntToStr(inpbuf, CountLines(CurrentLinePtr), 10);
            MMPrintString(inpbuf);
            StartEditPoint = CurrentLinePtr;
            StartEditChar = 0;
        } else
            MMPrintString("LIBRARY");
        MMPrintString("] ");
        MMPrintString(p);
        MMPrintString("\r\n");
    }
    MMPrintString("Error");
    if(*MMErrMsg) {
        MMPrintString(" : ");
        MMPrintString(MMErrMsg);
    }
    MMPrintString("\r\n");
    longjmp(mark, 1);
}



/**********************************************************************************************
 Routines to convert floats and integers to formatted strings
 These replace the sprintf() libraries with much less flash usage
**********************************************************************************************/

#define IntToStrBufSize 65

// convert a integer to a string.
// sstr is a buffer where the chars are to be written to
// sum is the number to be converted
// base is the numbers base radix (10 = decimal, 16 = hex, etc)
// if base 10 the number will be signed otherwise it will be unsigned
void IntToStr(char *strr, long long int nbr, unsigned int base) {
    int i, negative;
    unsigned char digit;
    unsigned long long int sum;
    extern long long int llabs (long long int n);

    unsigned char str[IntToStrBufSize];

    if(nbr < 0 && base == 10) {                                     // we can have negative numbers in base 10 only
        nbr = llabs(nbr);
        negative = true;
    } else
        negative = false;

    // this generates the digits in reverse order
    sum = (unsigned long long int) nbr;
    i = 0;
    do {
        digit = sum % base;
        if (digit < 0xA)
            str[i++] = '0' + digit;
        else
            str[i++] = 'A' + digit - 0xA;
        sum /= base;
    } while (sum && i < IntToStrBufSize);

    if(negative) *strr++ = '-';

    // we now need to reverse the digits into their correct order
    for(i--; i >= 0; i--) *strr++ = str[i];
    *strr = 0;
}


// convert an integer to a string padded with a leading character
// p is a pointer to the destination
// nbr is the number to convert (can be signed in which case the number is preceeded by '-')
// padch is the leading padding char (usually a space)
// maxch is the desired width of the resultant string (incl padding chars)
// radix is the base of the number.  Base 10 is signed, all others are unsigned
// Special case (used by FloatToStr() only):
//     if padch is negative and nbr is zero prefix the number with the - sign
void IntToStrPad(char *p, long long int nbr, signed char padch, int maxch, int radix) {
    int i, j;
    char sign, buf[IntToStrBufSize];

    sign = 0; i = 0;
    if((nbr < 0 && radix == 10)|| padch < 0) {                      // if the number is negative or we are forced to use a - symbol
        sign = '-';                                                 // set the sign
        nbr *= -1;                                                  // convert to a positive nbr
        padch = abs(padch);
    } else {
        if(nbr >= 0 && maxch < 0 && radix == 10)                    // should we display the + sign?
            sign = '+';
    }

    IntToStr(buf, nbr, radix);
    j = abs(maxch) - strlen(buf);                                   // calc padding required
    if(j <= 0)
        j = 0;
    else
        memset(p, padch, abs(maxch));                               // fill the buffer with the padding char
	if(sign != 0) {                                                 // if we need a sign
		if(j == 0) j = 1;                                           // make space if necessary
	    if(padch == '0')
	        p[0] = sign;                                            // for 0 padding the sign is before the padding
	    else
	        p[j - 1] = sign;                                        // for anything else the padding is before the sign
	 }
    strcpy(&p[j], buf) ;
}


// convert a float to a string including scientific notation if necessary
// p is the buffer to store the string
// f is the number
// m is the nbr of chars before the decimal point (if negative print the + sign)
// n is the nbr chars after the point
//     if n == STR_AUTO_PRECISION we should automatically determine the precision
//     if n is negative always use exponential format
// ch is the leading pad char
#if !defined(MCP)
static void format_float(char *p, MMFLOAT f, int m, int n, unsigned char ch) {
    int exp, trim = false, digit;
    MMFLOAT rounding;
    char *pp;

    ch &= 0x7f;                                                     // make sure that ch is an ASCII char
    if(f == 0)
        exp = 0;
    else
        exp = floorf(log10f(fabsf(f)));                             // get the exponent part
    if(((fabsf(f) < 0.0001 || fabsf(f) >= 1000000) && f != 0 && n == STR_AUTO_PRECISION) || n < 0) {
        // we must use scientific notation
        f /= powf(10, exp);                                         // scale the number to 1.2345
        if(f >= 10) { f /= 10; exp++; }
        //if(n == STR_AUTO_PRECISION) n = STR_SIG_DIGITS;
        if(n < 0) n = -n;                                           // negative indicates always use exponantial format
        format_float(p, f, m, n, ch);                                 // recursively call ourself to convert that to a string
        p = p + strlen(p);
        *p++ = 'e';                                                 // add the exponent
        if(exp >= 0) {
            *p++ = '+';
            IntToStrPad(p, exp, '0', 2, 10);                        // add a positive exponent
        } else {
            *p++ = '-';
            IntToStrPad(p, exp * -1, '0', 2, 10);                   // add a negative exponent
        }
    } else {
        // we can treat it as a normal number

        // first figure out how many decimal places we want.
        // n == STR_AUTO_PRECISION means that we should automatically determine the precision
        if(n == STR_AUTO_PRECISION) {
            trim = true;
            n = STR_SIG_DIGITS - exp;
            if(n < 0) n = 0;
        }

        // calculate rounding to hide the vagaries of floating point
        if(n > 0)
            rounding = 0.5/powf(10, n);
        else
            rounding = 0.5;
        if(f > 0) f += rounding;                                    // add rounding for positive numbers
        if(f < 0) f -= rounding;                                    // add rounding for negative numbers

        // convert the digits before the decimal point
        if(f > -1 && f < 0)
            IntToStrPad(p, 0, -ch, m, 10);                          // convert -0 incl padding if necessary
        else
            IntToStrPad(p, f, ch, m, 10);                           // convert the integer incl padding if necessary
        p += strlen(p);                                             // point to the end of the integer
        pp = p;

        // convert the digits after the decimal point
        if(f < 0) f = -f;                                           // make the number positive
        if(n > 0) {                                                 // if we need to have a decimal point and following digits
            *pp++ = '.';                                            // add the decimal point
            f -= floorf(f);                                         // get just the fractional part
            while(n--) {
                f *= 10;
                digit = floorf(f);                                  // get the next digit for the string
                f -= digit;
                *pp++ = digit + '0';
            }

            // if we do not have a fixed number of decimal places step backwards removing trailing zeros and the decimal point if necessary
            while(trim && pp > p) {
                pp--;
                if(*pp == '.') break;
                if(*pp != '0') { pp++; break; }
            }
        }
        *pp = 0;
    }
}

void FloatToStr(char *p, MMFLOAT f, int m, int n, unsigned char ch) {
    format_float(p, f, m, n, ch);
}
#endif



/**********************************************************************************************
Various routines to clear memory or the interpreter's state
**********************************************************************************************/


static void release_variable(struct s_vartbl *var)
{
#if defined(MCP)
    if (var->type != T_NOTYPE) McpUnindexVariable(var - vartbl);
#endif
    if((var->type & (T_STR
#if defined(MCP)
                    | T_RECORD
#endif
                    ) || var->dims[0] != 0) && !(var->type & T_PTR))
        FreeMemory(var->val.s);
    var->type = T_NOTYPE;
    var->name[0] = 0;
    var->dims[0] = 0;
    var->level = 0;
}

#if defined(MCP)
int McpKeepGlobal(const struct s_vartbl *var)
{
    return var->type != T_NOTYPE && var->level == 0 && !(var->type & (T_STATIC | T_PTR));
}
#endif

// clear (or delete) variables
// if level is not zero it will only delete local variables at that level or greater
// if level is zero to will delete all variables and reset global settings
void MIPS16 ClearVars(int level) {
    int i;

    // first step through the variable table and delete local variables at that level or greater
#if defined(MCP)
    if (level > 0 && !local_var_overflow) {
        for (int lv = level; lv <= max_local_level; lv++) {
            uint16_t link = local_var_head[lv];
            local_var_head[lv] = 0;
            while (link) {
                int slot = link - 1;
                link = local_var_next[slot];
                if (vartbl[slot].type != T_NOTYPE && vartbl[slot].level == lv)
                    release_variable(&vartbl[slot]);
            }
        }
        if (level - 1 < max_local_level) max_local_level = level - 1;
        while (max_local_level > 0 && !local_var_head[max_local_level]) max_local_level--;
        while (varcnt > 0 && vartbl[varcnt - 1].type == T_NOTYPE) varcnt--;
    } else
#endif
    {
        for(i = 0; i < varcnt; i++) {
            if(level == 0 || vartbl[i].level >= level) {                // if this is for deletion
              release_variable(&vartbl[i]);
              if(i == varcnt - 1) { /* i--; */ varcnt--; }
            }
        }
#if defined(MCP)
        if (level == 0) {
            memset(local_var_head, 0, sizeof(local_var_head));
            max_local_level = 0;
            local_var_overflow = 0;
        }
#endif
    }

    // then step through the for...next table and remove any loops at the level or greater
    for(i = 0; i < forindex; i++) {
        if(forstack[i].level >= level) {
            forindex = i;
            break;
        }
    }

    // also step through the do...loop table and remove any loops at the level or greater
    for(i = 0; i < doindex; i++) {
        if(dostack[i].level >= level) {
            doindex = i;
            break;
        }
    }

    if(level != 0) return;

    forindex = doindex = 0;
    LocalIndex = 0;                                                 // signal that all space is to be cleared
    ClearTempMemory();                                              // clear temp string space

    // we can now delete all variables by zeroing the counters
    varcnt = 0;
    OptionBase = 0;
    DimUsed = false;
}


// clear all stack pointers (eg, FOR/NEXT stack, DO/LOOP stack, GOSUB stack, etc)
// this is done at the command prompt or at any break
void MIPS16 ClearStack(void) {
    NextData = 0;
    NextDataLine = ProgMemory;
    forindex = 0;
    doindex = 0;
    gosubindex = 0;
    LocalIndex = 0;
    TempMemoryIsChanged = true;                                     // signal that temporary memory should be checked
    InterruptReturn = NULL;
}


static void reset_run_state(void)
{
#if defined(MCP)
    McpClearFlowTargets();
#endif
    OptionExplicit = false;
    DefaultType = T_NBR;
    CloseAllFiles();
    findlabel(NULL);
    ClearExternalIO();
    OptionErrorSkip = 0;
    MMerrno = 0;
    *MMErrMsg = 0;
    CurrentLinePtr = ContinuePoint = NULL;
    memset(subfun, 0, sizeof(subfun));
}

// Clear runtime state before running a program.
void MIPS16 ClearRuntime(void)
{
#if defined(MCP)
    McpGraphicsStop();
    McpAudioReset();
#endif
#if defined(MX470)
    CloseAudio();                                                   // stop audio before clearing its variables
    vol_left = 100; vol_right = 100;
#endif
#if defined(MX470) || defined(__386__)
    OptionFileErrorAbort = true;
#endif
    ClearStack();
    ClearVars(0);
#if defined(MCP)
    McpClearRecordTypes();
#endif
#if defined(MICROMITE) && !defined(LITE)
    ds18b20Timers = NULL;                                           // InitHeap will reclaim this array
#endif
    reset_run_state();
    InitHeap();
    m_alloc(M_VAR, 0);
    varcnt = 0;
}

#if defined(MCP)
// Preflight is complete. Keep the globals' heap allocations and replace all
// program-owned pointers before execution returns to the interpreter loop.
void McpCommitChain(char *staged, size_t used, char *arguments)
{
    McpGraphicsStop();
    McpAudioReset();
    ClearStack();
    DimUsed = false;
    for(int i = 0; i < varcnt; i++) {
        if(vartbl[i].type == T_NOTYPE) continue;
        if(!McpKeepGlobal(&vartbl[i])) release_variable(&vartbl[i]);
        else if(ArrayHasDimension(vartbl[i].dims[0]) || (vartbl[i].type & T_RECORD))
            DimUsed = true;
    }
    while(varcnt && vartbl[varcnt - 1].type == T_NOTYPE) varcnt--;
    ClearTempMemory();
    reset_run_state();
    CurrentSubFunName[0] = CurrentInterruptName[0] = 0;
    CFunctionFlash = CFunctionLibrary = NULL;
    StartEditPoint = NULL;
    StartEditChar = 0;
    TraceOn = TraceBuffIndex = false;
    memset(TraceBuff, 0, sizeof(TraceBuff));
    WatchdogSet = IgnorePIN = false;

    char *program = (char *)ProgMemory;
    memcpy(program, staged, used + 2);
    McpCommitChainRecordTypes(staged, program);
    for(int i = 0; i < chain_subfun_count; i++)
        subfun[i] = program + (chain_subfun[i] - staged);
    index_routines(chain_subfun_count);
    McpSetCommandLine(arguments);
    nextstmt = program;
}
#endif


// clear everything including program memory (includes ClearStack() and ClearRuntime())
// this is used before loading a program
void MIPS16 ClearProgram(void) {
    m_alloc(M_PROG, 0);                                             // init the variables for program memory - only effective in the Maximite
    ClearRuntime();
    StartEditPoint = NULL;
    StartEditChar = 0;
    TraceOn = false;
}




// round a float to an integer
int FloatToInt32(MMFLOAT x) {
#if defined(MCP)
    int ok = 0;
    int result = (int)McpFastRoundToInt32(x, &ok);
    if(!ok) error("Number too large");
    return result;
#else
    if(x < LONG_MIN - 0.5 || x > LONG_MAX + 0.5)
        error("Number too large");
    return (x >= 0 ? (int)(x + 0.5) : (int)(x - 0.5)) ;
#endif
}



#if !defined(MCP)
MMINT FloatToInteger(MMFLOAT x) {
    if(x < (-(0x7fffffffffffffffLL) -1) - 0.5 || x > 0x7fffffffffffffffLL + 0.5)
        error("Number too large");
   if ((x < -FLOAT_ROUNDING_LIMIT) || (x > FLOAT_ROUNDING_LIMIT))
       return (MMINT)(x);
   else
       return (x >= 0 ? (MMINT)(x + 0.5) : (MMINT)(x - 0.5)) ;
}
#endif


// make a string uppercase
void makeupper(char *p) {
    while(*p) {
        *p = toupper(*p);
        p++;
    }
}


// find the value of a command token given its name
int GetCommandValue(char *n) {
    int i;
    for(i = 0; i < CommandTableSize - 1; i++)
        if(str_equal(n, commandtbl[i].name))
            return i + C_BASETOKEN;
//    MMPrintString(n);
    error("Internal fault (sorry)");
    return 0;
}



// find the value of a token given its name
int GetTokenValue(char *n) {
    int i;
    for(i = 0; i < TokenTableSize - 1; i++)
        if(str_equal(n, tokentbl[i].name))
            return i + C_BASETOKEN;
//    MMPrintString(n);
    error("Internal fault (sorry)");
    return 0;
}



// skip to the end of a variable
char *skipvar(char *p, int noerror) {
    char *pp, *tp;
    int i;
    int inquote = false;

    tp = p;
    // check the first char for a legal variable name
    skipspace(p);
    if(!isnamestart(*p)) return tp;

#if defined(MCP)
    do {
        p = variable_name_end(p);
        if(*p == '$' || *p == '%' || *p == '!') p++;
        pp = p;
        skipspace(pp);
        if(*pp == '(') {
            if(noerror) {
                // Source text is being tokenised, so leave malformed brackets to the parser.
                i = 1;
                for(p = pp + 1; *p && i; p++) {
                    if(*p == '"') inquote = !inquote;
                    if(!inquote) {
                        if(*p == '(') i++;
                        if(*p == ')') i--;
                    }
                }
            } else {
                p = getclosebracket(pp) + 1;
            }
        }
        if(*p != '.') break;
        p++;
        // Keep consuming punctuation here, so a malformed selector is diagnosed by findvar().
    } while(*p == '.' || isnamestart(*p));
    return p;
#else
    do {
        p++;
    } while(isnamechar(*p));

    // check the terminating char.
    if(*p == '$' || *p == '%' || *p == '!') p++;

    if(p - tp > MAXVARLEN) {
        if(noerror) return p;
        error("Variable name too long");
    }

    pp = p; skipspace(pp); if(*pp == '(') p = pp;
    if(*p == '(') {
        // this is an array

        p++;
        if(p - tp > MAXVARLEN) {
            if(noerror) return p;
            error("Variable name too long");
        }

        // step over the parameters keeping track of nested brackets
        i = 1;
        while(1) {
            if(*p == '\"') inquote = !inquote;
            if(*p == 0) {
                if(noerror) return p;
                error("Expected closing bracket");
            }
            if(!inquote) {
                if(*p == ')') if(--i == 0) break;
                if(*p == '(' || (tokentype(*p) & T_FUN)) i++;
            }
            p++;
        }
        p++;        // step over the closing bracket
    }
    return p;
#endif
}



// skip to the end of an expression (terminates on null, comma, comment or unpaired ')'
char *skipexpression(char *p) {
    int i, inquote;

    for(i = inquote = 0; *p; p++) {
        if(*p == '\"') inquote = !inquote;
        if(!inquote) {
            if(*p == ')') i--;
            if(*p == '(' || (tokentype(*p) & T_FUN)) i++;
        }
        if(i < 0 || (i == 0 && (*p == ',' || *p == '\''))) break;
    }
    return p;
}


// find the next command in the program
// this contains the logic for stepping over a line number and label (if present)
// p is the current place in the program to start the search from
// CLine is a pointer to a char pointer which in turn points to the start of the current line for error reporting (if NULL it will be ignored)
// EOFMsg is the error message to use if the end of the program is reached
// returns a pointer to the next command
char *GetNextCommand(char *p, char **CLine, char *EOFMsg) {
    do {
        if(*p != T_NEWLINE) {                                       // if we are not already at the start of a line
            while(*p) p++;                                          // look for the zero marking the start of an element
            p++;                                                    // step over the zero
        }
        if(*p == 0) {
            if(EOFMsg == NULL) return p;
            error(EOFMsg);
        }
        if(*p == T_NEWLINE) {
            if(CLine) *CLine = p;                                   // and a pointer to the line also for error reporting
            p++;
        }
        if(*p == T_LINENBR) p += 3;

        skipspace(p);
        if(p[0] == T_LABEL) {                                       // got a label
            p += p[1] + 2;                                          // skip over the label
            skipspace(p);                                           // and any following spaces
        }
    } while(*p < C_BASETOKEN);
    return p;
}


// scans text looking for the matching closing bracket
// it will handle nested strings, brackets and functions
// it expects to be called pointing at the opening bracket or a function token
#if !defined(MCP) || !defined(MCP_BYTECODE)
static
#endif
char *McpFindCloseBracket(char *p)
{
    int depth = 0;
    int inquote = false;
    do {
        char c = *p++;
        if (!c) return NULL;
        if (c == '"') inquote = !inquote;
        if (inquote) continue;
        if (c == ')') depth--;
        else if (c == '(' || argument_function_token(c)) depth++;
    } while (depth);
    return p - 1;
}

char *getclosebracket(char *p)
{
    char *end = McpFindCloseBracket(p);
    if (!end) error("Expected closing bracket");
    return end;
}

// check that there is no excess text following an element
// will skip spaces and abort if a zero char is not found
void checkend(char *p) {
    skipspace(p);
    if(*p == '\'') return;
    if(*p)
        error("Unexpected text: $", p);
}


// check if the next text in an element (a basic statement) corresponds to an alpha string
// leading white space is skipped and the string must be terminated with a valid terminating
// character (space, null, comma, opening bracket or comment). Returns a pointer a pointer to the next
// non space character after the matched string if found or NULL if not
char *checkstring(char *p, char *tkn) {
    skipspace(p);                                           // skip leading spaces
    while(*tkn && (toupper(*tkn) == toupper(*p))) { tkn++; p++; }   // compare the strings
    if(*tkn == 0 && (*p == ' ' || *p == ',' || *p == '\'' || *p == 0 || *p == '(')) {
        skipspace(p);
        return p;                                                   // if successful return a pointer to the next non space character after the matched string
    }
    return NULL;                                                    // or NULL if not
}



// count the length of a program line excluding the terminating zero byte
// the pointer p must be pointing to the T_NEWLINE token at the start of the line
int GetLineLength(char *p) {
    char *start;
    start = p;
    p++;                                                            // step over the newline token
    if(*p == T_LINENBR) p += 3;                                     // step over a line number
    while(!(p[0] == 0 && (p[1] == 0 || p[1] == T_NEWLINE))) p++;
    return (p - start);
}



/********************************************************************************************************************************************
A couple of I/O routines that do not belong anywhere else
*********************************************************************************************************************************************/


// print a string to the console interfaces
void MMPrintString(char* s) {
  while(*s) {
      MMputchar(*s);
      s++;
  }
}


// output a string to a file
// the string must be a MMBasic string
void MMfputs(char *p, int filenbr) {
  int i;
  i = *p++;
  while(i--) MMfputc(*p++, filenbr);
}





/********************************************************************************************************************************************
 string routines
 these routines form a library of functions for manipulating MMBasic strings.  These strings differ from ordinary C strings in that the length
 of the string is stored in the first byte and the string is NOT terminated with a zero valued byte.  This type of string can store the full
 range of binary values (0x00 to 0xff) in each character.
*********************************************************************************************************************************************/

// convert a MMBasic string to a C style string
// if the MMstr contains a null byte that byte is skipped and not copied
char *MtoC(char *p) {
    int i;
    char *p1, *p2;
    i = *p;
    p1 = p + 1; p2 = p;
    while(i) {
        if(p1) *p2++ = *p1;
        p1++;
        i--;
    }
    *p2 = 0;
    return p;
}


// convert a c style string to a MMBasic string
char *CtoM(char *p) {
    int len, i;
    char *p1, *p2;
    len = i = strlen(p);
    if(len > MAXSTRLEN) error("String too long");
    p1 = p + len; p2 = p + len - 1;
    while(i--) *p1-- = *p2--;
    *p = len;
    return p;
}


// copy a MMBasic string to a new location
void Mstrcpy(char *dest, char *src) {
    int i;
    i = *src + 1;
    while(i--) *dest++ = *src++;
}



// concatenate two MMBasic strings
void Mstrcat(char *dest, char *src) {
    int i;
    i = *src;
    *dest += i;
    dest += *dest + 1 - i; src++;
    while(i--) *dest++ = *src++;
}



// compare two MMBasic style strings
// returns 1 if s1 > s2  or  0 if s1 = s2  or  -1 if s1 < s2
int Mstrcmp(char *s1, char *s2) {
    register int i;
    register char *p1, *p2;

    // get the smaller length
    i = *s1 < *s2 ? *s1 : *s2;

    // skip the length byte and point to the char array
    p1 = s1 + 1; p2 = s2 + 1;

    // compare each char
    while(i--) {
        if(*p1 > *p2) return 1;
        if(*p1 < *p2) return -1;
        p1++; p2++;
    }
    // up to this point the strings matched - make the decision based on which one is shorter
    if(*s1 > *s2) return 1;
    if(*s1 < *s2) return -1;
    return 0;
}



////////////////////////////////////////////////////////////////////////////////////////////////////
// these library functions went missing in the PIC32 C compiler ver 1.12 and later
////////////////////////////////////////////////////////////////////////////////////////////////////

/*
 * strncasecmp.c --
 *
 *  Source code for the "strncasecmp" library routine.
 *
 * Copyright (c) 1988-1993 The Regents of the University of California.
 * Copyright (c) 1995-1996 Sun Microsystems, Inc.
 *
 * See the file "license.terms" for information on usage and redistribution of
 * this file, and for a DISCLAIMER OF ALL WARRANTIES.
 *
 * RCS: @(#) $Id: strncasecmp.c,v 1.3 2007/04/16 13:36:34 dkf Exp $
 */

/*
 * This array is designed for mapping upper and lower case letter together for
 * a case independent comparison. The mappings are based upon ASCII character
 * sequences.
 */

const static char charmap[] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f,
    0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27,
    0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37,
    0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f,
    0x40, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67,
    0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
    0x78, 0x79, 0x7a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f,
    0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67,
    0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
    0x78, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f,
    0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f,
    0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97,
    0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f,
    0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
    0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf,
    0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7,
    0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf,
    0xc0, 0xe1, 0xe2, 0xe3, 0xe4, 0xc5, 0xe6, 0xe7,
    0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee, 0xef,
    0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7,
    0xf8, 0xf9, 0xfa, 0xdb, 0xdc, 0xdd, 0xde, 0xdf,
    0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7,
    0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee, 0xef,
    0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7,
    0xf8, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff,
};


/*
 *----------------------------------------------------------------------
 *
 * strncasecmp --
 *
 *  Compares two strings, ignoring case differences.
 *
 * Results:
 *  Compares up to length chars of s1 and s2, returning -1, 0, or 1 if s1
 *  is lexicographically less than, equal to, or greater than s2 over
 *  those characters.
 *
 * Side effects:
 *  None.
 *
 *----------------------------------------------------------------------
 */


int strncasecmp(
    const char *s1,         /* First string. */
    const char *s2,         /* Second string. */
    size_t length)      /* Maximum number of characters to compare
                         * (stop earlier if the end of either string
                         * is reached). */
{
    register unsigned char u1, u2;

    for (; length != 0; length--, s1++, s2++) {
        u1 = (unsigned char) *s1;
        u2 = (unsigned char) *s2;
        if (charmap[u1] != charmap[u2]) {
            return charmap[u1] - charmap[u2];
        }
        if (u1 == '\0') {
            return 0;
        }
    }
    return 0;
}



// Compare two strings, ignoring case differences.
// Returns true if the strings are equal (ignoring case) otherwise returns false.
int str_equal(const char *s1, const char *s2) {
    if(charmap[*(unsigned char *)s1] != charmap[*(unsigned char *)s2]) return 0;
    for ( ; ; ) {
        if(*s2 == '\0') return 1;
        s1++; s2++;
        if(charmap[*(unsigned char *)s1] != charmap[*(unsigned char *)s2]) return 0;
    }
}


// Compare two areas of memory, ignoring case differences.
// Returns true if they are equal (ignoring case) otherwise returns false.
int mem_equal(char *s1, char *s2, int i) {
    if(charmap[*(unsigned char *)s1] != charmap[*(unsigned char *)s2]) return 0;
    while (--i) {
        if(charmap[*(unsigned char *)++s1] != charmap[*(unsigned char *)++s2])
            return 0;
    }
    return 1;
}



#if defined(DEBUGMODE)

/*
struct s_vartbl {                               // structure of the variable table
    char name[MAXVARLEN];                       // variable's name
    char type;                                  // its type (T_NUM, T_INT or T_STR)
    char level;                                 // its subroutine or function level (used to track local variables)
    short int dims[MAXDIM];                     // the dimensions. it is an array if the first dimension is NOT zero
    unsigned char size;                         // the number of chars to allocate for each element in a string array
    union u_val {
        MMFLOAT f;                              // the value if it is a MMFLOAT
        MMINT i;                        // the value if it is an integer
        MMFLOAT *fa;                            // pointer to the allocated memory if it is an array of floats
        MMINT *ia;                      // pointer to the allocated memory if it is an array of integers
        char *s;                                // pointer to the allocated memory if it is a string
    } val;
};
extern struct s_vartbl *vartbl;

extern int varcnt;                              // number of variables defined (eg, largest index into the variable table)
*/

// debug,  dump the variable table
void DumpVarTbl(void) {
    int i;
    dp("idx  name        type level");
    for(i = 0; i < varcnt; i++) {
        char c;
        c = vartbl[i].name[10]; vartbl[i].name[10] = 0;
        dp("%2d: %-10s  %4X  %2d", i, vartbl[i].name, vartbl[i].type, vartbl[i].level);
        vartbl[i].name[10] = c;
    }
}
#endif
