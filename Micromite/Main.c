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

/*****************************************************************************************************************************
This is the main source file for the Micromite project.

Development Environment
    To compile this you need:
     - Microchip MPLAB X IDE V4.25 or later (www.microchip.com)
     - Microchip XC32 C Compiler V1.33 full version or running in evaluation mode (www.microchip.com)

 NOTE:  If you are using a later compiler version you might need to download and separately install the Microchip
        PIC32 Peripheral Library.  This is because Microchip has warned that this functionality will be removed in
        future compiler releases.

You must use the MPLAB X project files distributed with this source as it has many customised settings.

Micromite:
==========
You should compile for the PIC32MX170F128D (44-pin chip) but the resultant hex file will run on either the
PIC32MX170F128B (28-pin chip) or the PIC32MX170F128D (44-pin chip) as the firmware automatically reconfigures
itself as required.

Note that you cannot use the free edition of the XC32 compiler because a high level of optimisation is used.

Micromite Plus:
===============
You should compile for the PIC32MX470F512H (100-pin chip) but the resultant hex file will run on either the
PIC32MX470F512L (64-pin chip) or the PIC32MX470F512H (100-pin chip) as the firmware automatically reconfigures
itself as required.

Note that if you use the free edition of the XC32 compiler you will need to:
  - Change the optimisation for gcc to -O1 (level 1).
  - Go through the source and delete the qualifier MIPS16 which is placed in front of some functions.
  - When the source is compiled with a lower optimisation it might not fit in the available flash and in
    that case you will have to reduce the amount of flash allocated to the BASIC program. You do this by
    adjusting the value assigned to PROG_FLASH_SIZE which is defined in Flash.h



----------------------- PIC32 HARDWARE --------------------------
Interrupts.......................................................
PRIORITY     DESCRIPTION                    MAX SPEED
   7         Not Used
   6         COM2 serial interface          up to every 17us when open (not used in the MX470)
   5         I2C interface                  ?
   4         Not Used
   3         Console and serial interfaces  every 40 uS when receiving a char
   2         Counting pins (15 to 18)       up to every 5us
   1         MMBasic clocks and timers      every 500us (MX470) or mSec (MX170)

If you modify these priorities then you must also adjust the code of lower priority interrupts
to take into account that something like LATBbits.LATB4 = 1 is a macro and not not an atomic operation
and a higher interrupt might change PORTB while the macro is being executed.

Timers...........................................................
TIMER NBR    DESCRIPTION                           INTERRUPT
  core       Used by the uSec() macro                  no
   1         IR Decoder -or- CFunction -or- Audio      yes if used by a CFunction or Audio
   2         Used by PWM channel 1                     no
   3         Used by PWM channel 2                     no
   4         MMBasic clocks and timers                 yes
   5         MX170: COM2 serial interface              yes
             On the MX470 a CFunction can use timer 5


********************************************************************************************************************************/


#define DEFINE_PINDEF_TABLE                                         // this will create the PinDef tables defined in IOPorts.h
#include "../Version.h"


// global variables used in MMBasic but must be maintained outside of the interpreter
int MMCharPos;
volatile int MMAbort = false;
char *InterruptReturn = NULL;

struct s_PinDef *PinDef;

char BreakKey = BREAK_KEY;                                          // defaults to CTRL-C.  Set to zero to disable the break function
char IgnorePIN = false;
char WatchdogSet = false;

extern void InitProcessor(void);

int BasicRunning = false;


#if defined(MX170)
    #include "MX170/Configuration_Bits.h"                           // config pragmas
#elif defined(MX470)
    int PromptFont, PromptFC, PromptBC;                             // the font and colours selected at the prompt
    #include "MX470/Configuration_Bits.h"                           // config pragmas
#endif


int main(int argc, char* argv[]) {
    int i;
    static int ErrorInPrompt;

    if((RCON & 0b11000) == 0b11000) __asm__ ("eret");               // quick check if watchdog and sleep bits are set.  If so exit and let the CPU SLEEP command handle it
    ClearEventWDT();                                                // clear the watchdog

    InitProcessor();                                                // do the setup stuff specific to the particular chip
    InitBasic();

    #if defined(MX470)
        if(_excep_cause != CAUSE_DISPLAY) {
            i = _excep_cause;
            _excep_cause = CAUSE_DISPLAY;
            InitDisplaySSD();                                       // setup the SSD display early in case it is being used as the console output
            _excep_cause = i;
        }
    #endif

    BasicRunning = true;
    ErrorInPrompt = false;

    WatchdogSet = false;
    if(RCON & 0x0040) {                                             // this will only happen if we had a software triggered reset
        if(!(_excep_code == RESET_COMMAND || _excep_code == RESTART_NOAUTORUN || _excep_code == RESTART_DOAUTORUN)) {
            if(_excep_code == WATCHDOG_TIMEOUT) {
                WatchdogSet = true;                                 // remember if it was a watchdog timeout
                MMPrintString("\r\n\nWatchdog timeout");
            } else if(_excep_code != PIN_RESTART) {
                if(_excep_cause != CAUSE_NOTHING) {
                    if(_excep_cause == CAUSE_MMSTARTUP)
                        MMPrintString("\r\n\nError in MM.STARTUP");
                    else {
                        MMPrintString("\r\n\nOption error - Cleared OPTION ");
                        switch(_excep_cause) {
                            case CAUSE_DISPLAY:     MMPrintString("LCDPANEL"); Option.DISPLAY_TYPE = 0;             break;
    #if defined(MX470)
                            case CAUSE_FILEIO:      MMPrintString("SDCARD");   Option.SDCARD_CS = 0;                break;
                            case CAUSE_KEYBOARD:    MMPrintString("KEYBOARD"); Option.KeyboardConfig = NO_KEYBOARD; break;
                            case CAUSE_RTC:         MMPrintString("RTC");      Option.RTC_Data = 0;                 break;
    #endif
                            case CAUSE_TOUCH:       MMPrintString("TOUCH");    Option.TOUCH_CS = 0;                 break;
                        }
                        SaveOptions();
                    }
                } else {
                    MMPrintString("\r\n\nCPU exception #");
                    IntToStrPad(inpbuf, _excep_code, '0', 1, 10); MMPrintString(inpbuf);
#if defined(MX470)
                    switch(_excep_code) {
                        case 4:  MMPrintString(" (address error on load or ifetch)"); break;
                        case 5:  MMPrintString(" (address error on store)"); break;
                        case 6:  MMPrintString(" (bus error on ifetch)"); break;
                        case 7:  MMPrintString(" (bus error on load or store)"); break;
                        case 12: MMPrintString(" (arithmetic overflow)"); break;
                        case 13: MMPrintString(" (possible divide by zero)"); break;
                    }
#endif
                    PrepareProgram(false);
                    if(CFunctionFlash != NULL && _excep_addr >= (unsigned int)CFunctionFlash && _excep_addr < (unsigned int)ProgMemory + PROG_FLASH_SIZE) {
                        unsigned int *wrd;
                        char *p;
                        MMPrintString("\r\nIn CFunction ");
                        wrd = (unsigned int *)CFunctionFlash;
                        while(*wrd != 0xffffffff) {
                            if(_excep_addr <= (unsigned int)wrd + wrd[1] + 4) {
                                _excep_addr -= ((unsigned int)wrd + 12);
                                p = (char *)wrd[0];
                                p++; skipspace(p);
                                MMputchar(*p++);
                                while(isnamechar(*p)) MMputchar(*p++);
                                break;
                            }
                            wrd++;
                            wrd += (*wrd + 4) / sizeof(unsigned int);
                        }
                    }
                    MMPrintString(" at address 0x");
                    IntToStrPad(inpbuf, _excep_addr, '0', 4, 16); MMPrintString(inpbuf);
                }
            }
            MMPrintString("\r\nProcessor restarted\r\n\n");
            uSec(200000);
        }
        RCONCLR = 0x0040;                                           // clear the source of the restart
    }
    else {
#if defined(DEBUGMODE) || defined(__DEBUG)
        dp("Debug mode.  %d command and %d token slots free.", 127 - CommandTableSize, 127 - TokenTableSize);
#else
        MMPrintString(MES_SIGNON);                                  // print sign on message
        MMPrintString(COPYRIGHT);                                   // print copyright message
        MMPrintString("\r\n");
#endif
    }

    // setup the devices that optionally need to reserve resources at startup
    _excep_cause = CAUSE_DISPLAY; InitDisplaySPI(false);
    #if defined(MX470)
        _excep_cause = CAUSE_FILEIO;   InitFileIO();
        _excep_cause = CAUSE_KEYBOARD; initKeyboard();
        _excep_cause = CAUSE_RTC;      if(Option.RTC_Data != 0) RtcGetTime();
    #endif
    _excep_cause = CAUSE_TOUCH;        InitTouch();

    if(setjmp(mark) != 0) {
        // we got here via a long jump which means an error or CTRL-C or the program wants to exit to the command prompt
        ContinuePoint = nextstmt;                                   // in case the user wants to use the continue command
        *tknbuf = 0;                                                // we do not want to run whatever is in the token buffer
    } else {
        if(_excep_cause != CAUSE_MMSTARTUP) {
            ClearProgram();
            PrepareProgram(true);
            _excep_cause = CAUSE_MMSTARTUP;
#if defined(TEST_CONFIG)
            CurrentLinePtr = inpbuf;
            strcpy(inpbuf, TEST_CONFIG);
            tokenise(true);
            ExecuteProgram(tknbuf);
#endif
            if(FindSubFun("MM.STARTUP", 0) >= 0) ExecuteProgram("MM.STARTUP\0");
            _excep_cause = CAUSE_NOTHING;
            if((Option.Autorun || _excep_code == RESTART_DOAUTORUN) && *ProgMemory == 0x01 && _excep_code != RESTART_NOAUTORUN) {
                if(Option.ProgFlashSize != PROG_FLASH_SIZE) ExecuteProgram(ProgMemory + Option.ProgFlashSize);       // run anything that might be in the library
                ExecuteProgram(ProgMemory);                                                                          // then run the program if autorun is on
            }
        }
    }
    _excep_cause = CAUSE_NOTHING;

    while(1) {
#if defined(MX470)
    if(Option.DISPLAY_CONSOLE) {
        SetFont(PromptFont);
        gui_fcolour = PromptFC;
        gui_bcolour = PromptBC;
        if(CurrentX != 0) MMPrintString("\r\n");                    // prompt should be on a new line
    }
    if(CurrentLinePtr) {
        CloseAudio();
        vol_left = 100; vol_right = 100;
    }
#endif
        MMAbort = false;
        BreakKey = BREAK_KEY;
        EchoOption = true;
        LocalIndex = 0;                                             // this should not be needed but it ensures that all space will be cleared
        ClearTempMemory();                                          // clear temp string space (might have been used by the prompt)
        CurrentLinePtr = NULL;                                      // do not use the line number in error reporting
        if(MMCharPos > 1) MMPrintString("\r\n");                    // prompt should be on a new line
        while(Option.PIN && !IgnorePIN) {
            _excep_code = PIN_RESTART;
            if(Option.PIN == 99999999)                              // 99999999 is permanent lockdown
                MMPrintString("Console locked, press enter to restart: ");
            else
                MMPrintString("Enter PIN or 0 to restart: ");
            MMgetline(0, inpbuf);
            if(Option.PIN == 99999999) SoftReset();
            if(*inpbuf != 0) {
                uSec(3000000);
                i = atoi(inpbuf);
                if(i == 0) SoftReset();
                if(i == Option.PIN) {
                    IgnorePIN = true;
                    break;
                }
            }
        }
        _excep_code = 0;
        PrepareProgram(false);
        if(!ErrorInPrompt && FindSubFun("MM.PROMPT", 0) >= 0) {
            ErrorInPrompt = true;
            ExecuteProgram("MM.PROMPT\0");
        } else
            MMPrintString("> ");                                    // print the prompt
        ErrorInPrompt = false;
        MMgetline(0, inpbuf);                                       // get the input
        if(!*inpbuf) continue;                                      // ignore an empty line
        tokenise(true);                                             // turn into executable code
        ExecuteProgram(tknbuf);                                     // execute the line straight away
    }
}






/********************************************************************************************************************************************
 Program memory management
*********************************************************************************************************************************************/

// takes a pointer to RAM containing a program (in clear text) and writes it to program flash in tokenised format
void MIPS16 SaveProgramToFlash(char *pm, int msg) {
    char *p, endtoken, fontnbr, *SaveSizeAddr, prevchar = 0, buf[STRINGSIZE];
    int nbr, i, n;

    memcpy(buf, tknbuf, STRINGSIZE);                                // save the token buffer because we are going to use it
    FlashWriteInit(ProgMemory, 0);                                  // initialise for flash write but do not erase any pages

    nbr = 0;                                                        // this is used to count the number of bytes written to flash
    while(*pm) {
        p = inpbuf;
        while(!(*pm == 0 || *pm == '\r' || (*pm == '\n' && prevchar != '\r'))) {
            if(*pm == TAB) {
                do {*p++ = ' ';
                    if((p - inpbuf) >= MAXSTRLEN) goto exiterror2;
                } while((p - inpbuf) % 2);
            } else {
                if(isprint(*pm)) {
                    *p++ = *pm;
                    if((p - inpbuf) >= MAXSTRLEN) goto exiterror2;
                }
            }
            prevchar = *pm++;
        }
        if(*pm) prevchar = *pm++;                                   // step over the end of line char but not the terminating zero
        *p = 0;                                                     // terminate the string in inpbuf

        if(*inpbuf == 0 && (*pm == 0 || (!isprint(*pm) && pm[1] == 0))) break; // don't save a trailing newline

        tokenise(false);                                            // turn into executable code
        p = tknbuf;
        while(!(p[0] == 0 && p[1] == 0)) {
            FlashWriteByteErase(*p++); nbr++;

            if((int)(flashptr - ProgMemory) >= Option.ProgFlashSize - 5)
                goto exiterror1;
        }
        FlashWriteByteErase(0); nbr++;                              // terminate that line in flash
    }
    FlashWriteByteErase(0); FlashWriteByteErase(0);                 // terminate the program in flash
    FlashWriteByteErase(0xff);                                      // this is for routines that scan the flash and expected the program area to be terminated with 0xff
    FlashWriteClose();                                              // this will flush the buffer and step the flash write pointer to the next word boundary

    // now we must scan the program looking for CFUNCTION/CSUB/DEFINEFONT statements, extract their data and program it into the flash used by  CFUNCTIONs
    // programs are terminated with two zero bytes and one or more bytes of 0xff.  The CFunction area starts immediately after that.
    // the format of a CFunction/CSub/Font in flash is:
    //   Unsigned Int - Address of the CFunction/CSub in program memory (points to the token representing the "CFunction" keyword) or font number if it is a font
    //   Unsigned Int - The length of the CFunction/CSub/Font in bytes including the Offset (see below)
    //   Unsigned Int - The Offset (in words) to the main() function (ie, the entry point to the CFunction/CSub).  Omitted in a font.
    //   word1..wordN - The CFunction/CSub/Font code
    // The next CFunction/CSub/Font starts immediately following the last word of the previous CFunction/CSub/Font

    p = ProgMemory;                                                  // start scanning program memory
    while(*p != 0xff) {
        if(*p == 0) p++;                                            // if it is at the end of an element skip the zero marker
        if(*p == 0) break;                                          // end of the program
        if(*p == T_NEWLINE) {
            CurrentLinePtr = p;
            p++;                                                    // skip the newline token
        }
        if(*p == T_LINENBR) p += 3;                                 // step over the line number

        skipspace(p);
        if(*p == T_LABEL) {
            p += p[1] + 2;                                          // skip over the label
            skipspace(p);                                           // and any following spaces
        }
        if(*p == cmdCFUN || *p == cmdCSUB || *p == GetCommandValue("DefineFont")) {      // found a CFUNCTION, CSUB or DEFINEFONT token
            if(*p == GetCommandValue("DefineFont")) {
                endtoken = GetCommandValue("End DefineFont");
                p++;                                                // step over the token
                skipspace(p);
                if(*p == '#') p++;
                fontnbr = getint(p, 1, FONT_TABLE_SIZE);
#if defined(MX470)                                                  // font 6 has some special characters, some of which depend on font 1
                if(fontnbr == 1 || fontnbr == 6) error("Cannot redefine fonts 1 or 6");
#endif
                FlashWriteWordErase(fontnbr - 1);                   // a low number (< FONT_TABLE_SIZE) marks the entry as a font
                skipelement(p);                                     // go to the end of the command
                p--;
            } else {
                if(*p == cmdCFUN)
                    endtoken = GetCommandValue("End CFunction");
                else
                    endtoken = GetCommandValue("End CSub");
                FlashWriteWordErase((unsigned int)p);               // if a CFunction/CSub save a pointer to the declaration
                fontnbr = 0;
            }
            SaveSizeAddr = flashptr;                                // save where we are so that we can write the CFun size in here
            FlashWriteWordErase(0xffffffff);                        // leave this blank so that we can later do the write
            p++;
            skipspace(p);
            if(!fontnbr) {
                if(!isnamestart(*p))  error("Function name");
                do { p++; } while(isnamechar(*p));
                skipspace(p);
                if(!(isxdigit(p[0]) && isxdigit(p[1]) && isxdigit(p[2]))) {
                    skipelement(p);
                    p++;
                    if(*p == T_NEWLINE) {
                        CurrentLinePtr = p;
                        p++;                                        // skip the newline token
                    }
                    if(*p == T_LINENBR) p += 3;                     // skip over a line number
                }
            }
            do {
                while(*p && *p != '\'') {
                    skipspace(p);
                    n = 0;
                    for(i = 0; i < 8; i++) {
                        if(!isxdigit(*p)) error("Invalid hex word");
                        if((int)(flashptr - ProgMemory) >= Option.ProgFlashSize - 5) error("Not enough memory");
                        n = n << 4;
                        if(*p <= '9')
                            n |= (*p - '0');
                        else
                            n |= (toupper(*p) - 'A' + 10);
                        p++;
                    }
                    FlashWriteWordErase(n);
                    skipspace(p);
                }
                // we are at the end of a embedded code line
                while(*p) p++;                                      // make sure that we move to the end of the line
                p++;                                                // step to the start of the next line
                if(*p == 0) error("Missing END declaration");
                if(*p == T_NEWLINE) {
                    CurrentLinePtr = p;
                    p++;                                            // skip the newline token
                }
                if(*p == T_LINENBR) p += 3;                         // skip over the line number
                skipspace(p);
            } while(*p != endtoken);
        if(NVMWriteWord((void *)SaveSizeAddr, flashptr - SaveSizeAddr - 4)) error("Flash write");
        }
        while(*p) p++;                                              // look for the zero marking the start of the next element
    }
    FlashWriteWordErase(0xffffffff);                                // make sure that the end of the CFunctions is terminated with an erased word

    if(msg) {                                                       // if requested by the caller, print an informative message
        if(MMCharPos > 1) MMPrintString("\r\n");                    // message should be on a new line
        MMPrintString("Saved ");
        IntToStr(tknbuf, nbr + 3, 10);
        MMPrintString(tknbuf);
        MMPrintString(" bytes\r\n");
    }
    memcpy(tknbuf, buf, STRINGSIZE);                                // restore the token buffer in case there are other commands in it
    return;

    // we only get here if we have run out of memory
    exiterror1:
        FlashWriteByteErase(0); FlashWriteByteErase(0); FlashWriteByteErase(0);    // terminate the program in flash
        FlashWriteClose();
        error("Not enough memory");

    // we only get here if a line was too long
    exiterror2:
        FlashWriteByteErase(0); FlashWriteByteErase(0); FlashWriteByteErase(0);    // terminate the program in flash
        FlashWriteClose();
        error("Line is too long");
}




// put a character out to the serial console
char MMputchar(char c) {
    putConsole(c);
    if(isprint(c)) MMCharPos++;
    if(c == '\r') {
        MMCharPos = 1;
    }
    return c;
}



/*****************************************************************************************
The vt100 escape code sequences
===============================
3 char codes            Arrow Up    esc [ A
                        Arrow Down  esc [ B
                        Arrow Right esc [ C
                        Arrow Left  esc [ D

4 char codes            Home        esc [ 1 ~
                        Insert      esc [ 2 ~
                        Del         esc [ 3 ~
                        End         esc [ 4 ~
                        Page Up     esc [ 5 ~
                        Page Down   esc [ 6 ~

5 char codes            F1          esc [ 1 1 ~
                        F2          esc [ 1 2 ~
                        F3          esc [ 1 3 ~
                        F4          esc [ 1 4 ~
                        F5          esc [ 1 5 ~         note the
                        F6          esc [ 1 7 ~         disconnect
                        F7          esc [ 1 8 ~
                        F8          esc [ 1 9 ~
                        F9          esc [ 2 0 ~
                        F10         esc [ 2 1 ~         note the
                        F11         esc [ 2 3 ~         disconnect
                        F12         esc [ 2 4 ~

                        SHIFT-F3    esc [ 2 5 ~         used in the editor

 Linux terminal emulators use the older escape codes for F1-F4 (was PF1-PF4 on the original VT100).
 These use <esc>OP through to <esc>OS rather than the [ sequence.

*****************************************************************************************/

// check if there is a keystroke waiting in the buffer and, if so, return with the char
// returns -1 if no char waiting
// the main work is to check for vt100 escape code sequences and map to Maximite codes
int MMInkey(void) {
    unsigned int c = -1;                                            // default no character
    unsigned int tc = -1;                                           // default no character
    unsigned int ttc = -1;                                          // default no character
    static unsigned int c1 = -1;
    static unsigned int c2 = -1;
    static unsigned int c3 = -1;
    static unsigned int c4 = -1;

    if(c1 != -1) {                                                  // check if there are discarded chars from a previous sequence
        c = c1; c1 = c2; c2 = c3; c3 = c4; c4 = -1;                 // shuffle the queue down
        return c;                                                   // and return the head of the queue
    }

    c = getConsole();                                               // do discarded chars so get the char
    if(c == 0x1b) {
        InkeyTimer = 0;                                             // start the timer
        while((c = getConsole()) == -1 && InkeyTimer < 30);         // get the second char with a delay of 30mS to allow the next char to arrive
        if(c == 'O') {                                              // support for many Linux terminal emulators (Peter Mather)
            while((c = getConsole()) == -1 && InkeyTimer < 50);     // delay some more to allow the final chars to arrive, even at 1200 baud
            if(c == 'P') return F1;
            if(c == 'Q') return F2;
            if(c == 'R') return F3;
            if(c == 'S') return F4;
            if(c == 'P') {
                while((tc = getConsole()) == -1 && InkeyTimer < 70);// more delay for more chars to arrive
                if(tc == 'R') return F3 + 0x20;
                c1 = 'O'; c2 = c; c3 = tc; return 0x1b;             // not a valid 4 char code
            }
            c1 = 'O'; c2 = c; return 0x1b;                          // not a valid code
        }
        if(c != '[') { c1 = c; return 0x1b; }                       // must be a square bracket
        while((c = getConsole()) == -1 && InkeyTimer < 50);         // get the third char with delay
        if(c == 'A') return UP;                                     // the arrow keys are three chars
        if(c == 'B') return DOWN;
        if(c == 'C') return RIGHT;
        if(c == 'D') return LEFT;
        if(c < '1' && c > '6') { c1 = '['; c2 = c; return 0x1b; }   // the 3rd char must be in this range
        while((tc = getConsole()) == -1 && InkeyTimer < 70);        // delay some more to allow the final chars to arrive, even at 1200 baud
        if(tc == '~') {                                             // all 4 char codes must be terminated with ~
            if(c == '1') return HOME;
            if(c == '2') return INSERT;
            if(c == '3') return DEL;
            if(c == '4') return END;
            if(c == '5') return PUP;
            if(c == '6') return PDOWN;
            c1 = '['; c2 = c; c3 = tc; return 0x1b;                 // not a valid 4 char code
        }
        while((ttc = getConsole()) == -1 && InkeyTimer < 90);       // get the 5th char with delay
        if(ttc == '~') {                                            // must be a ~
            if(c == '1') {
                if(tc >='1' && tc <= '5') return F1 + (tc - '1');   // F1 to F5
                if(tc >='7' && tc <= '9') return F6 + (tc - '7');   // F6 to F8
            }
            if(c == '2') {
                if(tc =='0' || tc == '1') return F9 + (tc - '0');   // F9 and F10
                if(tc =='3' || tc == '4') return F11 + (tc - '3');  // F11 and F12
                if(tc =='5') return F3 + 0x20;                      // SHIFT-F3
            }
        }
        // nothing worked so bomb out
        c1 = '['; c2 = c; c3 = tc; c4 = ttc;
        return 0x1b;
    }
    return c;
}


// general purpose time delay
// it is based on the core timer and is quite accurate even if interrupts have occurred
// maximum delay is 4.29 seconds
// minimum is 3uS at 40MHz, 6uS at 20MHz, 12uS  at 10MHz, and 24uS at 5MHz
#define SetupTime 47                                                // the time it takes to call the function and setup the loop (in core timer ticks)
void uSec(unsigned int us) {
     us = ((us * 1000u) / (2000000000u/ClockSpeed)) - SetupTime;    // convert to core timer cycles (these are CPU cycles not Peripheral Bus Cycles)
     WriteCoreTimer(0);
     while(ReadCoreTimer() < us);
}



// trap an unhandled error (exception)

/* list of exception codes
    0 = EXCEP_IRQ,              // interrupt
    4 = EXCEP_AdEL,             // address error exception (load or ifetch)
    5 = EXCEP_AdES,             // address error exception (store)
    6 = EXCEP_IBE,              // bus error (ifetch)
    7 = EXCEP_DBE,              // bus error (load/store)
    8 = EXCEP_Sys,              // syscall
    9 = EXCEP_Bp,               // breakpoint
    10 = EXCEP_RI,              // reserved instruction
    11 = EXCEP_CpU,             // coprocessor unusable
    12 = EXCEP_Overflow,        // arithmetic overflow
    13 = EXCEP_Trap,            // trap (possible divide by zero)
    14 = EXCEP_IS1 = 16,        // implementation specfic 1
    15 = EXCEP_CEU,             // CorExtend Unuseable
    16 = EXCEP_C2E              // coprocessor 2
*/

/* exception handler
   this function overrides the normal _weak_ generic handler and uses two variables (_excep_code and _excep_addr) to save the cause
   and address of the exception.  These are saved in a special section of memory which is not initialised by the startup code.
   For details see the following:
            http://www.microchip.com/forums/tm.aspx?m=434737&mpage=1&key=%F1%AA%88%B1
            http://www.microchip.com/forums/tm.aspx?m=458360&high=persist

*/

unsigned int _excep_dummy  __attribute__ ((persistent));            // for some reason the first entry is not useable
unsigned int _excep_code  __attribute__ ((persistent));
unsigned int _excep_addr  __attribute__ ((persistent));
unsigned int _excep_cause  __attribute__ ((persistent));

void  __attribute__((nomips16)) _general_exception_handler(void) {
    asm volatile("mfc0 %0,$13" : "=r" (_excep_code));
    asm volatile("mfc0 %0,$14" : "=r" (_excep_addr));
    _excep_code = (_excep_code & 0x0000007C) >> 2;

    SoftReset();        // this will restart the processor - only works when not in debug
}



#if defined(DEBUGMODE)
// dump a memory area to the console
// for debugging
void dump(char *p, int nbr) {
    char buf1[80], buf2[80], *b1, *b2, *pt;
    b1 = buf1; b2 = buf2;
    MMPrintString("   addr    0  1  2  3  4  5  6  7  8  9  A  B  C  D  E  F    0123456789ABCDEF\r\n");
    b1 += sprintf(b1, "%8x: ", (unsigned int)p);
    for(pt = p; (unsigned int)pt % 16 != 0; pt--) {
        b1 += sprintf(b1, "   ");
        b2 += sprintf(b2, " ");
    }
    while(nbr > 0) {
        b1 += sprintf(b1, "%02x ", *p);
        b2 += sprintf(b2, "%c", (*p >= ' ' && *p < 0x7f) ? *p : '.');
        p++;
        nbr--;
        if((unsigned int)p % 16 == 0) {
            MMPrintString(buf1);
            MMPrintString("   ");
            MMPrintString(buf2);
            b1 = buf1; b2 = buf2;
            b1 += sprintf(b1, "\r\n%8x: ", (unsigned int)p);
        }
    }
    if(b2 != buf2) {
        MMPrintString(buf1);
        MMPrintString("   ");
        for(pt = p; (unsigned int)pt % 16 != 0; pt++) {
            MMPrintString("   ");
        }
      MMPrintString(buf2);
    }
    MMPrintString("\r\n");
}
#endif

// a crude memory dump that does not use sprintf()
void cdump(char *p, int nbr) {
    while(nbr--) {
        if(((int)p & 0b11111) == 0) MMPrintString("\r\n");
        if(*p == 0)
            MMPrintString("= ");
        else if(*p == T_NEWLINE)
            MMPrintString("@ ");
        else if(*p == T_LINENBR)
            MMPrintString("% ");
        else if(isprint(*p))
            { MMputchar(*p); MMputchar(' '); }
        else MMPrintString(". ");
        p++;
    }
    MMPrintString("\r\n");
}
