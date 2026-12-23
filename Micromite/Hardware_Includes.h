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
