/***********************************************************************************************************************
MMBasic

Hardware_Includes.h

Defines the hardware aspects for Micromite MMBasic.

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



#if !defined(HARDWARE_INCLUDES_H)
    #define HARDWARE_INCLUDES_H

    #define INCL_LCD                                                // this can be commented out to remove the LCD command (saves 1060 bytes)

    #define _SUPPRESS_PLIB_WARNING                                  // required for XC1.33  Later compiler versions will need PLIB to be installed
    #include <plib.h>                                               // the pre Harmony peripheral libraries


    #if defined(MX170)
        #include "MX170/Configuration.h"
        #include "MX170/IOPorts.h"
        #include "MX170/Console.h"
        #include "MX170/Serial.h"
        #include "MX170/XModem.h"
    #elif defined(MX470)
        #include "MX470/Configuration.h"
        #include "MX470/IOPorts.h"
        #include "MX470/Console.h"
        #include "MX470/Serial.h"
        #include "MX470/Keyboard.h"
        #include "MX470/SSD1963.h"
        #include "MX470/MiscMX470.h"
        #include "USB/include/usb.h"
        #include "USB/usb_config.h"
        #include "USB/include/usb_ch9.h"
        #include "USB/include/usb_cdc.h"
        #include "MX470/XModem.h"
        #include "MX470/FileIO.h"
        #include "MX470/audio.h"
        #include "SDCard/ff.h"
        #include "SDCard/diskio.h"
        #include "MX470/GUI.h"
     #endif

    #include "Main.h"
    #include "General/Flash.h"
    #include "General/Timers.h"
    #include "General/SPI-LCD.h"
    #include "General/Memory.h"
    #include "General/External.h"
    #include "General/MM_Misc.h"
    #include "General/MM_Custom.h"
    #include "General/Onewire.h"
    #include "General/I2C.h"
    #include "General/SerialFileIO.h"
    #include "General/PWM.h"
    #include "General/SPI.h"
    #include "General/Editor.h"
    #include "General/Touch.h"
    #include "General/Draw.h"


    // various debug macros
    #if defined(DEBUGMODE)
        void dump(char *p, int nbr);                                // defined in Main.c,  dump an area of memory in hex and ascii
        void DumpVarTbl(void);                                      // defined in MMBasic.c,  dump the variable table

        #define dp(...) {char s[140];sprintf(s,  __VA_ARGS__); MMPrintString(s); MMPrintString("\r\n");}

        #define db(i) {IntToStr(inpbuf, i, 10); MMPrintString(inpbuf); MMPrintString("\r\n");}
        #define db2(i1, i2) {IntToStr(inpbuf, i1, 10); MMPrintString(inpbuf); MMPrintString("  "); IntToStr(inpbuf, i2, 10); MMPrintString(inpbuf); MMPrintString("\r\n");}
        #define db3(i1, i2, i3) {IntToStr(inpbuf, i1, 10); MMPrintString(inpbuf); MMPrintString("  "); IntToStr(inpbuf, i2, 10); MMPrintString(inpbuf); MMPrintString("  "); IntToStr(inpbuf, i3, 10); MMPrintString(inpbuf); MMPrintString("\r\n");}

        #define ds(s) {MMPrintString(s); MMPrintString("\r\n");}
        #define ds2(s1, s2) {MMPrintString(s1); MMPrintString(s2); MMPrintString("\r\n");}
        #define ds3(s1, s2, s3) {MMPrintString(s1); MMPrintString(s2); MMPrintString(s3); MMPrintString("\r\n");}

        #define pp1(i) { PinSetBit(i, TRISCLR); PinSetBit(i, ODCCLR); PinSetBit(i, LATCLR); PinSetBit(i, LATSET); uSec(10); PinSetBit(i, LATCLR); uSec(10); }
        #define pp2(i) { PinSetBit(i, TRISCLR); PinSetBit(i, ODCCLR); PinSetBit(i, LATCLR); PinSetBit(i, LATSET); uSec(10); PinSetBit(i, LATCLR); uSec(10); PinSetBit(i, LATSET); uSec(10); PinSetBit(i, LATCLR); uSec(10); }
        #define pp3(i) { PinSetBit(i, TRISCLR); PinSetBit(i, ODCCLR); PinSetBit(i, LATCLR); PinSetBit(i, LATSET); uSec(10); PinSetBit(i, LATCLR); uSec(10); PinSetBit(i, LATSET); uSec(10); PinSetBit(i, LATCLR); uSec(10); PinSetBit(i, LATSET); uSec(10); PinSetBit(i, LATCLR); uSec(10); }

    #endif


#endif


