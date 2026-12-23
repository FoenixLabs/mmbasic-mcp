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


#include "../Version.h"
#include "Bytecode.h"

void flist(int, int, int);
void clearprog(void);
void execute_one_command(char *p);

#if defined(MCP)
enum flow_kind {
    FLOW_IF_BRANCH, FLOW_END_IF, FLOW_SELECT_BRANCH, FLOW_END_SELECT,
    FLOW_NEXT, FLOW_LOOP, FLOW_WEND
};

static struct flow_target {
    const char *source;
    char *command;
    char *line;
    enum flow_kind kind;
} flow_targets[512];

void McpClearFlowTargets(void)
{
    McpClearRoutineIndex();
    McpClearArgumentCache();
#if defined(MCP_BYTECODE)
    McpResetVm();
#endif
    memset(flow_targets, 0, sizeof(flow_targets));
}

static struct flow_target *flow_slot(const char *source, enum flow_kind kind)
{
    uintptr_t offset = (uintptr_t)source - (uintptr_t)ProgMemory;
    if (offset >= PROG_FLASH_SIZE) return NULL;
    return &flow_targets[(offset ^ (offset >> 9) ^ (kind * 73u)) & (512 - 1)];
}

static char *cached_flow_target(const char *source, enum flow_kind kind, char **line)
{
    struct flow_target *slot = flow_slot(source, kind);
    if (!slot || slot->source != source || slot->kind != kind) return NULL;
    if (line && slot->line) *line = slot->line;
    return slot->command;
}

static void remember_flow_target(const char *source, enum flow_kind kind, char *command, char *line)
{
    struct flow_target *slot = flow_slot(source, kind);
    if (slot) *slot = (struct flow_target){source, command, line, kind};
}
#endif



// stack to keep track of nested FOR/NEXT loops
struct s_forstack forstack[MAXFORLOOPS + 1];
int forindex;



// stack to keep track of nested DO/LOOP loops
struct s_dostack dostack[MAXDOLOOPS];
int doindex;                                                        // counts the number of nested DO/LOOP loops


// stack to keep track of GOSUBs, SUBs and FUNCTIONs
char *gosubstack[MAXGOSUB];
char *errorstack[MAXGOSUB];
int gosubindex;

char DimUsed = false;                                               // used to catch OPTION BASE after DIM has been used

int TraceOn;                                                        // used to track the state of TRON/TROFF
#if !defined(MX170)
  char *TraceBuff[TRACE_BUFF_SIZE];
  int TraceBuffIndex;                                               // used for listing the contents of the trace buffer
#endif

int OptionErrorSkip;                                                // how to handle an error
int MMerrno;                                                        // the error number
char MMErrMsg[MAXERRMSG];                                           // the error message


void cmd_null(void) {
  // do nothing (this is just a placeholder for commands that have no action)
}


// the PRINT command
void cmd_print(void) {
    char *s, *p;
    MMFLOAT f;
    MMINT integer;
    int i, t, fnbr;
    int docrlf;                                                     // this is used to suppress the cr/lf if needed

    getargs(&cmdline, (MAX_ARG_COUNT * 2) - 1, ";,");               // this is a macro and must be the first executable stmt

    //    s = 0; *s = 56;                                           // for testing the exception handler

    docrlf = true;

    if(argc > 0 && *argv[0] == '#') {                               // check if the first arg is a file number
        argv[0]++;
        fnbr = getinteger(argv[0]);                                 // get the number
        i = 1;
        if(argc >= 2 && *argv[1] == ',') i = 2;                     // and set the next argument to be looked at
    } else {
        fnbr = 0;                                                   // no file number so default to the standard output
        i = 0;
    }

#if defined(MCP)
    int net_print = fnbr > 0 && McpFileIsNet(fnbr);
    if(net_print) McpNetPrintBegin(fnbr);
#endif

    for(; i < argc; i++) {                                          // step through the arguments
        if(*argv[i] == ',') {
            MMfputc('\t', fnbr);                                    // print a tab for a comma
            docrlf = false;                                         // a trailing comma should suppress CR/LF
        }
        else if(*argv[i] == ';') {
            docrlf = false;                                         // other than suppress cr/lf do nothing for a semicolon
        }
        else {                                                      // we have a normal expression
            p = argv[i];
            while(*p) {
                t = T_NOTYPE;
                p = evaluate(p, &f, &integer, &s, &t, true);            // get the value and type of the argument
                if(t & T_NBR) {
                    *inpbuf = ' ';                                  // preload a space
                    FloatToStr(inpbuf + ((f >= 0) ? 1:0), f, 0, STR_AUTO_PRECISION, ' ');// if positive output a space instead of the sign
                    MMfputs(CtoM(inpbuf), fnbr);                    // convert to a MMBasic string and output
                } else if(t & T_INT) {
                    *inpbuf = ' ';                                  // preload a space
                    IntToStr(inpbuf + ((integer >= 0) ? 1:0), integer, 10); // if positive output a space instead of the sign
                    MMfputs(CtoM(inpbuf), fnbr);                    // convert to a MMBasic string and output
                } else if(t & T_STR) {
                    MMfputs(s, fnbr);                               // print if a string (s is a MMBasic string)
                }
            }
            docrlf = true;
        }
    }
    if(docrlf) MMfputs("\2\r\n", fnbr);                             // print the terminating cr/lf unless it has been suppressed
#if defined(MCP)
    if(net_print) McpNetPrintEnd(fnbr);
#endif
}



// the LET command
// because the LET is implied (ie, line does not have a recognisable command)
// it ends up as the place where mistyped commands are discovered.  This is why
// the error message is "Unknown command"
void cmd_let(void) {
    int t, size;
    MMFLOAT f;
    MMINT integer;
    char *s;
    char *p1, *p2;

#if defined(MCP)
#if defined(MCP_BYTECODE)
    p2 = McpBytecodeTarget(cmdline, tokenEQUAL, &p1);
    if (!p2)
#endif
    {
        p1 = skipvar(cmdline, false);
        skipspace(p1);
        if(*p1 != tokenEQUAL) error("Syntax");
        char *array_end = McpWholeArrayEnd(cmdline);
        if(array_end) {
            skipspace(array_end);
            if(array_end == p1) {
                McpAssignArray(cmdline, p1 + 1);
                return;
            }
        }
        p2 = findvar(cmdline, V_FIND | V_RECORD_OK);
        if(FoundRecord) {
            McpAssignRecord(p2, FoundRecord, p1 + 1);
            return;
        }
    }
#else
    p1 = cmdline;

    // search through the line looking for the equals sign
    while(*p1 && tokenfunction(*p1) != op_equal) p1++;
    if(!*p1) error("Unknown command");

    // check that we have a straight forward variable
    p2 = skipvar(cmdline, false);
    skipspace(p2);
    if(p1 != p2) error("Syntax");
    p2 = findvar(cmdline, V_FIND);
#endif
    size = FoundSize;
    if(FoundType & T_CONST) error("Cannot change a constant");

    // step over the equals sign, evaluate the rest of the command and save in the variable
    p1++;
    if(FoundType & T_STR) {
        t = T_STR;
        p1 = evaluate(p1, &f, &integer, &s, &t, false);
        if(*s > size) error("String too long");
        Mstrcpy(p2, s);
    }
    else if(FoundType & T_NBR) {
        t = T_NBR;
        p1 = evaluate(p1, &f, &integer, &s, &t, false);
        if(t & T_NBR)
            (*(MMFLOAT *)p2) = f;
        else
            (*(MMFLOAT *)p2) = (MMFLOAT)integer;
    } else {
        t = T_INT;
        p1 = evaluate(p1, &f, &integer, &s, &t, false);
        if(t & T_INT)
            (*(MMINT *)p2) = integer;
        else
            (*(MMINT *)p2) = FloatToInteger(f);
    }
    checkend(p1);
}



void MIPS16 cmd_list(void) {
  char *p;

#if defined(MCP)
    if((p = checkstring(cmdline, "TYPE"))) {
        McpListRecordTypes(p);
        return;
    }
#endif
    if((p = checkstring(cmdline, "ALL"))) {
        ListProgram(ProgMemory, true);
        checkend(p);
    } else {
        ListProgram(ProgMemory, false);
        checkend(cmdline);
    }
}


void ListNewLine(int *ListCnt, int all) {
    MMPrintString("\r\n");
    (*ListCnt)++;
    if(!all && *ListCnt >= Option.Height) {
        MMPrintString("PRESS ANY KEY ...");
        MMgetchar();
        MMPrintString("\r                 \r");
        *ListCnt = 1;
    }
}


void MIPS16 ListProgram(char *p, int all) {
    char b[STRINGSIZE];
    char *pp;
    int ListCnt = 1;

#if defined(__386__)
  GetConsoleSize();                                                 // this allows the user to change screen size anytime
#endif

    while(!(*p == 0 || *p == 0xff)) {                                 // normally a LIST ends at the break so this is a safety precaution
        if(*p == T_NEWLINE) {
            p = llist(b, p);                                          // otherwise expand the line
            pp = b;
            while(*pp) {
                if(MMCharPos >= Option.Width) ListNewLine(&ListCnt, all);
                MMputchar(*pp++);
            }
            ListNewLine(&ListCnt, all);
            if(p[0] == 0 && p[1] == 0) break;                         // end of the listing ?
        }
    }
}



void MIPS16 cmd_run(void) {
#if !defined(MX170)
    skipspace(cmdline);
    if(*cmdline && *cmdline != '\'')
        if(!FileLoadProgram(cmdline))
            return;
#endif
#if defined(MICROMITE)
    if(CurrentLinePtr) {
        _excep_code = RESTART_DOAUTORUN;
        SoftReset();                                                // if we are in a program simply restart the processor
    }
#endif
    // we must be at the command line or a non Maximite version
    ClearRuntime();
    WatchdogSet = false;
    PrepareProgram(true);
    IgnorePIN = false;
    if(Option.ProgFlashSize != PROG_FLASH_SIZE) ExecuteProgram(ProgMemory + Option.ProgFlashSize);       // run anything that might be in the library
#if !defined(MCP)
    if(*ProgMemory != T_NEWLINE) return;                            // no program to run
#endif
    nextstmt = ProgMemory;
}



void MIPS16 cmd_continue(void) {
    if(*cmdline == tokenFOR) {
        if(forindex == 0) error("No FOR loop is in effect");
        nextstmt = forstack[forindex - 1].nextptr;
        return;
    }
    if(checkstring(cmdline, "DO")) {
        if(doindex == 0) error("No DO loop is in effect");
        nextstmt = dostack[doindex - 1].loopptr;
        return;
    }
    // must be a normal CONTINUE
    checkend(cmdline);
    if(CurrentLinePtr) error("Invalid in a program");
    if(ContinuePoint == NULL) error("Cannot continue");
    IgnorePIN = false;
    nextstmt = ContinuePoint;
}


void MIPS16 cmd_new(void) {
//    if(CurrentLinePtr) error("Invalid in a program");
    checkend(cmdline);
    ClearSavedVars();                                               // clear any saved variables
    FlashWriteInit(ProgMemory, Option.ProgFlashSize);
    ClearProgram();
    WatchdogSet = false;
    Option.Autorun = false;
    SaveOptions();
    longjmp(mark, 1);                                               // jump back to the input prompt
}


void cmd_clear(void) {
    checkend(cmdline);
#if defined(MCP)
    McpNetCloseAll();
#endif
    ClearVars(0);
}


void cmd_goto(void) {
#if defined(MCP) && defined(MCP_BYTECODE)
    McpVmJump(cmdline);
#else
    if(isnamestart(*cmdline))
        nextstmt = findlabel(cmdline);
    else
        nextstmt = findline(getinteger(cmdline), true);
    IgnorePIN = false;
#endif
}



// Find the next clause at this depth, or skip straight to ENDIF.
static char *find_if_target(char *source, int next_clause, char **line)
{
#if defined(MCP)
    enum flow_kind kind = next_clause ? FLOW_IF_BRANCH : FLOW_END_IF;
    char *cached = cached_flow_target(source, kind, line);
    if (cached) return cached;
#endif
    char *p = source, *target_line = NULL;
    int depth = 1;
    do {
        p = GetNextCommand(p, line ? &target_line : NULL, "No matching ENDIF");
        if (*p == cmdIF) {
            char *then = p + 1;
            while (*then && *then != tokenTHEN) then++;
            if (*then) then++;
            skipspace(then);
            if (!*then || *then == '\'') depth++;
        } else if (*p == cmdENDIF || *p == cmdEND_IF) {
            depth--;
        } else if (next_clause && depth == 1 &&
                   (*p == cmdELSE || *p == cmdELSEIF || *p == cmdELSE_IF)) {
            break;
        }
    } while (depth);

#if defined(MCP)
    remember_flow_target(source, kind, p, target_line);
#endif
    if (line && target_line) *line = target_line;
    return p;
}

void cmd_if(void) {
    int r, testgoto, testelseif;
    char ss[3];                                                     // this will be used to split up the argument line
    char *p;
    char *rp = NULL;

    ss[0] = tokenTHEN;
    ss[1] = tokenELSE;
    ss[2] = 0;

    testgoto = false;
    testelseif = false;

    retest_an_if:
    {                                                               // start a new block
        getargs(&cmdline, 20, ss);                                  // getargs macro must be the first executable stmt in a block

        if(testelseif && argc > 2) error("Unexpected text");

        // if there is no THEN token retry the test with a GOTO.  If that fails flag an error
        if(argc < 2 || *argv[1] != ss[0]) {
            if(testgoto) error("IF without THEN");
            ss[0] = tokenGOTO;
            testgoto = true;
            goto retest_an_if;
        }


        // allow for IF statements embedded inside this IF
        if(argc >= 3 && *argv[2] == cmdIF) argc = 3;                // this is IF xx=yy THEN IF ... so we want to evaluate only the first 3
        if(argc >= 5 && *argv[4] == cmdIF) argc = 5;                // this is IF xx=yy THEN cmd ELSE IF ... so we want to evaluate only the first 5

        if(argc == 4 || (argc == 5 && *argv[3] != ss[1])) error("Syntax");

#if defined(MCP) && defined(MCP_BYTECODE)
        MMFLOAT number;
        MMINT integer;
        int condition_type = T_NBR;
        if (McpBytecodeExpression(cmdline, ss[0], &number, &integer, &condition_type))
            r = number != 0;
        else
#endif
        r = (getnumber(argv[0]) != 0);                              // evaluate the expression controlling the if statement

        if(r) {
            // the test returned TRUE
            // first check if it is a multiline IF (ie, only 2 args)
            if(argc == 2) {
                // if multiline do nothing, control will fall through to the next line (which is what we want to execute next)
                ;
            }
            else {
                // This is a standard single line IF statement
                // Because the test was TRUE we are just interested in the THEN cmd stage.
                if(*argv[1] == tokenGOTO) {
                    cmdline = argv[2];
                    cmd_goto();
                    return;
                } else if(isdigit(*argv[2])) {
                    nextstmt = findline(getinteger(argv[2]), true);
                } else {
                    if(argc == 5) {
                        // this is a full IF THEN ELSE and the statement we want to execute is between the THEN & ELSE
                        // this is handled by a special routine
                        execute_one_command(argv[2]);
                    } else {
                        // easy - there is no ELSE clause so just point the next statement pointer to the byte after the THEN token
                        for(p = cmdline; *p && *p != ss[0]; p++);   // search for the token
                        nextstmt = p + 1;                           // and point to the byte after
                    }
                }
            }
        } else {
            // the test returned FALSE so we are just interested in the ELSE stage (if present)
            // first check if it is a multiline IF (ie, only 2 args)
            if(argc == 2) {
                // search for the next ELSE, or ENDIF and pass control to the following line
                // if an ELSEIF is found re execute this function to evaluate the condition following the ELSEIF
                p = find_if_target(nextstmt, true, &rp);
                if (*p == cmdELSEIF || *p == cmdELSE_IF) {
                    p++;
                    skipspace(p);
                    CurrentLinePtr = rp;
                    if (!*p) error("Syntax");
                    cmdline = p;
                    skipelement(p);
                    nextstmt = p;
                    testgoto = false;
                    testelseif = true;
                    goto retest_an_if;
                }
                skipelement(p);
                nextstmt = p;
            }
            else {
                // this must be a single line IF statement
                // check if there is an ELSE on the same line
                if(argc == 5) {
                    // there is an ELSE command
                    if(isdigit(*argv[4]))
                        // and it is just a number, so get it and find the line
                        nextstmt = findline(getinteger(argv[4]), true);
                    else {
                        // there is a statement after the ELSE clause  so just point to it (the byte after the ELSE token)
                        for(p = cmdline; *p && *p != ss[1]; p++);   // search for the token
                        nextstmt = p + 1;                           // and point to the byte after
                    }
                } else {
                    // no ELSE on a single line IF statement, so just continue with the next statement
                    // this used to be just  skipline(cmdline);  but extra error checking is needed
                    skipline(cmdline);
                    nextstmt = cmdline;
                }
            }
        }
    }
}



void cmd_else(void) {
    if (cmdtoken == cmdELSE) checkend(cmdline);
    nextstmt = find_if_target(nextstmt, false, NULL);
    skipelement(nextstmt);
}


void cmd_end(void) {
    checkend(cmdline);
    longjmp(mark, 1);                                               // jump back to the input prompt
}

#if !defined(LITE)

// Locate the next CASE at this depth or the END SELECT for a taken clause.
static char *find_select_target(char *source, int next_clause, char **line)
{
#if defined(MCP)
    enum flow_kind kind = next_clause ? FLOW_SELECT_BRANCH : FLOW_END_SELECT;
    char *cached = cached_flow_target(source, kind, line);
    if (cached) return cached;
#endif
    char *p = source, *target_line = NULL;
    int depth = 1;
    do {
        p = GetNextCommand(p, line ? &target_line : NULL, "No matching END SELECT");
        if (*p == cmdSELECT_CASE) depth++;
        else if (*p == cmdEND_SELECT) depth--;
        else if (next_clause && depth == 1 && (*p == cmdCASE || *p == cmdCASE_ELSE)) break;
    } while (depth);

#if defined(MCP)
    remember_flow_target(source, kind, p, target_line);
#endif
    if (line && target_line) *line = target_line;
    return p;
}

void cmd_select(void) {
    int type;
    char *p, *rp = NULL, *SaveCurrentLinePtr;
    void *v;
    MMFLOAT f = 0;
    MMINT integer = 0;
    char s[STRINGSIZE];

    type = T_NOTYPE;
    v = DoExpression(cmdline, &type);                               // evaluate the select case value
    type = TypeMask(type);
    if(type & T_NBR) f = *(MMFLOAT *)v;
    if(type & T_INT) integer = *(MMINT *)v;
    if(type & T_STR) Mstrcpy(s, (char *)v);

    // now search through the program looking for a matching CASE statement
    SaveCurrentLinePtr = CurrentLinePtr;                            // save the line used for error reporting
    p = nextstmt;
    while(1) {
        p = find_select_target(p, true, &rp);

        if(*p == cmdCASE) {
            int t;
            MMFLOAT ft, ftt;
            MMINT integer_left, integer_right;
            char *st, *stt;

            CurrentLinePtr = rp;                                    // and report errors at the line we are on

            // loop through the comparison elements on the CASE line.  Each element is separated by a comma
            do {
                p++;
                skipspace(p);
                t = type;
                // check for CASE IS,  eg  CASE IS > 5  -or-  CASE > 5  and process it if it is
                // an operator can be >, <>, etc but it can also be a prefix + or - so we must not catch them
                if((SaveCurrentLinePtr = checkstring(p, "IS")) || ((tokentype(*p) & T_OPER) && !(*p == GetTokenValue("+") || *p == GetTokenValue("-")))) {
                    if(SaveCurrentLinePtr) p += 2;
                    skipspace(p);
                    if(!(tokentype(*p) & T_OPER)) error("Syntax");
#if defined(MCP) && defined(MCP_BYTECODE)
                    p = McpVmEvaluateCase(p, type, f, integer, s, &integer_left);
#else
                    int o = *p++ - C_BASETOKEN;
                    if(type & T_NBR) ft = f;
                    if(type & T_INT) integer_left = integer;
                    if(type & T_STR) st = s;
                    while(o != E_END) p = doexpr(p, &ft, &integer_left, &st, &o, &t);
                    if(!(t & T_INT)) error("Syntax");
#endif
                    if(integer_left) {                                      // evaluates to true
                        skipelement(p);
                        nextstmt = p;
                        CurrentLinePtr = SaveCurrentLinePtr;
                        return;                                     // if we have a match just return to the interpreter and let it execute the code
                    } else {                                        // evaluates to false
                        skipspace(p);
                        continue;
                    }
                }

                // it must be either a single value (eg, "foo") or a range (eg, "foo" TO "zoo")
                // evaluate the first value
                p = evaluate(p, &ft, &integer_left, &st, &t, true);
                skipspace(p);
                if(*p == tokenTO) {                                 // is there is a TO keyword?
                    p++;
                    t = type;
                    p = evaluate(p, &ftt, &integer_right, &stt, &t, false); // evaluate the right hand side of the TO expression
                    if(((type & T_NBR) && f >= ft && f <= ftt) || ((type & T_INT) && integer >= integer_left && integer <= integer_right) || (((type & T_STR) && Mstrcmp(s, st) >= 0) && (Mstrcmp(s, stt) <= 0))) {
                        skipelement(p);
                        nextstmt = p;
                        CurrentLinePtr = SaveCurrentLinePtr;
                        return;                                     // if we have a match just return to the interpreter and let it execute the code
                    } else {
                        skipspace(p);
                        continue;                                   // otherwise continue searching
                    }
                }

                // if we got to here the element must be just a single match.  So make the test
                if(((type & T_NBR) && f == ft) ||  ((type & T_INT) && integer == integer_left) ||  ((type & T_STR) && Mstrcmp(s, st) == 0)) {
                    skipelement(p);
                    nextstmt = p;
                    CurrentLinePtr = SaveCurrentLinePtr;
                    return;                                         // if we have a match just return to the interpreter and let it execute the code
                }
                skipspace(p);
            } while(*p == ',');                                     // keep looping through the elements on the CASE line
            checkend(p);
            CurrentLinePtr = SaveCurrentLinePtr;
        }

        // test if we have found a CASE ELSE statement at the same level as this SELECT CASE
        // if true it means that we did not find a matching CASE - so execute this code
        if(*p == cmdCASE_ELSE) {
            p++;                                                    // step over the token
            checkend(p);
            skipelement(p);
            nextstmt = p;
            CurrentLinePtr = SaveCurrentLinePtr;
            return;
        }

        if(*p == cmdEND_SELECT) {
            // found our matching END SELECT stmt.  Step over it and continue with the statement after it
            skipelement(p);
            nextstmt = p;
            CurrentLinePtr = SaveCurrentLinePtr;
            return;
        }
    }
}


// if we have hit a CASE or CASE ELSE we must search for a END SELECT at this level and resume at that point
void cmd_case(void) {
    nextstmt = find_select_target(nextstmt, false, NULL);
    skipelement(nextstmt);
}

#endif

void cmd_input(void) {
    char s[STRINGSIZE];
    char *p, *sp, *tp;
    int i, fnbr;
    getargs(&cmdline, (MAX_ARG_COUNT * 2) - 1, ",;");               // this is a macro and must be the first executable stmt

    // is the first argument a file number specifier?  If so, get it
    if(argc >= 3 && *argv[0] == '#') {
        argv[0]++;
        fnbr = getinteger(argv[0]);
        i = 2;
    }
    else {
        fnbr = 0;
        // is the first argument a prompt?
        // if so, print it followed by an optional question mark
        if(argc >= 3 && *argv[0] == '"' && (*argv[1] == ',' || *argv[1] == ';')) {
            *(argv[0] + strlen(argv[0]) - 1) = 0;
            argv[0]++;
            MMPrintString(argv[0]);
            if(*argv[1] == ';') MMPrintString("? ");
            i = 2;
        } else {
            MMPrintString("? ");                                    // no prompt?  then just print the question mark
            i = 0;
        }
    }

    if(argc - i < 1) error("Syntax");                               // no variable to input to

    MMgetline(fnbr, inpbuf);                                        // get the line
    p = inpbuf;

    // step through the variables listed for the input statement
    // and find the next item on the line and assign it to the variable
    for(; i < argc; i++) {
        sp = s;                                                     // sp is a temp pointer into s[]
        if(*argv[i] == ',' || *argv[i] == ';') continue;
        skipspace(p);
        if(*p != 0) {
            if(*p == '"') {                                         // if it is a quoted string
                p++;                                                // step over the quote
                while(*p && *p != '"')  *sp++ = *p++;               // and copy everything upto the next quote
                while(*p && *p != ',') p++;                         // then find the next comma
            } else {                                                // otherwise it is a normal string of characters
                while(*p && *p != ',') *sp++ = *p++;                // copy up to the comma
                while(sp > s && sp[-1] == ' ') sp--;                // and trim trailing whitespace
            }
        }
        *sp = 0;                                                    // terminate the string
        tp = findvar(argv[i], V_FIND);                              // get the variable and save its new value
        if(FoundType & T_CONST) error("Cannot change a constant");
        if(FoundType & T_STR) {
            if(strlen(s) > FoundSize) error("String too long");
            strcpy(tp, s);
            CtoM(tp);                                               // convert to a MMBasic string
        } else
            if(FoundType & T_INT) {
#if defined(MCP)
            errno = 0;
            MMINT value = strtol(s, &sp, 10);
            if(errno == ERANGE) error("Number too large");
            *((MMINT *)tp) = value;
#else
            *((MMINT *)tp) = strtoll(s, &sp, 10);           // convert to an integer
#endif
        }
        else
#if defined(MCP)
            *((MMFLOAT *)tp) = McpParseFloat(s, NULL);
#else
            *((MMFLOAT *)tp) = (MMFLOAT)atof(s);
#endif
        if(*p == ',') p++;
    }
}




void cmd_tron(void) {
    checkend(cmdline);
    TraceOn = true;
}



void cmd_troff(void) {
    checkend(cmdline);
    TraceOn = false;
}



void cmd_trace(void) {
    if(checkstring(cmdline, "ON"))
        TraceOn = true;
    else if(checkstring(cmdline, "OFF"))
        TraceOn = false;
#if !defined(MX170)
    else if(checkstring(cmdline, "LIST")) {
        int i;
        cmdline += 4;
        skipspace(cmdline);
        if(*cmdline == 0 || *cmdline =='\'')  //'
          i = TRACE_BUFF_SIZE - 1;
        else
          i = getint(cmdline, 0, TRACE_BUFF_SIZE - 1);
        i = TraceBuffIndex - i;
        if(i < 0) i += TRACE_BUFF_SIZE;
        while(i != TraceBuffIndex) {
            inpbuf[0] = '[';
            IntToStr(inpbuf + 1, CountLines(TraceBuff[i]), 10);
            strcat(inpbuf, "]");
            MMPrintString(inpbuf);
            if(++i >= TRACE_BUFF_SIZE) i = 0;
        }
    }
#endif
    else
        error("Unknown command");
}



// FOR command
void cmd_for(void) {
    int i, t, vlen, test;
    char ss[4];                                                     // this will be used to split up the argument line
    char *p, *xp;
    void *vptr;
    char *vname, vtype;
    static char fortoken, nexttoken;

      // cache these tokens for speed
    if(!fortoken) fortoken = GetCommandValue("For");
    if(!nexttoken) nexttoken = GetCommandValue("Next");

    ss[0] = tokenEQUAL;
    ss[1] = tokenTO;
    ss[2] = tokenSTEP;
    ss[3] = 0;

    {                                                               // start a new block
        getargs(&cmdline, 7, ss);                                   // getargs macro must be the first executable stmt in a block
        if(argc < 5 || argc == 6 || *argv[1] != ss[0] || *argv[3] != ss[1]) error("FOR with misplaced = or TO");
        if(argc == 6 || (argc == 7 && *argv[5] != ss[2])) error("Syntax");

        // get the variable name and trim any spaces
        vname = argv[0];
        if(*vname && *vname == ' ') vname++;
        while(*vname && vname[strlen(vname) - 1] == ' ') vname[strlen(vname) - 1] = 0;
        vlen = strlen(vname);
        vptr = findvar(argv[0], V_FIND);                            // create the variable
        if(FoundType & T_CONST) error("Cannot change a constant");
        vtype = TypeMask(FoundType);
        if(vtype & T_STR) error("Invalid variable");                // sanity check

        // check if the FOR variable is already in the stack and remove it if it is
        // this is necessary as the program can jump out of the loop without hitting
        // the NEXT statement and this will eventually result in a stack overflow
        for(i = 0; i < forindex ;i++) {
            if(forstack[i].var == vptr && forstack[i].level == LocalIndex) {
                while(i < forindex - 1) {
                    forstack[i].forptr = forstack[i+1].forptr;
                    forstack[i].nextptr = forstack[i+1].nextptr;
                    forstack[i].var = forstack[i+1].var;
                    forstack[i].vartype = forstack[i+1].vartype;
                    forstack[i].level = forstack[i+1].level;
                    forstack[i].tovalue.i = forstack[i+1].tovalue.i;
                    forstack[i].stepvalue.i = forstack[i+1].stepvalue.i;
                    i++;
                }
                forindex--;
                break;
            }
        }

        if(forindex == MAXFORLOOPS) error("Too many nested FOR loops");

        forstack[forindex].var = vptr;                              // save the variable index
        forstack[forindex].vartype = vtype;                         // save the type of the variable
        forstack[forindex].level = LocalIndex;                      // save the level of the variable in terms of sub/funs
        forindex++;                                                 // incase functions use for loops
        if(vtype & T_NBR) {
            *(MMFLOAT *)vptr = getnumber(argv[2]);                  // get the starting value for a float and save
            forstack[forindex - 1].tovalue.f = getnumber(argv[4]);  // get the to value and save
            if(argc == 7)
                forstack[forindex - 1].stepvalue.f = getnumber(argv[6]);// get the step value for a float and save
            else
                forstack[forindex - 1].stepvalue.f = 1.0;           // default is +1
        } else {
            *(MMINT *)vptr = getinteger(argv[2]);           // get the starting value for an integer and save
            forstack[forindex - 1].tovalue.i = getinteger(argv[4]); // get the to value and save
            if(argc == 7)
                forstack[forindex - 1].stepvalue.i = getinteger(argv[6]);// get the step value for an integer and save
            else
                forstack[forindex - 1].stepvalue.i = 1;             // default is +1
        }
        forindex--;

        forstack[forindex].forptr = nextstmt + 1;                   // return to here when looping

        // The matching NEXT depends on the loop statement, including its variable name.
#if defined(MCP)
        char *source = nextstmt;
        p = cached_flow_target(source, FLOW_NEXT, NULL);
        if (!p)
#endif
        {
            t = 1;
            p = nextstmt;
            do {
                p = GetNextCommand(p, NULL, "No matching NEXT");
                if (*p == fortoken) t++;
                if (*p == nexttoken) {
                    xp = p + 1;
                    while (*xp && strncasecmp(xp, vname, vlen)) xp++;
                    if (*xp && !isnamechar(xp[vlen])) t = 0;
                    else t--;
                }
            } while (t);
#if defined(MCP)
            remember_flow_target(source, FLOW_NEXT, p, NULL);
#endif
        }
        forstack[forindex].nextptr = p;

          // test the loop value at the start
          if(forstack[forindex].vartype & T_INT)
              test = (forstack[forindex].stepvalue.i >= 0 && *(MMINT *)vptr > forstack[forindex].tovalue.i) || (forstack[forindex].stepvalue.i < 0 && *(MMINT *)vptr < forstack[forindex].tovalue.i) ;
          else
              test = (forstack[forindex].stepvalue.f >= 0 && *(MMFLOAT *)vptr > forstack[forindex].tovalue.f) || (forstack[forindex].stepvalue.f < 0 && *(MMFLOAT *)vptr < forstack[forindex].tovalue.f) ;

          if(test) {
            // loop is invalid at the start, so go to the end of the NEXT command
            skipelement(p);                                         // find the command after the NEXT command
            nextstmt = p;                                           // this is where we will continue
        } else {
            forindex++;                                             // save the loop data and continue on with the command after the FOR statement
          }
    }
}



static void next_loop(void *vtbl[], int vcnt)
{
    int i, vindex = 0, test;
    char *p;

    loopback:
    // first search the for stack for a loop with the same variable specified on the NEXT's line
    if(vcnt) {
        for(i = forindex - 1; i >= 0; i--)
            for(vindex = vcnt - 1; vindex >= 0 ; vindex--)
                if(forstack[i].var == vtbl[vindex])
                    goto breakout;
    } else {
        // if no variables specified search the for stack looking for an entry with the same program position as
        // this NEXT statement. This cheats by using the cmdline as an identifier and may not work inside an IF THEN ELSE
        for(i = 0; i < forindex; i++) {
            p = forstack[i].nextptr + 1;
            skipspace(p);
            if(p == cmdline) goto breakout;
        }
    }

    error("Cannot find a matching FOR");

    breakout:

    // found a match
    // apply the STEP value to the variable and test against the TO value
    if(forstack[i].vartype & T_INT) {
        MMINT *counter = forstack[i].var;
        MMINT step = forstack[i].stepvalue.i;
#if defined(MCP)
        MMINT next;
        test = __builtin_add_overflow(*counter, step, &next);
        if(!test) *counter = next;
#else
        *counter += step;
        test = false;
#endif
        test = test || (step >= 0 ? *counter > forstack[i].tovalue.i : *counter < forstack[i].tovalue.i);
    } else {
        *(MMFLOAT *)forstack[i].var += forstack[i].stepvalue.f;
        test = (forstack[i].stepvalue.f >= 0 && *(MMFLOAT *)forstack[i].var > forstack[i].tovalue.f) || (forstack[i].stepvalue.f < 0 && *(MMFLOAT *)forstack[i].var < forstack[i].tovalue.f) ;
    }

    if(test) {
        // the loop has terminated
        // remove the entry in the table, then skip forward to the next element and continue on from there
        while(i < forindex - 1) {
            forstack[i].forptr = forstack[i+1].forptr;
            forstack[i].nextptr = forstack[i+1].nextptr;
            forstack[i].var = forstack[i+1].var;
            forstack[i].vartype = forstack[i+1].vartype;
            forstack[i].level = forstack[i+1].level;
            forstack[i].tovalue.i = forstack[i+1].tovalue.i;
            forstack[i].stepvalue.i = forstack[i+1].stepvalue.i;
            i++;
        }
        forindex--;
        if(vcnt > 0) {
            // remove that entry from our FOR stack
            for(; vindex < vcnt - 1; vindex++) vtbl[vindex] = vtbl[vindex + 1];
            vcnt--;
            if(vcnt > 0)
                goto loopback;
            else
                return;
        }

    } else {
        // we have not reached the terminal value yet, so go back and loop again
        nextstmt = forstack[i].forptr;
    }
}


#if defined(MCP) && defined(MCP_BYTECODE)
void McpVmNext(void)
{
    next_loop(NULL, 0);
}
#endif

void cmd_next(void) {
    void *vtbl[MAXFORLOOPS];
    int vcnt = 0;
    getargs(&cmdline, MAXFORLOOPS * 2, ",");

    for(int i = 0; i < argc; i++) {
        if(i & 1) {
            if(*argv[i] != ',') error("Syntax");
        } else
            vtbl[vcnt++] = findvar(argv[i], V_FIND | V_NOFIND_ERR);
    }
    next_loop(vtbl, vcnt);
}




void cmd_do(void) {
    int i, whileloop;
    char *p, *evalp;
    static char while_command, wend_command, loop_command;

    if (!while_command) {
        while_command = GetCommandValue("While");
        wend_command = GetCommandValue("WEnd");
        loop_command = GetCommandValue("Loop");
    }
    whileloop = (cmdtoken == while_command);
    char looptoken = whileloop ? wend_command : loop_command;

      if(whileloop)
        // if it is a WHILE WEND loop we can just point to the command line
        evalp = cmdline;
    else {
        // if it is a DO loop find the WHILE token and (if found) get a pointer to its expression
        while(*cmdline && *cmdline != tokenWHILE) cmdline++;
        if(*cmdline == tokenWHILE) {
            evalp = ++cmdline;
        }
        else
            evalp = NULL;
    }

    // check if this loop is already in the stack and remove it if it is
    // this is necessary as the program can jump out of the loop without hitting
    // the LOOP or WEND stmt and this will eventually result in a stack overflow
    for(i = 0; i < doindex ;i++) {
        if(dostack[i].doptr == nextstmt) {
            while(i < doindex - 1) {
                dostack[i].evalptr = dostack[i+1].evalptr;
                dostack[i].loopptr = dostack[i+1].loopptr;
                dostack[i].doptr = dostack[i+1].doptr;
                dostack[i].level = dostack[i+1].level;
                i++;
            }
            doindex--;
            break;
        }
    }

    // add our pointers to the top of the stack
    if(doindex == MAXDOLOOPS) error("Too many nested DO or WHILE loops");
    dostack[doindex].evalptr = evalp;
    dostack[doindex].doptr = nextstmt;
    dostack[doindex].level = LocalIndex;

    // Match LOOP and WEND separately so nested loops follow their own syntax.
#if defined(MCP)
    char *source = nextstmt;
    enum flow_kind kind = whileloop ? FLOW_WEND : FLOW_LOOP;
    p = cached_flow_target(source, kind, NULL);
    if (!p)
#endif
    {
        i = 1;
        p = nextstmt;
        do {
            p = GetNextCommand(p, NULL, "No matching LOOP");
            if (*p == cmdtoken) i++;
            if (*p == looptoken) i--;
        } while (i);
#if defined(MCP)
        remember_flow_target(source, kind, p, NULL);
#endif
    }
    dostack[doindex].loopptr = p;

    if(!whileloop  && dostack[doindex].evalptr != NULL) {
        // if this is a DO WHILE ... LOOP statement
        // search the LOOP statement for a WHILE or UNTIL token (p is pointing to the matching LOOP statement)
        p++;
        while(*p && *p < 0x80) p++;
        if(*p == tokenWHILE) error("LOOP has a WHILE test");
        if(*p == tokenUNTIL) error("LOOP has an UNTIL test");
    }

    doindex++;

    // do the evaluation (if there is something to evaluate) and if false go straight to the command after the LOOP or WEND statement
    if(dostack[doindex - 1].evalptr != NULL && getnumber(dostack[doindex - 1].evalptr) == 0) {
        doindex--;                                                  // remove the entry in the table
        nextstmt = dostack[doindex].loopptr;                        // point to the LOOP or WEND statement
        skipelement(nextstmt);                                      // skip to the next command
    }

}




void cmd_loop(void) {
    char *p;
    int tst = 0;                                                    // initialise tst to stop the compiler from complaining
    int i;

    // search the do table looking for an entry with the same program position as this LOOP statement
    for(i = 0; i < doindex ;i++) {
        p = dostack[i].loopptr + 1;
        skipspace(p);
        if(p == cmdline) {
            // found a match
            // first check if the DO statement had a WHILE component
            // if not find the WHILE statement here and evaluate it
            if(dostack[i].evalptr == NULL) {                        // if it was a DO without a WHILE
                if(*cmdline >= 0x80) {                              // if there is something
                    if(*cmdline == tokenWHILE)
                        tst = (getnumber(++cmdline) != 0);          // evaluate the expression
                    else if(*cmdline == tokenUNTIL)
                        tst = (getnumber(++cmdline) == 0);          // evaluate the expression
                    else
                        error("Syntax");
                }
                else {
                    tst = 1;                                        // and loop forever
                    checkend(cmdline);                              // make sure that there is nothing else
                }
            }
            else {                                                  // if was DO WHILE
                tst = (getnumber(dostack[i].evalptr) != 0);         // evaluate its expression
                checkend(cmdline);                                  // make sure that there is nothing else
            }

            // test the expression value and reset the program pointer if we are still looping
            // otherwise remove this entry from the do stack
            if(tst)
                nextstmt = dostack[i].doptr;                        // loop again
            else {
                // the loop has terminated
                // remove the entry in the table, then just let the default nextstmt run and continue on from there
                  doindex = i;
                // just let the default nextstmt run
            }
            return;
        }
    }
    error("LOOP without a matching DO");
}



void cmd_exitfor(void) {
    if(forindex == 0) error("No FOR loop is in effect");
    nextstmt = forstack[--forindex].nextptr;
    checkend(cmdline);
    skipelement(nextstmt);
}



void cmd_exit(void) {
    if(doindex == 0) error("No DO loop is in effect");
    nextstmt = dostack[--doindex].loopptr;
    checkend(cmdline);
    skipelement(nextstmt);
}



void cmd_error(void) {
    char *s;
    if(*cmdline && *cmdline != '\'') {
        s = getCstring(cmdline);
        CurrentLinePtr = NULL;                                      // suppress printing the line that caused the issue
        error(s);
    }
    else
        error("");
}



void cmd_randomize(void) {
  int i;
  i = getint(cmdline, 0, INT_MAX);
  srand(i);
}



// this is the Sub or Fun command
// it simply skips over text until it finds the end of it
void cmd_subfun(void) {
    char *p, returntoken, errtoken;

    if(gosubindex != 0) error("No matching END declaration");       // we have hit a SUB/FUN while in another SUB or FUN
    if(cmdtoken == cmdSUB) {
        returntoken = GetCommandValue("End Sub");
        errtoken = GetCommandValue("End Function");
    } else {
        returntoken = GetCommandValue("End Function");
        errtoken = GetCommandValue("End Sub");
      }
    p = nextstmt;
    while(1) {
        p = GetNextCommand(p, NULL, "No matching END declaration");
        if(*p == cmdSUB || *p == cmdFUN || *p == errtoken) error("No matching END declaration");
        if(*p == returntoken) {                                     // found the next return
            skipelement(p);
            nextstmt = p;                                           // point to the next command
            break;
        }
    }
}




#if !defined(MCP) || !defined(MCP_BYTECODE)
static
#endif
void McpGosubFrame(void)
{
    if(gosubindex >= MAXGOSUB) error("Too many nested GOSUB");
    errorstack[gosubindex] = CurrentLinePtr;
    gosubstack[gosubindex++] = nextstmt;
    LocalIndex++;
}

void cmd_gosub(void) {
    McpGosubFrame();
    cmd_goto();
}



void cmd_return(void) {
    checkend(cmdline);
    if(gosubindex == 0 || gosubstack[gosubindex - 1] == NULL) error("Nothing to return to");
    ClearVars(LocalIndex--);                                        // delete any local variables
    TempMemoryIsChanged = true;                                     // signal that temporary memory should be checked
    nextstmt = gosubstack[--gosubindex];                            // return to the caller
    CurrentLinePtr = errorstack[gosubindex];
}




void cmd_endfun(void) {
    checkend(cmdline);
    if(gosubindex == 0 || gosubstack[gosubindex - 1] != NULL) error("Nothing to return to");
    nextstmt = "\0\0\0";                                            // now terminate this run of ExecuteProgram()
}



void cmd_read(void) {
    int i, len;
    char *p, datatoken, *lineptr = NULL, *x;
    char *vtbl[MAX_ARG_COUNT];
    int vtype[MAX_ARG_COUNT];
    int vsize[MAX_ARG_COUNT];
    int vcnt, vidx;
    getargs(&cmdline, (MAX_ARG_COUNT * 2) - 1, ",");                // getargs macro must be the first executable stmt in a block

    if(argc == 0) error("Syntax");

    // step through the arguments and save the pointer and type
    for(vcnt = i = 0; i < argc; i++) {
        if(i & 0x01) {
            if(*argv[i] != ',') error("Syntax");
        }
        else {
            vtbl[vcnt] = findvar(argv[i], V_FIND);
            if(FoundType & T_CONST) error("Cannot change a constant");
            vtype[vcnt] = TypeMask(FoundType);
            vsize[vcnt] = FoundSize;
            vcnt++;
        }
    }

    // setup for a search through the whole memory
    vidx = 0;
    datatoken = GetCommandValue("Data");
    p = lineptr = NextDataLine;
    if(*p == 0xff) error("No DATA to read");                        // error if there is no program

  // search looking for a DATA statement.  We keep returning to this point until all the data is found
search_again:
    while(1) {
        if(*p == 0) p++;                                            // if it is at the end of an element skip the zero marker
        if(*p == 0 || *p == 0xff) error("No DATA to read");         // end of the program and we still need more data
        if(*p == T_NEWLINE) lineptr = p++;
        if(*p == T_LINENBR) p += 3;
        skipspace(p);
        if(*p == T_LABEL) {                                         // if there is a label here
            p += p[1] + 2;                                          // skip over the label
            skipspace(p);                                           // and any following spaces
        }
        if(*p == datatoken) break;                                  // found a DATA statement
        while(*p) p++;                                              // look for the zero marking the start of the next element
    }
    NextDataLine = lineptr;
    p++;                                                            // step over the token
    skipspace(p);
    if(!*p || *p == '\'') { CurrentLinePtr = lineptr; error("No DATA to read"); }

        // we have a DATA statement, first split the line into arguments
        {                                                           // new block, the getargs macro must be the first executable stmt in a block
        getargs(&p, (MAX_ARG_COUNT * 2) - 1, ",");
        if((argc & 1) == 0) { CurrentLinePtr = lineptr; error("Syntax"); }
        // now step through the variables on the READ line and get their new values from the argument list
        // we set the line number to the number of the DATA stmt so that any errors are reported correctly
        while(vidx < vcnt) {
            // check that there is some data to read if not look for another DATA stmt
            if(NextData > argc) {
                skipline(p);
                NextData = 0;
                goto search_again;
            }
            x = CurrentLinePtr;
            CurrentLinePtr = lineptr;
            if(vtype[vidx] & T_STR) {
                char *p1, *p2;
                if(*argv[NextData] == '"') {                               // if quoted string
                    for(len = 0, p1 = vtbl[vidx], p2 = argv[NextData] + 1; *p2 && *p2 != '"'; len++, p1++, p2++) {
                       *p1 = *p2;                                   // copy up to the quote
                    }
                } else {                                            // else if not quoted
                    for(len = 0, p1 = vtbl[vidx], p2 = argv[NextData]; *p2 && *p2 != '\'' ; len++, p1++, p2++) {
                        if(*p2 < 0x20 || *p2 >= 0x7f) error("Invalid character");
                        *p1 = *p2;                                  // copy up to the comma
                    }
                }
                if(len > vsize[vidx]) error("String too long");
                *p1 = 0;                                            // terminate the string
                CtoM(vtbl[vidx]);                                   // convert to a MMBasic string
            }
            else if(vtype[vidx] & T_INT)
                *((MMINT *)vtbl[vidx]) = getinteger(argv[NextData]); // much easier if integer variable
            else
                *((MMFLOAT *)vtbl[vidx]) = getnumber(argv[NextData]);      // same for numeric variable

            vidx++;
            NextData += 2;
        }
    }
}





void cmd_restore(void) {
    if(*cmdline == 0 || *cmdline == '\'') {
        if(CurrentLinePtr >= (char *)ProgMemory + Option.ProgFlashSize)
            NextDataLine = ProgMemory + Option.ProgFlashSize;
        else
            NextDataLine = ProgMemory;
        NextData = 0;
    } else {
        if(isnamestart(*cmdline))
            NextDataLine = findlabel(cmdline);                      // must be a label
        else
            NextDataLine = findline(getinteger(cmdline), true);     // try for a line number
        NextData = 0;
    }
}



void cmd_lineinput(void) {
    char *vp;
    int i, fnbr;
    getargs(&cmdline, 3, ",;");                                     // this is a macro and must be the first executable stmt
    if(argc == 0 || argc == 2) error("Syntax");

    i = 0;
    fnbr = 0;
    if(argc == 3) {
        // is the first argument a file number specifier?  If so, get it
        if(*argv[0] == '#' && *argv[1] == ',') {
            argv[0]++;
            fnbr = getinteger(argv[0]);
        }
        else {
            // is the first argument a prompt?  if so, print it otherwise there are too many arguments
            if(*argv[1] != ',' && *argv[1] != ';') error("Syntax");
            MMfputs(getstring(argv[0]), 0);
        }
        i = 2;
    }

    if(argc - i != 1) error("Syntax");
    vp = findvar(argv[i], V_FIND);
    if(FoundType & T_CONST) error("Cannot change a constant");
    if(!(FoundType & T_STR)) error("Invalid variable");
    MMgetline(fnbr, inpbuf);                                        // get the input line
    if(strlen(inpbuf) > FoundSize) error("String too long");
    strcpy(vp, inpbuf);
    CtoM(vp);                                                       // convert to a MMBasic string
}



void cmd_on(void) {
    int r;
    char ss[4];                                                     // this will be used to split up the argument line
    char *p;

 #if !defined(__386__) && !defined(MCP)
    // first check if this is:   ON KEY location
    if((p = checkstring(cmdline, "KEY")) != NULL) {
        if(*p == '0' && !isdigit(*(p+1)))
            OnKeyGOSUB = NULL;                                      // the program wants to turn the interrupt off
        else {
            OnKeyGOSUB = GetIntAddress(p);                          // get a pointer to the interrupt routine
            InterruptUsed = true;
        }
        return;
    }
#endif
#if defined(MCP)
    if((p = checkstring(cmdline, "SOCKET")) != NULL) {
        McpNetOnSocket(p);
        return;
    }
#endif
    p = checkstring(cmdline, "ERROR");
    if(p) {
        if(checkstring(p, "ABORT")) {
            OptionErrorSkip = 0;
            return;
        }
        MMerrno = 0;                                                // clear the error flags
        *MMErrMsg = 0;
        if(checkstring(p, "CLEAR")) return;
        if(checkstring(p, "IGNORE")) {
            OptionErrorSkip = -1;
            return;
        }
        if((p = checkstring(p, "SKIP"))) {
            if(*p == 0 || *p == '\'')
                OptionErrorSkip = 2;
            else
                OptionErrorSkip = getint(p, 1, 10000) + 1;
            return;
        }
        error("Syntax");
    }

    // if we got here the command must be the traditional:  ON nbr GOTO|GOSUB line1, line2,... etc

    ss[0] = tokenGOTO;
    ss[1] = tokenGOSUB;
    ss[2] = ',';
    ss[3] = 0;
    {                                                               // start a new block
        getargs(&cmdline, (MAX_ARG_COUNT * 2) - 1, ss);             // getargs macro must be the first executable stmt in a block
        if(argc < 3 || !(*argv[1] == ss[0] || *argv[1] == ss[1])) error("Syntax");
        if(argc%2 == 0) error("Syntax");

        r = getint(argv[0], 0, 255);                                // evaluate the expression controlling the statement
        if(r == 0 || r > argc/2) return;                            // microsoft say that we just go on to the next line

        if(*argv[1] == ss[1]) {
            // this is a GOSUB, same as a GOTO but we need to first push the return pointer
            if(gosubindex >= MAXGOSUB) error("Too many nested GOSUB");
              errorstack[gosubindex] = CurrentLinePtr;
            gosubstack[gosubindex++] = nextstmt;
            LocalIndex++;
        }

        if(isnamestart(*argv[r*2]))
            nextstmt = findlabel(argv[r*2]);                        // must be a label
        else
            nextstmt = findline(getinteger(argv[r*2]), true);       // try for a line number
    }
    IgnorePIN = false;
}


// utility routine used by DoDim() below and other places in the interpreter
// checks if the type has been explicitly specified as in DIM FLOAT A, B, ... etc
char *CheckIfTypeSpecified(char *p, int *type, int AllowDefaultType) {
    char *tp;

    if((tp = checkstring(p, "INTEGER")) != NULL)
        *type = T_INT | T_IMPLIED;
    else if((tp = checkstring(p, "STRING")) != NULL)
        *type = T_STR | T_IMPLIED;
    else if((tp = checkstring(p, "FLOAT")) != NULL)
        *type = T_NBR | T_IMPLIED;
    else {
        if(!AllowDefaultType) error("Variable type");
        tp = p;
        *type = DefaultType;                                        // if the type is not specified use the default
    }
    return tp;
}



static char *SetValue(char *p, int t, void *v, int string_length) {
    MMFLOAT f;
    MMINT integer;
    char *s, TempCurrentSubFunName[MAXVARLEN + 1];

    strcpy(TempCurrentSubFunName, CurrentSubFunName);               // save the current sub/fun name
    if(t & T_STR) {
        p = evaluate(p, &f, &integer, &s, &t, true);
        if((unsigned char)*s > string_length) error("String too long");
        Mstrcpy(v, s);
    }
    else if(t & T_NBR) {
        p = evaluate(p, &f, &integer, &s, &t, false);
        if(t & T_NBR)
            (*(MMFLOAT *)v) = f;
        else
            (*(MMFLOAT *)v) = (MMFLOAT)integer;
    } else {
        p = evaluate(p, &f, &integer, &s, &t, false);
        if(t & T_INT)
            (*(MMINT *)v) = integer;
        else
            (*(MMINT *)v) = FloatToInteger(f);
    }
    strcpy(CurrentSubFunName, TempCurrentSubFunName);               // restore the current sub/fun name
    return p;
}



// define a variable
// DIM [AS INTEGER|FLOAT|STRING] var[(d1 [,d2,...]] [AS INTEGER|FLOAT|STRING] [, ..., ...]
// LOCAL also uses this function the routines only differ in that LOCAL can only be used in a sub/fun
void MIPS16 cmd_dim(void) {
    int i, j, k, type, typeSave, ImpliedType = 0, VIndexSave, StaticVar = false;
    char *p, chSave, *chPosit;
    char VarName[STRINGSIZE];
    void *v, *tv;

    if(*cmdline == tokenAS) cmdline++;                              // this means that we can use DIM AS INTEGER a, b, etc
    p = CheckIfTypeSpecified(cmdline, &type, true);                 // check for DIM FLOAT A, B, ...
    ImpliedType = type;
    {                                                               // getargs macro must be the first executable stmt in a block
        getargs(&p, (MAX_ARG_COUNT * 2) - 1, ",");
        if((argc & 0x01) == 0) error("Syntax");

        for(i = 0; i < argc; i += 2) {
#if defined(MCP)
            int record_type = 0;
            type = ImpliedType;
#endif
            p = skipvar(argv[i], false);                            // point to after the variable
            while(!(*p == 0 || *p == tokenAS || *p == '\'' || *p == tokenEQUAL))
                p++;                                                // skip over a LENGTH keyword if there and see if we can find "AS"
            chSave = *p; chPosit = p; *p = 0;                       // save the char then terminate the string so that LENGTH is evaluated correctly
            if(chSave == tokenAS) {                                 // are we using Microsoft syntax (eg, AS INTEGER)?
                if(ImpliedType & T_IMPLIED) error("Type specified twice");
                p++;                                                // step over the AS token
                p = CheckIfTypeSpecified(p, &type, true);           // and get the type
#if defined(MCP)
                if(!(type & T_IMPLIED)) {
                    record_type = McpRecordType(&p);
                    if(!record_type) error("Variable type");
                    checkend(skipvar(argv[i], false));
                    skipspace(p);
                    if(*p != tokenEQUAL) checkend(p);
                }
#else
                if(!(type & T_IMPLIED)) error("Variable type");
#endif
            }

            if(cmdtoken == GetCommandValue("Local")) {
                if(LocalIndex == 0) error("Invalid here");
                type |= V_LOCAL;                                    // local if defined in a sub/fun
            }

            if(cmdtoken == GetCommandValue("Static")) {
                if(LocalIndex == 0) error("Invalid here");
                // create a unique global name
                if(*CurrentInterruptName)
                    strcpy(VarName, CurrentInterruptName);          // we must be in an interrupt sub
                else
                    strcpy(VarName, CurrentSubFunName);             // normal sub/fun
                for(k = 1; k <= MAXVARLEN; k++)
					if(!isnamechar(VarName[k])) {
						VarName[k] = 0;                             // terminate the string on a non valid char
						break;
					}
                if(strlen(VarName) + strlen(argv[i]) >= sizeof(VarName))
                    error("Variable declaration too long");
                strcat(VarName, argv[i]);                           // by prefixing the var name with the sub/fun name
                StaticVar = true;
            } else
                strcpy(VarName, argv[i]);

#if defined(MCP)
            v = record_type ? McpDeclareRecord(VarName, (type & V_LOCAL) | V_NOFIND_NULL, record_type)
                            : findvar(VarName, type | V_NOFIND_NULL);
#else
            v = findvar(VarName, type | V_NOFIND_NULL);             // check if the variable exists
#endif
            typeSave = type;
            VIndexSave = VarIndex;
            if(v == NULL) {                                         // if not found
#if defined(MCP)
                v = record_type ? McpDeclareRecord(VarName, (type & V_LOCAL) | V_DIM_VAR, record_type)
                                : findvar(VarName, type | V_DIM_VAR);
#else
                v = findvar(VarName, type | V_FIND | V_DIM_VAR);    // create the variable
#endif
                type = TypeMask(vartbl[VarIndex].type);
                VIndexSave = VarIndex;
                *chPosit = chSave;                                  // restore the char previously removed
#if defined(MCP)
                if(StaticVar) vartbl[VIndexSave].type |= T_STATIC;
#endif
                if(vartbl[VarIndex].dims[0] == -1) error("Array dimensions");
                if(ArrayHasDimension(vartbl[VarIndex].dims[0])) {
                    DimUsed = true;                                 // prevent OPTION BASE from being used
                    v = vartbl[VarIndex].val.s;
                }
                while(*p && *p != '\'' && tokenfunction(*p) != op_equal) p++;   // search through the line looking for the equals sign
                if(tokenfunction(*p) == op_equal) {
                    p++;                                            // step over the equals sign
                    skipspace(p);
#if defined(MCP)
                    if(record_type) {
                        size_t count = 1;
                        for(k = 0; k < MAXDIM && vartbl[VIndexSave].dims[k]; k++)
                            count *= ArrayExtent(vartbl[VIndexSave].dims[k]);
                        McpInitRecords(p, v, record_type, count);
                    } else
#endif
                    if(ArrayHasDimension(vartbl[VarIndex].dims[0]) && *p == '(') {
                        // calculate the overall size of the array
                        for(j = 1, k = 0; k < MAXDIM && vartbl[VIndexSave].dims[k]; k++) {
                            j *= ArrayExtent(vartbl[VIndexSave].dims[k]);
                        }
                        do {
                            p++;                                    // step over the opening bracket or terminating comma
                            p = SetValue(p, type, v, vartbl[VIndexSave].size);
                            if(type & T_STR) v = (char *)v + vartbl[VIndexSave].size + 1;
                            if(type & T_NBR) v = (char *)v + sizeof(MMFLOAT);
                            if(type & T_INT) v = (char *)v + sizeof(MMINT);
                            skipspace(p); j--;
                        } while(j > 0 && *p == ',');
                        if(*p != ')') error("Number of initialising values");
                        if(j != 0) error("Number of initialising values");
                    } else
                        SetValue(p, type, v, vartbl[VIndexSave].size);
                }
                type = ImpliedType;
            } else {
                if(!StaticVar) error("$ already declared", VarName);
            }


            // if it is a STATIC var create a local var pointing to the global var
            if(StaticVar) {
#if defined(MCP)
                if(record_type) {
                    McpDeclareRecord(argv[i], V_LOCAL | V_DIM_VAR | V_RECORD_ALIAS, record_type);
                    vartbl[VarIndex].val.s = vartbl[VIndexSave].val.s;
                    continue;
                }
#endif
                tv = findvar(argv[i], typeSave | V_LOCAL | V_NOFIND_NULL);                        // check if the local variable exists
                if(tv != NULL) error("$ already declared", argv[i]);
                tv = findvar(argv[i], typeSave | V_LOCAL | V_FIND | V_DIM_VAR);                   // create the variable
                if(ArrayHasDimension(vartbl[VIndexSave].dims[0]) || (vartbl[VIndexSave].type & T_STR)) {
                    FreeMemory(tv);                                                               // we don't need the memory allocated to the local
                    vartbl[VarIndex].val.s = vartbl[VIndexSave].val.s;                            // point to the memory of the global variable
                } else
                    vartbl[VarIndex].val.ia = &(vartbl[VIndexSave].val.i);                        // point to the data of the variable
                vartbl[VarIndex].type = vartbl[VIndexSave].type | T_PTR;                          // set the type to a pointer
                vartbl[VarIndex].size = vartbl[VIndexSave].size;                                  // just in case it is a string copy the size
                for(j = 0; j < MAXDIM; j++) vartbl[VarIndex].dims[j] = vartbl[VIndexSave].dims[j];// just in case it is an array copy the dimensions
            }
        }
    }
}




void MIPS16 cmd_const(void) {
    char *p;
    void *v;
    int i, type;

  getargs(&cmdline, (MAX_ARG_COUNT * 2) - 1, ",");                  // getargs macro must be the first executable stmt in a block
  if((argc & 0x01) == 0) error("Syntax");

    for(i = 0; i < argc; i += 2) {
        p = skipvar(argv[i], false);                                // point to after the variable
        skipspace(p);
        if(tokenfunction(*p) != op_equal) error("Syntax");          // must be followed by an equals sign
        p++;                                                        // step over the equals sign
        type = T_NOTYPE;
        v = DoExpression(p, &type);                                 // evaluate the constant's value
        type = TypeMask(type);
        type |= V_FIND | V_DIM_VAR | T_CONST | T_IMPLIED;
        if(LocalIndex != 0) type |= V_LOCAL;                        // local if defined in a sub/fun
        findvar(argv[i], type);                                     // create the variable
        if(vartbl[VarIndex].dims[0] != 0) error("Invalid constant");
        if(TypeMask(vartbl[VarIndex].type) != TypeMask(type)) error("Invalid constant");
        else {
            if(type & T_NBR) vartbl[VarIndex].val.f = *(MMFLOAT *)v; // and set its value
            if(type & T_INT) vartbl[VarIndex].val.i = *(MMINT *)v;
            if(type & T_STR) Mstrcpy(vartbl[VarIndex].val.s, (char *)v);
        }
    }
}




void cmd_erase(void) {
    int i,j,k, len;
    char p[MAXVARLEN + 1], *s, *x;

    getargs(&cmdline, (MAX_ARG_COUNT * 2) - 1, ",");                // getargs macro must be the first executable stmt in a block
    if((argc & 0x01) == 0) error("Argument count");

    for(i = 0; i < argc; i += 2) {
#if defined(MCP)
        char *tail = argv[i];
        if(!isnamestart(*tail)) error("Variable name");
        while(isnamechar(*tail) && *tail != '.') tail++;
        len = tail - argv[i];
        if(len > MAXVARLEN) error("Variable name too long");
        memcpy(p, argv[i], len);
        p[len] = 0;
        if(*tail == '$' || *tail == '%' || *tail == '!') tail++;
        checkend(tail);
#else
        strcpy((char *)p, argv[i]);
        while(!isnamechar(p[strlen(p) - 1])) p[strlen(p) - 1] = 0;
#endif

        makeupper(p);                                               // all variables are stored as uppercase
        for(j = 0; j < varcnt; j++) {
            s = p;  x = vartbl[j].name; len = strlen(p);
            while(len > 0 && *s == *x) {                            // compare the variable to the name that we have
                len--; s++; x++;
            }
            if(!(len == 0 && (*x == 0 || strlen(p) == MAXVARLEN))) continue;

            // found the variable
#if defined(MCP)
            if(vartbl[j].type & T_PTR) error("Cannot erase a referenced variable");
            int has_storage = (vartbl[j].type & (T_STR | T_RECORD)) || ArrayHasDimension(vartbl[j].dims[0]);
            if((vartbl[j].type & T_RECORD) || ArrayHasDimension(vartbl[j].dims[0]))
                McpCheckArrayStorage(j);
            if(has_storage) FreeMemory(vartbl[j].val.s);
            McpUnindexVariable(j);
#else
            FreeMemory(vartbl[j].val.s);                            // free the memory, note that FreeMemory() will ignore an invalid argument
#endif
            vartbl[j].type = T_NOTYPE;                              // empty slot
            *vartbl[j].name = 0;                                    // safety precaution
            for(k = 0; k < MAXDIM; k++) vartbl[j].dims[k] = 0;      // and again
            if(j == varcnt - 1) { j--; varcnt--; }
            break;
        }
        if(j == varcnt) error("Cannot find $", p);
    }
}




void cmd_auto(void) {
//	getargs(&cmdline, 3, ",");
//	if(CurrentLinePtr) error("Invalid in a program");
//	if(argc == 0) {													// if there are no arguments just stuff the lines into program memory
//		ClearRuntime();												// clear any leftovers from the previous program
//		while(1) {													// while forever (actually until CTRL-C)
//			*inpbuf = 0;											// clear the input buffer
//			EditInputLine();										// get the input
//			tokenise(false);										// turn into executable code
//			AddProgramLine(true);		                            // add to program memory
//		}
//	}
//
//	if(argc == 2) error("Invalid syntax");
//	if(argc >= 1) autoNext = getinteger(argv[0]);
//	if(argc == 3) autoIncr = getinteger(argv[2]);
//	autoOn = true;
}





/***********************************************************************************************
utility functions used by the various commands
************************************************************************************************/


// utility function used by llist() below
// it copys a command or function honouring the case selected by the user
void strCopyWithCase(char *d, char *s) {
    if(Option.Listcase == CONFIG_LOWER) {
        while(*s) *d++ = tolower(*s++);
    } else if(Option.Listcase == CONFIG_UPPER) {
        while(*s) *d++ = toupper(*s++);
    } else {
        while(*s) *d++ = *s++;
    }
    *d = 0;
}


// list a line into a buffer (b) given a pointer to the beginning of the line (p).
// the returned string is a C style string (terminated with a zero)
// this is used by cmd_list(), cmd_edit() and cmd_xmodem()
char MIPS16 *llist(char *b, char *p) {
    int i, firstnonwhite = true;
    char *b_start = b;

    while(1) {
        if(*p == T_NEWLINE) {
            p++;
            firstnonwhite = true;
            continue;
        }

        if(*p == T_LINENBR) {
#if defined(MCP)
            if(b - b_start > STRINGSIZE - 7) error("Line is too long to list");
#endif
            i = (((p[1]) << 8) | (p[2]));                           // get the line number
            p += 3;                                                 // and step over the number
            IntToStr(b, i, 10);
            b += strlen(b);
            if(*p != ' ') *b++ = ' ';
            }

        if(*p == T_LABEL) {                                         // got a label
#if defined(MCP)
            if(b - b_start + p[1] + 2 >= STRINGSIZE) error("Line is too long to list");
#endif
            for(i = p[1], p += 2; i > 0; i--)
                *b++ = *p++;                                        // copy to the buffer
            *b++ = ':';                                             // terminate with a colon
            if(*p && *p != ' ') *b++ = ' ';                         // and a space if necessary
            firstnonwhite = true;
            }                                                       // this deliberately drops through in case the label is the only thing on the line

        if(*p >= C_BASETOKEN) {
            if(firstnonwhite) {
                if(*p == GetCommandValue("Let"))
                    *b = 0;                                         // use nothing if it LET
                else {
#if defined(MCP)
                    if((size_t)(b - b_start) + strlen(commandname(*p)) + 1 >= STRINGSIZE)
                        error("Line is too long to list");
#endif
                    strCopyWithCase(b, commandname(*p));            // expand the command (if it is not LET)
                    b += strlen(b);                                 // update pointer to the end of the buffer
                    if(isalpha(*(b - 1))) *b++ = ' ';               // add a space to the end of the command name
                }
                firstnonwhite = false;
            } else {                                                // not a command so must be a token
#if defined(MCP)
                if((size_t)(b - b_start) + strlen(tokenname(*p)) >= STRINGSIZE)
                    error("Line is too long to list");
#endif
                strCopyWithCase(b, tokenname(*p));                  // expand the token
                b += strlen(b);                                     // update pointer to the end of the buffer
                if(*p == tokenTHEN || *p == tokenELSE)
                    firstnonwhite = true;
                else
                    firstnonwhite = false;
            }
            p++;
            continue;
        }

        // hey, an ordinary char, just copy it to the output
        if(*p) {
#if defined(MCP)
            if(b - b_start >= STRINGSIZE - 1) error("Line is too long to list");
#endif
            *b = *p;                                                // place the char in the buffer
            if(*p != ' ') firstnonwhite = false;
            p++;  b++;                                              // move the pointers
            continue;
        }

        // at this point the char must be a zero
        // zero char can mean both a separator or end of line
        if(!(p[1] == T_NEWLINE || p[1] == 0)) {
#if defined(MCP)
            if(b - b_start >= STRINGSIZE - 1) error("Line is too long to list");
#endif
            *b++ = ':';                                             // just a separator
            firstnonwhite = true;
            p++;
            continue;
        }

        // must be the end of a line - so return to the caller
        while(b > b_start && *(b-1) == ' ') --b;                    // eat any spaces on the end of the line
        *b = 0;                                                     // terminate the output buffer
        return ++p;
    } // end while
}



void execute_one_command(char *p) {
    CheckAbort();
#if defined(MCP) && defined(MCP_BYTECODE)
    McpVmInline(p);
#else
    int cmd, i;

    targ = T_CMD;
    skipspace(p);                                                   // skip any whitespace
    if(*p >= C_BASETOKEN && *p - C_BASETOKEN < CommandTableSize - 1 && (commandtbl[*p - C_BASETOKEN].type & T_CMD)) {
        cmd = *p  - C_BASETOKEN;
        if(*p == GetCommandValue("While") || *p == GetCommandValue("Do") || *p == GetCommandValue("For")) error("Invalid inside THEN ... ELSE") ;
        cmdtoken = *p;
        cmdline = p + 1;
        skipspace(cmdline);
        commandtbl[cmd].fptr();                                     // execute the command
    } else {
        if(!isnamestart(*p)) error("Invalid character");
        i = FindSubFun(p, false);                                   // it could be a defined command
        if(i >= 0)                                                  // >= 0 means it is a user defined command
            DefinedSubFun(false, p, i, NULL, NULL, NULL, NULL);
        else
            error("Unknown command");
    }
#endif
    ClearTempMemory();                                              // at the end of each command we need to clear any temporary string vars
}
