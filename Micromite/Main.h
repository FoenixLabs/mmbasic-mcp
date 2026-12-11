/***********************************************************************************************************************
Main.h

Include file that contains the globals and defines for Main.c in MMBasic.

Copyright 2011 - 2021 Geoff Graham.  All Rights Reserved.

This file and modified versions of this file are supplied to specific individuals or organisations under the following
provisions:

- This file, or any files that comprise the MMBasic source (modified or not), may not be distributed or copied to any other
  person or organisation without written permission.

- Object files (.o and .hex files) generated using this file (modified or not) may not be distributed or copied to any other
  person or organisation without written permission.

- This file is provided in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

************************************************************************************************************************/

// global variables
extern int MMCharPos;
extern char *StartEditPoint;
extern int StartEditChar;
extern char *InterruptReturn;
extern char IgnorePIN;
extern char WatchdogSet;
extern int BasicRunning;
extern int PromptFont, PromptFC, PromptBC;                          // the font and colours selected at the prompt;

// console related functions
extern int MMInkey(void);
extern char MMputchar(char c);


// Use the core timer for misc delays.  The maximum delay is 4 seconds
void uSec(unsigned int us);

// used to control the processor reset
#define RESET_COMMAND       9999                                    // indicates that the reset was caused by the RESET command
#define WATCHDOG_TIMEOUT    9998                                    // reset caused by the watchdog timer
#define PIN_RESTART         9997                                    // reset caused by entering 0 at the PIN prompt
#define RESTART_NOAUTORUN   9996                                    // reset required after changing the LCD or touch config
#define RESTART_DOAUTORUN   9995                                    // reset required by OPTION SET (ie, re runs the program)
extern unsigned int _excep_dummy  __attribute__ ((persistent));     // for some reason persistent does not work on the first variable
extern unsigned int _excep_code  __attribute__ ((persistent));      // if there was an exception this is the exception code
extern unsigned int _excep_addr  __attribute__ ((persistent));      // and this is the address

// used to determin if the exception occured during setup
#define CAUSE_NOTHING           0
#define CAUSE_DISPLAY           1
#define CAUSE_FILEIO            2
#define CAUSE_KEYBOARD          3
#define CAUSE_RTC               4
#define CAUSE_TOUCH             5
#define CAUSE_MMSTARTUP         6
extern unsigned int _excep_cause  __attribute__ ((persistent));     // if this happened during setup this is the cause

#if defined(DEBUGMODE)
    void dump(char *p, int nbr);
#endif
