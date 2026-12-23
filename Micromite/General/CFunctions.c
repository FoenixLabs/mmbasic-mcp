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


#include "../../Version.h"


// these are floating point operators that can be used by CFunctions via CallTable[] (below)
float FMul(float a, float b){ return a * b; }
float FAdd(float a, float b){ return a + b; }
float FSub(float a, float b){ return a - b; }
float FDiv(float a, float b){ return a / b; }
int   FCmp(float a,float b){if(a>b) return 1;else if(a<b)return -1; else return 0;}
float IntToFloat(long long int a){ return a; }
float LoadFloat(unsigned long c){union ftype{ unsigned long a; float b;}f;f.a=c;return f.b; }
long long int CFunctionFloatToInt64(float x) {return FloatToInt64(x); }
void CFunctionFloatToStr(char *p, float f, int m, int n, unsigned char ch) { FloatToStr(p, f, m, n, ch); }

#if !defined(MX170)                                                 // the non MX170 implementations has these redefined as double floats and CFunctions can only work with floats
    #undef powf
    #undef atanf
    #undef logf
    #undef sinf
#endif

//Vector to CFunction static RAM
#define CFUNCRAM_SIZE   256
int CFuncRam[CFUNCRAM_SIZE/sizeof(int)];

//Vector to CFunction routine called every mSec
unsigned int CFuncmSec = NULL;

//Vector to CFunction routine called on timer1 interrupts
unsigned int CFuncT1 = NULL;

//Vector to CFunction routine called on timer5 interrupts
unsigned int CFuncT5 = NULL;

//Vector to CFunction routine called every command (ie, from the BASIC interrupt checker)
unsigned int CFuncInt = NULL;

//Vector to CFunction routine called by the interrupt 2 handler
unsigned int CFuncInt2 = NULL;

void CallExecuteProgram(char *p);

// jump table so that CFunctions can access certain internal MMBasic functions
// this is placed at the start of the flash memory space
__attribute__((address(0x9D000000))) const void * const CallTable[] = { (void *)&ClockSpeed,
                                                                        (void *)uSec,
                                                                        (void *)putConsole,
                                                                        (void *)getConsole,
                                                                        (void *)ExtCfg,
                                                                        (void *)ExtSet,
                                                                        (void *)ExtInp,
                                                                        (void *)PinSetBit,
                                                                        (void *)PinRead,
                                                                        (void *)GetPortAddr,
                                                                        (void *)GetPinBit,
                                                                        (void *)MMPrintString,
                                                                        (void *)IntToStr,
                                                                        (void *)CFunctionFloatToStr,
                                                                        (void *)CheckAbort,
                                                                        (void *)GetMemory,
                                                                        (void *)GetTempMemory,
                                                                        (void *)FreeMemory,
                                                                        (void *)&DrawRectangle,
                                                                        (void *)&DrawBitmap,
                                                                        (void *)DrawLine,
                                                                        (void *)FontTable,
                                                                        (void *)FMul,
                                                                        (void *)FAdd,
                                                                        (void *)FSub,
                                                                        (void *)FDiv,
                                                                        (void *)FCmp,
                                                                        (void *)sinf,
                                                                        (void *)logf,
                                                                        (void *)powf,
                                                                        (void *)atanf,
                                                                        (void *)CFunctionFloatToInt64,
                                                                        (void *)IntToFloat,
                                                                        (void *)&CFuncmSec,
                                                                        (void *)&ExtCurrentConfig,
                                                                        (void *)CFuncRam,
                                                                        (void *)&Option,
                                                                        (void *)&HRes,
                                                                        (void *)&VRes,
                                                                        (void *)&LoadFloat,
                                                                        (void *)SoftReset,
                                                                        (void *)&CFuncInt,
                                                                        (void *)&ScrollLCD,
                                                                        (void *)&CFuncT1,
                                                                        (void *)&CFuncT5,
                                                                        (void *)CallExecuteProgram,
                                                                        (void *)SaveProgramToFlash,
                                                                        (void *)error,
                                                                        (void *)&ProgMemory,
                                                                        (void *)ClearProgram,
                                                                        (void *)llist,
                                                                        (void *)&CFuncInt2,
                                                                        (void *)&vartbl,
                                                                        (void *)&varcnt,
                                                                        (void *)&GetTouchAxis,
                                                                        (void *)&DrawBuffer,
                                                                        (void *)&ReadBuffer
                                                                       };

/*******************************************************************************************************************
 Code to execute a CFunction saved in flash
*******************************************************************************************************************/

// used by CallCFunction() below to find a CFunction or CSub in program flash or the library
unsigned int *FindCFunction(unsigned int *p, char *CmdPtr) {
    while(*p != 0xffffffff) {
        if(*p++ == (unsigned int)CmdPtr) return p;
        p += (*p + 4) / sizeof(unsigned int);
    }
    return p;
}


long long int CallCFunction(char *CmdPtr, char *ArgList, char *DefP, char *CallersLinePtr) {
    void *arg[10] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
    int typ[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
#if !defined(MX170)
    MMFLOAT *ffarg[10] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
#endif
    long long int ret, i64[10];
    float ff[10];
    char *pp;
    int i, type;
    unsigned int *p;
    MMFLOAT ftmp;

    // find the C code in flash
    if(*CmdPtr == cmdCFUN && *ArgList != '(') error("Syntax");      // check that a CFunction has an opening bracket
    if(*ArgList == '(') ArgList++;                                  // and step over it
    p = FindCFunction((unsigned int *)CFunctionFlash, CmdPtr);      // search through the program flash looking for a match to the function being called
    if(*p == 0xffffffff && CFunctionLibrary != NULL)
        p = FindCFunction((unsigned int *)CFunctionLibrary, CmdPtr);// if unsuccessful search the library area
    if(*p == 0xffffffff) error("Internal fault (sorry)");

    // next, get the argument types (if specified)
    {  // first copy the type list to a buffer and trim the following closing bracket (if there)
        char buf[MAXSTRLEN];
        char *p = buf;
        if(*DefP == '(') DefP++;
        while(*DefP && *DefP != ')' && *DefP != '\'') *p++ = *DefP++;
        *p = 0;
        p = buf;
        skipspace(p);
        CheckIfTypeSpecified(p, &i, true);
        if(i != DefaultType) {
            // if there is a type list get each entry
            getargs(&p, 19, ",");
            for(i = 0; i < argc; i+=2) {                            // get each definition
                CheckIfTypeSpecified(argv[i], &typ[i/2], false);
                typ[i/2] &= ~T_IMPLIED;
            }
        }
    }

    // we have found the CFunction or CSub and the types on its command line
    CurrentLinePtr = CallersLinePtr;                                // report errors at the caller
    if(*ArgList != ')') {
        getargs(&ArgList, 19, ",");                                 // expand the command line of the caller
        if(argc % 2 == 0) error("Syntax");
        for(i = 0; i < argc; i += 2) {
            // if this is a straight variable we want to pass a pointer to its value in RAM
            if(isnamestart(*argv[i]) && (*skipvar(argv[i], false) == 0 || *skipvar(argv[i], false) == ')') && !(FindSubFun(argv[i], 1) >= 0 && strchr(argv[i], '(') != NULL)) {
                arg[i/2] = findvar(argv[i], V_FIND | V_EMPTY_OK /* | V_NOFIND_ERR */ );   // if the argument
                if(typ[i/2] != 0 && !(TypeMask(vartbl[VarIndex].type) & typ[i/2])) error("Incompatible type");
#if !defined(MX170)
                // if we are using double floats we must make special provision when a non array float variable is in the argument list (we don't touch arrays of floats)
                if(typ[i/2] == T_NBR && vartbl[VarIndex].dims[0] == 0) {
                  ffarg[i/2] = (MMFLOAT *)arg[i/2];                 // save a pointer to the arg
                  ff[i/2] = *(MMFLOAT *)arg[i/2];                   // convert to a single precision value and save for the CFun
                    arg[i/2] = &ff[i/2];                            // place a pointer to it in the CFun's parameter list
                }
#endif
            } else {
                // else it must be an expression of some sort
                // get the value based on the type specified in the definition
                switch(typ[i/2]) {
                    case T_INT: i64[i/2] = getinteger(argv[i]);
                                arg[i/2] = &i64[i/2];
                                break;
                    case T_NBR: ftmp = getnumber(argv[i]);
                                ff[i/2] = ftmp;
                                arg[i/2] = &ff[i/2];
                                break;
                    case T_STR: arg[i/2] = GetTempStrMemory();
                                Mstrcpy(arg[i/2], getstring(argv[i]));
                                break;
                    default:    // the type has not been specified (old style CFunction)
                                type = T_NOTYPE;
                                evaluate(argv[i], &ftmp, &i64[i/2], &pp, &type, false);
                                ff[i/2] = ftmp;
                                if(type & T_NBR) {
                                    arg[i/2] = &ff[i/2];
                                } else if(type & T_INT)
                                    arg[i/2] = &i64[i/2];
                                else {
                                    arg[i/2] = GetTempStrMemory();
                                    Mstrcpy(arg[i/2], pp);
                                }
                                break;
                }
            }
        }
    }
    p++;      // step over the size word

    // run the function in flash
    i = *p++;
    ret = ((long long int (*)(void *, void *, void *, void *, void *, void *, void *, void *, void *, void *)) (p + i)) (arg[0], arg[1], arg[2], arg[3], arg[4], arg[5], arg[6], arg[7], arg[8], arg[9]);              // run the CFunction

#if !defined(MX170)
    // if we have a double float variable as an argument we must copy the CFun's possible return value back into that variable
    for(i = 0; i < 10; i++) {
        if(ffarg[i] != NULL) {
            *ffarg[i] = ff[i];                                      // convert the single precision arg back to a double
            RoundDoubleFloat(ffarg[i]);
        }
    }
#endif
    return ret;
}



#if !defined(MX170)
// single to double conversion is not exact and we can end up with a number slightly different from the original
// for example single precision 52.9 will be converted to 52.09999846554
// as a result, after converting the number we need to round it to single precision resolution (ie, 6 significant digits)
// so that it correctly represents the original single precision number (bloody floats are a pain in the neck).
void RoundDoubleFloat(MMFLOAT *ff) {
    int exp;
    long long int n;
    if(*ff != 0) {
        exp  = floorl(log10l(fabsl(*ff)));
        if(exp > 6 && exp < 16) {
            n = powl(10, exp - 6);
            *ff = FloatToInt64(*ff / n);
            *ff *= n;
        } else if(exp < 6 && exp > -6) {
            n = powl(10, 6 - exp);
            *ff = FloatToInt64(*ff * n);
            *ff /= n;
        } else if(exp == 6){
            *ff = FloatToInt64(*ff);
        }
    }
}
#endif



// If the CFuncmSec vector is set then call the CFunction
void CallCFuncmSec(void){
    typedef void func(void);
    func* f=(func*)(void *)CFuncmSec;
    f();
}


void CallCFuncT1(void){
    typedef void func(void);
    func* f=(func*)(void *)CFuncT1;
    f();
}


#if defined(MX470)
void CallCFuncT5(void){
    typedef void func(void);
    func* f=(func*)(void *)CFuncT5;
    f();
}
#endif


// If the CFuncmInt vector is set then call the CFunction
void CallCFuncInt(void){
    typedef void func(void);
    func* f=(func*)(void *)CFuncInt;
    f();
}

// If the CFuncmInt2 vector is set then call the CFunction
void CallCFuncInt2(void){
    typedef void func(void);
    func* f=(func*)(void *)CFuncInt2;
    f();
}

// save the interpreter state if re entering it
void CallExecuteProgram(char *p) {
    char *nextstmtSaved = nextstmt;
    LocalIndex++;
    ExecuteProgram(p);
    nextstmt = nextstmtSaved;
    LocalIndex--;
    TempMemoryIsChanged = true;                                     // signal that temporary memory should be checked
}
