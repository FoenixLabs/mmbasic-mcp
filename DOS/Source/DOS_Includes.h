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


// redefine the standard float routines used in MMBasic to their double versions
//#if MMFLOAT == double
    #define powf pow
    #define log10f log10
    #define floorf floor
    #define fabsf fabs
    #define atanf atan
    #define cosf cos
    #define expf exp
    #define logf log
    #define sinf sin
    #define sqrtf sqrt
    #define tanf tan
//#endif

#define forever 1
#define true  1
#define false   0

// global variables used in MMBasic but must be maintained outside of the interpreter
extern char *StartEditPoint;
extern int StartEditChar;
extern int ExitMMBasicFlag;
extern char *InterruptReturn;
extern int WatchdogSet, IgnorePIN, InterruptUsed;
extern int MMCharPos;


#define FONT_BUILTIN_NBR 0
#define FONT_TABLE_SIZE 0

#define getConsole  MMInkey

// functions not used in the DOS version... so make them go away
#define SaveOptions()    {}
#define ClearSavedVars()    {}
#define uSec(a)  {}
#define TestStackOverflow()  {}
#define LoadOptions()   {}

#define VCHARS  25                // nbr of lines in the DOS box (used in LIST)
#define ClearExternalIO()         // same

#define FILENAME_LENGTH 12
#define NBRERRMSG 17              // number of file error messages

#define BLACK   0
#define GRAY  8
#define BLUE  1
#define BBLUE   9
#define GREEN   2
#define BGREEN    10
#define CYAN  3
#define BCYAN   11
#define RED   4
#define BRED  12
#define PURPLE    5
#define BPURPLE 13
#define YELLOW    6
#define BYELLOW 14
#define WHITE   7
#define BWHITE    15


// console related I/O
int MMInkey(void);
int MMgetchar(void);
char MMputchar(char c);

void CheckAbort(void);
extern char *CFunctionFlash, *CFunctionLibrary, **FontTable;

// misc
extern char *GetIntAddress(char *p);
extern int check_interrupt(void);
extern void FlashWriteInit(char *p, int nbr);
extern void dump(char *p, int nbr);
extern void GetConsoleSize(void);
extern void DOSColour(int fc, int bc);
extern void DOSCursor(int x, int y);
extern char *GetEnvPath(char *env);
extern long long int mSecTimer;
