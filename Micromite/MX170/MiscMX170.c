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


// function (which looks like a pre defined variable) to return the type of platform
void fun_device(void){
  sret = GetTempStrMemory();                                  // this will last for the life of the command
    strcpy(sret, "Micromite MkII");
    CtoM(sret);
    targ = T_STR;
}

///////////////////////////////////////////////////////////////////////////////////////////////
// constants and functions used in the OPTION LIST command
char *LCDList[] = {"ILI9341", "ILI9163", "ST7735", "ILI9341_I"};
char *OrientList[] = {"LANDSCAPE", "PORTRAIT", "RLANDSCAPE", "RPORTRAIT"};
char *CaseList[] = {"", "LOWER", "UPPER"};

void PO(char *s) {
    MMPrintString("OPTION "); MMPrintString(s); MMPrintString(" ");
}

void PInt(int n) {
    char s[20];
    IntToStr(s, n, 10);
    MMPrintString(s);
}

void PIntComma(int n) {
    MMPrintString(", "); PInt(n);
}

void PO2Str(char *s1, char *s2) {
    PO(s1); MMPrintString(s2); MMPrintString("\r\n");
}


void PO2Int(char *s1, int n) {
    PO(s1); PInt(n); MMPrintString("\r\n");
}

void PO3Int(char *s1, int n1, int n2) {
    PO(s1); PInt(n1); PIntComma(n2); MMPrintString("\r\n");
}
///////////////////////////////////////////////////////////////////////////////////////////////


void MIPS16 OtherOptions(void) {
  char *tp;

  tp = checkstring(cmdline, "RESET");
  if(tp) {
        ResetAllOptions();
      goto saveandreset;
  }

    tp = checkstring(cmdline, "CONSOLE");
  if(tp) {
      if(checkstring(tp, "INVERT"))   { Option.Invert = true;  SaveOptions(); initSerialConsole(); return; }
      if(checkstring(tp, "NOINVERT"))     { Option.Invert = false; SaveOptions(); initSerialConsole(); return; }
      if(checkstring(tp, "AUTO"))         { Option.Invert = 2; SaveOptions(); initSerialConsole(); return; }
      if(checkstring(tp, "ECHO"))         { EchoOption = true; return; }
      if(checkstring(tp, "NOECHO"))   { EchoOption = false; return; }
  }

    tp = checkstring(cmdline, "CLOCKTRIM");
  if(tp) {
        int i;
      i = getint(tp, -31, +31);
        SYSKEY = 0xAA996655; SYSKEY = 0x556699AA;                   // unlock the oscillator control register
        OSCTUN = i;
        SYSKEY = 0x33333333;                                        // relock the oscillator control register
      return;
  }


    tp = checkstring(cmdline, "LCDPANEL");
    if(tp) {
      //if(CurrentLinePtr) error("Invalid in a program");
        if(checkstring(tp, "DISABLE")) {
            Option.LCD_CD = Option.LCD_CS = Option.LCD_Reset = Option.DISPLAY_TYPE = HRes = VRes = 0;
            DrawRectangle = (void (*)(int , int , int , int , int ))DisplayNotSet;
            DrawBitmap =  (void (*)(int , int , int , int , int , int , int , unsigned char *))DisplayNotSet;
        } else {
            if(Option.DISPLAY_TYPE && !CurrentLinePtr) error("Display already configured");
            ConfigDisplaySPI(tp);
        }

        goto saveandreset;
    }


    tp = checkstring(cmdline, "TOUCH");
    if(tp) {
      //if(CurrentLinePtr) error("Invalid in a program");
        if(checkstring(tp, "DISABLE"))
            Option.TOUCH_IRQ = Option.TOUCH_CS = 0;
        else
            ConfigTouch(tp);

        goto saveandreset;
    }

    tp = checkstring(cmdline, "LIST");
    if(tp) {
        if(Option.Autorun == true) PO2Str("AUTORUN", "ON");
        if(Option.Baudrate != CONSOLE_BAUDRATE) PO2Int("BAUDRATE", Option.Baudrate);
        if(Option.Invert == true) PO2Str("CONSOLE", "INVERT");
        if(Option.Invert == 2) PO2Str("CONSOLE", "AUTO");
        if(Option.ColourCode == true) PO2Str("COLOURCODE", "ON");
        if(Option.Listcase != CONFIG_TITLE) PO2Str("CASE", CaseList[(int)Option.Listcase]);
        if(Option.Tab != 2) PO2Int("TAB", Option.Tab);
        if(Option.Height != 24 || Option.Width != 80) PO3Int("DISPLAY", Option.Height, Option.Width);
        if(Option.DISPLAY_TYPE == DISP_USER) PO3Int("LCDPANEL USER", DisplayHRes, DisplayVRes);
        if(Option.DISPLAY_TYPE > SSD_PANEL && Option.DISPLAY_TYPE < DISP_USER) {
            PO("LCDPANEL"); MMPrintString(LCDList[Option.DISPLAY_TYPE - SSD_PANEL - 1]); MMPrintString(", "); MMPrintString(OrientList[(int)Option.DISPLAY_ORIENTATION - 1]);
            PIntComma(Option.LCD_CD); PIntComma(Option.LCD_Reset); PIntComma(Option.LCD_CS); MMPrintString("\r\n");
        }
        if(Option.TOUCH_CS) {
            PO3Int("TOUCH", Option.TOUCH_CS, Option.TOUCH_IRQ);
            if(Option.TOUCH_XZERO != 0 || Option.TOUCH_YZERO != 0) {
                MMPrintString("GUI CALIBRATE "); PInt(Option.TOUCH_SWAPXY); PIntComma(Option.TOUCH_XZERO); PIntComma(Option.TOUCH_YZERO);
                PIntComma(Option.TOUCH_XSCALE * 10000); PIntComma(Option.TOUCH_YSCALE * 10000); MMPrintString("\r\n");
            }
        }
        return;
    }

    error("Invalid option");

saveandreset:
    if(!CurrentLinePtr) {
       if(SaveOptions()) {
           uSec(200000);
           _excep_code = RESTART_NOAUTORUN;
            SoftReset();                                            // this will restart the processor
       }
    }
}




void InitProcessor(void) {
    // initial setup of the I/O ports
    // Default all pins to digital

    ODCA = ANSELA = 0; ODCB = ANSELB = 0;                           // Default all pins to digital, open drain off
    if(HAS_44PINS) ODCC = ANSELC = 0;

    mJTAGPortEnable(0);                                             // turn off jtag

    // setup the CPU
    BusSpeed = SYSTEMConfigPerformance(ClockSpeed);                 // System config performance

    // clear all port I/O (they are not cleared by a watchdog reset)
    LATACLR = LATBCLR = 0xffffffff;
    TRISASET = TRISBSET = 0xffffffff;
    CNENACLR = CNENBCLR = CNCONACLR = CNCONBCLR = 0xffffffff;
    CNPUACLR = CNPUBCLR = CNPDACLR = CNPDBCLR = 0xffffffff;
    #if defined(__32MX250F128D__) || defined(__32MX150F128D__)
        LATCCLR = 0xffffffff;
        TRISCSET = 0xffffffff;
        CNENCCLR = CNCONCCLR = 0xffffffff;
        CNPUCCLR = CNPDCCLR = 0xffffffff;
    #endif
    SpiChnClose(SPI_CHANNEL1); PPSOutput(2, RPA1, NULL);            // SPI is not reset by the watchdog
    CloseOC1(); PPSOutput(1, RPB15, NULL);                          // nor the output compare (PWM)
    CloseOC4(); PPSOutput(3, RPB13, NULL);

    // clear both UARTs (again not reset by the watchdog)
    UARTEnable(UART1, UART_ENABLE_FLAGS(UART_DISABLE | UART_PERIPHERAL));
    PPSOutput(1, RPB4, NULL);
    UARTEnable(UART2, UART_ENABLE_FLAGS(UART_DISABLE | UART_PERIPHERAL));
    PPSOutput(4, RPB10, NULL); PPSOutput(1, RPB3, NULL);

    LATBbits.LATB4 = 1; TRISBbits.TRISB4 = P_OUTPUT;                // immediately set console Tx high to prevent a glitch
    uSec(1000);

    LoadOptions();                                                  // populate the Option struct from flash

    // set the base of the usable memory
    RAMBase = (void *)MRoundUp((unsigned int)&_splim);

    if(HAS_44PINS)
        PinDef = (struct s_PinDef *)PinDef44;
    else
        PinDef = (struct s_PinDef *)PinDef28;

    INTEnableSystemMultiVectoredInt();                              // allow vectored interrupts
    initConsole();                                                  // initialise the UART used for the console
    InitHeap();                                                     // initialise memory allocation
    initTimers();                                                   // initialise and startup the timers
    initExtIO();
    INTEnableInterrupts();
}
