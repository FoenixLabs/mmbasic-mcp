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

int ScrollStart;
int Has100Pins = 0;

#define RDTOGGLE    (*(volatile unsigned int *)RDport) = RDpin

// parameters for the SSD1963 display panel (refer to the glass data sheet)
int SSD1963HorizPulseWidth, SSD1963HorizBackPorch, SSD1963HorizFrontPorch;
int SSD1963VertPulseWidth, SSD1963VertBackPorch, SSD1963VertFrontPorch;
int SSD1963PClock1, SSD1963PClock2, SSD1963PClock3;
int SSD1963Mode1, SSD1963Mode2;
unsigned int RDpin, RDport;
void ScrollSSD1963(int lines);

//#define dx(...) {char s[140];sprintf(s,  __VA_ARGS__); SerUSBPutS(s); SerUSBPutS("\r\n");}


////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Functions used by MMBasic to setup the display
//
////////////////////////////////////////////////////////////////////////////////////////////////////////

void ConfigDisplaySSD(char *p) {
    getargs(&p, 9, ",");
    if((argc & 1) != 1 || argc < 3) error("Argument count");

    Has100Pins = HAS_100PINS;                                       // this is faster to use than the macro

    if(checkstring(argv[0], "SSD1963_4")) {                         // this is the 4" glass
        Option.DISPLAY_TYPE = SSD1963_4;
    } else if(checkstring(argv[0], "SSD1963_5")) {                  // this is the 5" glass
        Option.DISPLAY_TYPE = SSD1963_5;
    } else if(checkstring(argv[0], "SSD1963_5A")) {                 // this is the 5" glass alternative version
        Option.DISPLAY_TYPE = SSD1963_5A;
    } else if(checkstring(argv[0], "SSD1963_7")) {                  // there appears to be two versions of the 7" glass in circulation, this is type 1
        Option.DISPLAY_TYPE = SSD1963_7;
    } else if(checkstring(argv[0], "SSD1963_7A")) {                 // this is type 2 of the 7" glass (high luminosity version)
        Option.DISPLAY_TYPE = SSD1963_7A;
    } else if(checkstring(argv[0], "SSD1963_8")) {                  // this is the 8" glass (EastRising)
        Option.DISPLAY_TYPE = SSD1963_8;
    } else
        return;

    if(!(argc == 3 || argc == 5 || argc == 7)) error("Argument count");

    if(checkstring(argv[2], "L") || checkstring(argv[2], "LANDSCAPE"))
        Option.DISPLAY_ORIENTATION = LANDSCAPE;
    else if(checkstring(argv[2], "P") || checkstring(argv[2], "PORTRAIT"))
        Option.DISPLAY_ORIENTATION = PORTRAIT;
    else if(checkstring(argv[2], "RL") || checkstring(argv[2], "RLANDSCAPE"))
        Option.DISPLAY_ORIENTATION = RLANDSCAPE;
    else if(checkstring(argv[2], "RP") || checkstring(argv[2], "RPORTRAIT"))
        Option.DISPLAY_ORIENTATION = RPORTRAIT;
    else
        error("Orientation");

    CheckPin(SSD1963_DC_PIN, OptionErrorCheck);
    CheckPin(SSD1963_RESET_PIN, OptionErrorCheck);
    CheckPin(SSD1963_WR_PIN, OptionErrorCheck);
    CheckPin(SSD1963_DAT1, OptionErrorCheck);
    CheckPin(SSD1963_DAT2, OptionErrorCheck);
    CheckPin(SSD1963_DAT3, OptionErrorCheck);
    CheckPin(SSD1963_DAT4, OptionErrorCheck);
    CheckPin(SSD1963_DAT5, OptionErrorCheck);
    CheckPin(SSD1963_DAT6, OptionErrorCheck);
    CheckPin(SSD1963_DAT7, OptionErrorCheck);
    CheckPin(SSD1963_DAT8, OptionErrorCheck);

    if(argc > 3 && *argv[4] != NULL) {
        Option.DISPLAY_BL = getinteger(argv[4]);
        CheckPin(Option.DISPLAY_BL, OptionErrorCheck);
    }
    else
        Option.DISPLAY_BL = 0;

    if(argc==7){
        CheckPin(getinteger(argv[6]), OptionErrorCheck);
        Option.LCD_RD = getinteger(argv[6]);
    } else
        Option.LCD_RD = 0;


    // disable the SPI LCD and touch
    Option.TOUCH_CS = Option.TOUCH_IRQ = Option.LCD_CD = Option.LCD_Reset = Option.LCD_CS = Option.TOUCH_Click = 0;
    Option.TOUCH_XZERO = Option.TOUCH_YZERO = 0;                    // record the touch feature as not calibrated
}



// initialise the display controller
// this is used in the initial boot sequence of the Micromite
void InitDisplaySSD(void) {

    Has100Pins = HAS_100PINS;                                       // this is faster to use than the macro
    if(Option.DISPLAY_TYPE < SSD1963_4 || Option.DISPLAY_TYPE > SSD_PANEL) return;

    // the parameters for the display panel are set here (refer to the data sheet for the glass)
    switch(Option.DISPLAY_TYPE) {
        case SSD1963_4: DisplayHRes = 480;                          // this is the 4.3" glass
                        DisplayVRes = 272;
                        SSD1963HorizPulseWidth = 41;
                        SSD1963HorizBackPorch = 2;
                        SSD1963HorizFrontPorch = 2;
                        SSD1963VertPulseWidth = 10;
                        SSD1963VertBackPorch = 2;
                        SSD1963VertFrontPorch = 2;
                        //Set LSHIFT freq, i.e. the DCLK with PLL freq 120MHz set previously
                        //Typical DCLK is 9MHz.  9MHz = 120MHz*(LCDC_FPR+1)/2^20.  LCDC_FPR = 78642 (0x13332)
                        SSD1963PClock1 = 0x01;
                        SSD1963PClock2 = 0x33;
                        SSD1963PClock3 = 0x32;
                        SSD1963Mode1 = 0x20;                        // 24-bit for 4.3" panel, data latch in rising edge for LSHIFT
                        SSD1963Mode2 = 0;                           // Hsync+Vsync mode
                        break;
        case SSD1963_5: DisplayHRes = 800;                          // this is the 5" glass
                        DisplayVRes = 480;
                        SSD1963HorizPulseWidth = 128;
                        SSD1963HorizBackPorch = 88;
                        SSD1963HorizFrontPorch = 40;
                        SSD1963VertPulseWidth = 2;
                        SSD1963VertBackPorch = 25;
                        SSD1963VertFrontPorch = 18;
                        //Set LSHIFT freq, i.e. the DCLK with PLL freq 120MHz set previously
                        //Typical DCLK is 33MHz.  30MHz = 120MHz*(LCDC_FPR+1)/2^20.  LCDC_FPR = 262143 (0x3FFFF)
                        SSD1963PClock1 = 0x03;
                        SSD1963PClock2 = 0xff;
                        SSD1963PClock3 = 0xff;
                        SSD1963Mode1 = 0x24;                        // 24-bit for 5" panel, data latch in falling edge for LSHIFT
                        SSD1963Mode2 = 0;                           // Hsync+Vsync mode
                        break;
        case SSD1963_5A: DisplayHRes = 800;                         // this is a 5" glass alternative version
                        DisplayVRes = 480;
                        SSD1963HorizPulseWidth = 128;
                        SSD1963HorizBackPorch = 88;
                        SSD1963HorizFrontPorch = 40;
                        SSD1963VertPulseWidth = 2;
                        SSD1963VertBackPorch = 25;
                        SSD1963VertFrontPorch = 18;
                        //Set LSHIFT freq, i.e. the DCLK with PLL freq 120MHz set previously
                        //Typical DCLK is 33MHz.  30MHz = 120MHz*(LCDC_FPR+1)/2^20.  LCDC_FPR = 262143 (0x3FFFF)
                        SSD1963PClock1 = 0x04;
                        SSD1963PClock2 = 0x93;
                        SSD1963PClock3 = 0xe0;
                        SSD1963Mode1 = 0x24;                        // 24-bit for 5" panel, data latch in falling edge for LSHIFT
                        SSD1963Mode2 = 0;                           // Hsync+Vsync mode
                        break;
        case SSD1963_7: DisplayHRes = 800;                          // this is the 7" glass
                        DisplayVRes = 480;
                        SSD1963HorizPulseWidth = 1;
                        SSD1963HorizBackPorch = 210;
                        SSD1963HorizFrontPorch = 45;
                        SSD1963VertPulseWidth = 1;
                        SSD1963VertBackPorch = 34;
                        SSD1963VertFrontPorch = 10;
                        //Set LSHIFT freq, i.e. the DCLK with PLL freq 120MHz set previously
                        //Typical DCLK is 33.3MHz(datasheet), experiment shows 30MHz gives a stable result
                        //30MHz = 120MHz*(LCDC_FPR+1)/2^20.  LCDC_FPR = 262143 (0x3FFFF)
                        //Time per line = (DISP_HOR_RESOLUTION+DISP_HOR_PULSE_WIDTH+DISP_HOR_BACK_PORCH+DISP_HOR_FRONT_PORCH)/30 us = 1056/30 = 35.2us
                        SSD1963PClock1 = 0x03;
                        SSD1963PClock2 = 0xff;
                        SSD1963PClock3 = 0xff;
                        SSD1963Mode1 = 0x10;                        // 18-bit for 7" panel
                        SSD1963Mode2 = 0x80;                        // TTL mode
                        break;
        case SSD1963_7A: DisplayHRes = 800;                         // this is a 7" glass alternative version (high brightness)
                        DisplayVRes = 480;
                        SSD1963HorizPulseWidth = 3;
                        SSD1963HorizBackPorch = 88;
                        SSD1963HorizFrontPorch = 37;
                        SSD1963VertPulseWidth = 3;
                        SSD1963VertBackPorch = 32;
                        SSD1963VertFrontPorch = 10;
                        SSD1963PClock1 = 0x03;
                        SSD1963PClock2 = 0xff;
                        SSD1963PClock3 = 0xff;
                        SSD1963Mode1 = 0x10;                        // 18-bit for 7" panel
                        SSD1963Mode2 = 0x80;                        // TTL mode
                        break;
        case SSD1963_8: DisplayHRes = 800;                          // this is the 8" glass (not documented because the 40 pin connector is non standard)
                        DisplayVRes = 480;
                        SSD1963HorizPulseWidth = 1;
                        SSD1963HorizBackPorch = 210;
                        SSD1963HorizFrontPorch = 45;
                        SSD1963VertPulseWidth = 1;
                        SSD1963VertBackPorch = 34;
                        SSD1963VertFrontPorch = 10;
                        //Set LSHIFT freq, i.e. the DCLK with PLL freq 120MHz set previously
                        //Typical DCLK is 33.3MHz(datasheet), experiment shows 30MHz gives a stable result
                        //30MHz = 120MHz*(LCDC_FPR+1)/2^20.  LCDC_FPR = 262143 (0x3FFFF)
                        //Time per line = (DISP_HOR_RESOLUTION+DISP_HOR_PULSE_WIDTH+DISP_HOR_BACK_PORCH+DISP_HOR_FRONT_PORCH)/30 us = 1056/30 = 35.2us
                        SSD1963PClock1 = 0x03;
                        SSD1963PClock2 = 0xff;
                        SSD1963PClock3 = 0xff;
                        SSD1963Mode1 = 0x20;
                        SSD1963Mode2 = 0x00;
                        break;
    }

    SetAndReserve(SSD1963_DC_PIN, P_OUTPUT, 1, EXT_BOOT_RESERVED);          // config data/command as an output
    SetAndReserve(SSD1963_RESET_PIN, P_OUTPUT, 1, EXT_BOOT_RESERVED);       // config reset as an output

    if(Option.DISPLAY_BL) {
        SetAndReserve(Option.DISPLAY_BL, P_OUTPUT, 0, EXT_BOOT_RESERVED);   // config backlight control as an output
        display_backlight = 0;                                              // and temporarily set the brightness to off
    }

    if(Option.LCD_RD){
        SetAndReserve(Option.LCD_RD, P_OUTPUT, 1, EXT_BOOT_RESERVED);
    }

    SetAndReserve(SSD1963_WR_PIN, P_OUTPUT, 1, EXT_BOOT_RESERVED);  // The WR pin is fixed but make it an output

    SetAndReserve(SSD1963_DAT1, P_OUTPUT, 0, EXT_BOOT_RESERVED);    // config the eight pins used for the data
    SetAndReserve(SSD1963_DAT2, P_OUTPUT, 0, EXT_BOOT_RESERVED);
    SetAndReserve(SSD1963_DAT3, P_OUTPUT, 0, EXT_BOOT_RESERVED);
    SetAndReserve(SSD1963_DAT4, P_OUTPUT, 0, EXT_BOOT_RESERVED);
    SetAndReserve(SSD1963_DAT5, P_OUTPUT, 0, EXT_BOOT_RESERVED);
    SetAndReserve(SSD1963_DAT6, P_OUTPUT, 0, EXT_BOOT_RESERVED);
    SetAndReserve(SSD1963_DAT7, P_OUTPUT, 0, EXT_BOOT_RESERVED);
    SetAndReserve(SSD1963_DAT8, P_OUTPUT, 0, EXT_BOOT_RESERVED);

    if(DISPLAY_LANDSCAPE) {
        VRes=DisplayVRes;
        HRes=DisplayHRes;
    } else {
        VRes=DisplayHRes;
        HRes=DisplayVRes;
    }

    // setup the pointers to the drawing primitives
    DrawRectangle = DrawRectangleSSD1963;
    DrawBitmap = DrawBitmapSSD1963;
    ScrollLCD = ScrollSSD1963;
  DrawBuffer = DrawBufferSSD1963;
    if(Option.LCD_RD) {                                             // reading enabled
        ReadBuffer = ReadBufferSSD1963;
    }
    InitSSD1963();
    SetFont(Option.DefaultFont);
    PromptFont = gui_font;
    PromptFC = gui_fcolour = Option.DefaultFC;
    PromptBC = gui_bcolour = Option.DefaultBC;
    ResetDisplay();
}


////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// The SSD1963 driver
//
////////////////////////////////////////////////////////////////////////////////////////////////////////


// Write a command byte to the SSD1963
inline void WriteCommand(int cmd) {
    if(Has100Pins) {
        SSD1963_DAT = cmd | 0b1000000000;
        SSD1963_WR_TOGGLE_100PIN; nop; SSD1963_WR_TOGGLE_100PIN;
    } else {
        PinSetBit(SSD1963_DC_PIN, LATCLR);
        SSD1963_DAT = cmd;
        SSD1963_WR_TOGGLE_64PIN; nop; SSD1963_WR_TOGGLE_64PIN;
    }
    PinSetBit(SSD1963_DC_PIN, LATSET);
}


// Write an 8 bit data word to the SSD1963
inline __attribute((always_inline)) void WriteData(int data) {
    if(Has100Pins) {
        SSD1963_DAT = data | 0b1100000000;
        SSD1963_WR_TOGGLE_100PIN; nop; SSD1963_WR_TOGGLE_100PIN;
    } else {
        SSD1963_DAT = data;
        SSD1963_WR_TOGGLE_64PIN; nop; SSD1963_WR_TOGGLE_64PIN;
    }
}


// For the 100 pin chip write RGB colour over an 8 bit bus
inline void WriteColor100Pins(unsigned int c) {
        SSD1963_DAT = (c >> 16) | 0b1100000000;
        SSD1963_WR_TOGGLE_100PIN; nop; SSD1963_WR_TOGGLE_100PIN;
        SSD1963_DAT = (c >> 8) | 0b1100000000;
        SSD1963_WR_TOGGLE_100PIN; nop; SSD1963_WR_TOGGLE_100PIN;
        SSD1963_DAT = c | 0b1100000000;
        SSD1963_WR_TOGGLE_100PIN; nop; SSD1963_WR_TOGGLE_100PIN;
}


// For the 64 pin chip write RGB colour over an 8 bit bus
inline void WriteColor64Pins(unsigned int c) {
        SSD1963_DAT = (c >> 16); SSD1963_WR_TOGGLE_64PIN; nop; SSD1963_WR_TOGGLE_64PIN;
        SSD1963_DAT = (c >> 8);  SSD1963_WR_TOGGLE_64PIN; nop; SSD1963_WR_TOGGLE_64PIN;
        SSD1963_DAT = c;         SSD1963_WR_TOGGLE_64PIN; nop; SSD1963_WR_TOGGLE_64PIN;
}


// Write RGB colour over an 8 bit bus
inline void WriteColor(unsigned int c) {
    if(Has100Pins) {
        WriteColor100Pins(c);
    } else {
        WriteColor64Pins(c);
    }
}


// The next two functions are used in the initial setup where the SSD1963 cannot respond to fast signals

// Slowly write a command byte to the SSD1963
void WriteCommandSlow(int cmd) {
    SSD1963_DAT = (cmd & 0xff) | 0b1100000000;
    PinSetBit(SSD1963_DC_PIN, LATCLR);
    PinSetBit(SSD1963_WR_PIN, LATCLR); uSec(5); PinSetBit(SSD1963_WR_PIN, LATSET);
    PinSetBit(SSD1963_DC_PIN, LATSET);
}


// Slowly write an 8 bit data word to the SSD1963
void WriteDataSlow(int data) {
    SSD1963_DAT = (data & 0xff) | 0b1100000000;
    PinSetBit(SSD1963_WR_PIN, LATCLR); uSec(5); PinSetBit(SSD1963_WR_PIN, LATSET);
}


// Read a byte from the SSD1963
unsigned char ReadData(void) {
    RDTOGGLE;
    nop; nop; nop;
    RDTOGGLE;
    return (SSD1963_DATREAD & 0xFF);
}


// Slowly read a byte from the SSD1963
unsigned char ReadDataSlow(void) {
    RDTOGGLE;
    uSec(5);
    RDTOGGLE;
    return (SSD1963_DATREAD & 0xFF);
}



/*********************************************************************
* defines start/end coordinates for memory access from host to SSD1963
* also maps the start and end points to suit the orientation
********************************************************************/
void SetAreaSSD1963(int x1, int y1, int x2, int y2) {
    int start_x, start_y, end_x, end_y;

    switch(Option.DISPLAY_ORIENTATION) {
        case LANDSCAPE:
        case RLANDSCAPE: start_x = x1;
                         end_x = x2;
                         start_y = y1;
                         end_y = y2;
                         break;
        case PORTRAIT:
        case RPORTRAIT:  start_x = y1;
                         end_x = y2;
                         start_y = (DisplayVRes - 1) - x2;
                         end_y = (DisplayVRes - 1) - x1;
                         break;
        default: return;
    }

  WriteCommand(CMD_SET_COLUMN);
  WriteData(start_x>>8);
  WriteData(start_x);
  WriteData(end_x>>8);
  WriteData(end_x);
  WriteCommand(CMD_SET_PAGE);
  WriteData(start_y>>8);
  WriteData(start_y);
  WriteData(end_y>>8);
  WriteData(end_y);
}


/*********************************************************************
* Set a GPIO pin to state high(1) or low(0)
*
* PreCondition: Set the GPIO pin an output prior using this function
*
* Arguments: BYTE pin   -     LCD_RESET
*                         LCD_SPENA
*                         LCD_SPCLK
*                         LCD_SPDAT
*
*          BOOL state -   0 for low
*                         1 for high
*********************************************************************/
static void GPIO_WR(int pin, int state) {
  int _gpioStatus = 0;

  if(state==1)
      _gpioStatus = _gpioStatus|pin;
  else
      _gpioStatus = _gpioStatus&(~pin);

  WriteCommand(CMD_SET_GPIO_VAL);                                 // Set GPIO value
  WriteData(_gpioStatus);
}


/*********************************************************************
* SetBacklight(BYTE intensity)
* Some boards may use of PWM feature of ssd1963 to adjust the backlight
* intensity and this function supports that.  However, most boards have
* a separate PWM input pin and that is also supported by using the variable
*  display_backlight intimer.c
*
* Input:    intensity = 0 (off) to 100 (full on)
*
* Note: The base frequency of PWM set to around 300Hz with PLL set to 120MHz.
*     This parameter is hardware dependent
********************************************************************/
void SetBacklightSSD1963(int intensity) {
  WriteCommand(CMD_SET_PWM_CONF);                                   // Set PWM configuration for backlight control

  WriteData(0x0E);                                                  // PWMF[7:0] = 2, PWM base freq = PLL/(256*(1+5))/256 = 300Hz for a PLL freq = 120MHz
  WriteData((intensity * 255)/100);                                 // Set duty cycle, from 0x00 (total pull-down) to 0xFF (99% pull-up , 255/256)
  WriteData(0x01);                                                  // PWM enabled and controlled by host (mcu)
  WriteData(0x00);
  WriteData(0x00);
  WriteData(0x00);

    display_backlight = intensity/5;                                // this is used in timer.c
}

/*********************************************************************
* SetTearingCfg(BOOL state, BOOL mode)
* This function enable/disable tearing effect
*
* Input:    BOOL state -  1 to enable
*                         0 to disable
*         BOOL mode -     0:  the tearing effect output line consists
*                             of V-blanking information only
*                         1:  the tearing effect output line consists
*                             of both V-blanking and H-blanking info.
********************************************************************/
void SetTearingCfg(int state, int mode)
{
  if(state == 1) {
      WriteCommand(CMD_SET_TEAR_ON);
      WriteData(mode&0x01);
  } else {
      WriteCommand(0x34);
  }

}


/***********************************************************************************************************************************
* Function:  void InitSSD1963()
* Initialise SSD1963 for PCLK,    HSYNC, VSYNC etc
***********************************************************************************************************************************/
void InitSSD1963(void) {

  PinSetBit(SSD1963_RESET_PIN, LATCLR);                             // reset the SSD1963
    uSec(10000);
    PinSetBit(SSD1963_RESET_PIN, LATSET);                           // release from reset state to sleep state

    // IMPORTANT: At this stage the SSD1963 is running at a slow speed and cannot respond to high speed commands
    //            So we use slow speed versions of WriteCommand/WriteData with a 3 uS delay between each control signal change

  // Set MN(multipliers) of PLL, VCO = crystal freq * (N+1)
  // PLL freq = VCO/M with 250MHz < VCO < 800MHz
  // The max PLL freq is around 120MHz. To obtain 120MHz as the PLL freq

  WriteCommandSlow(CMD_SET_PLL_MN);                                 // Set PLL with OSC = 10MHz (hardware), command is 0xE3
  WriteDataSlow(0x23);                                              // Multiplier N = 35, VCO (>250MHz)= OSC*(N+1), VCO = 360MHz
  WriteDataSlow(0x02);                                              // Divider M = 2, PLL = 360/(M+1) = 120MHz
  WriteDataSlow(0x54);                                              // Validate M and N values

  WriteCommandSlow(CMD_PLL_START);                                  // Start PLL command
  WriteDataSlow(0x01);                                              // enable PLL

  uSec(1000);                                                       // wait for it to stabilise
  WriteCommandSlow(CMD_PLL_START);                                  // Start PLL command again
  WriteDataSlow(0x03);                                              // now, use PLL output as system clock

  WriteCommandSlow(CMD_SOFT_RESET);                                 // Soft reset
  uSec(10000);

#define parallel_write_data WriteData
#define TFT_Write_Data WriteData

  // Configure for the TFT panel, varies from individual manufacturer
  WriteCommandSlow(CMD_SET_PCLK);                                   // set pixel clock (LSHIFT signal) frequency
  WriteDataSlow(SSD1963PClock1);                                    // paramaters set by DISPLAY INIT
  WriteDataSlow(SSD1963PClock2);
  WriteDataSlow(SSD1963PClock3);
    //    uSec(10000);


  // Set panel mode, varies from individual manufacturer
  WriteCommand(CMD_SET_PANEL_MODE);
  WriteData(SSD1963Mode1);                                          // parameters set by DISPLAY INIT
  WriteData(SSD1963Mode2);
  WriteData((DisplayHRes - 1) >> 8);                                // Set panel size
  WriteData(DisplayHRes - 1);
  WriteData((DisplayVRes - 1) >> 8);
  WriteData(DisplayVRes - 1);
  WriteData(0x00);                                                  // RGB sequence


  // Set horizontal period
  WriteCommand(CMD_SET_HOR_PERIOD);
  #define HT (DisplayHRes + SSD1963HorizPulseWidth + SSD1963HorizBackPorch + SSD1963HorizFrontPorch)
  WriteData((HT - 1) >> 8);
  WriteData(HT - 1);
  #define HPS (SSD1963HorizPulseWidth + SSD1963HorizBackPorch)
  WriteData((HPS - 1) >> 8);
  WriteData(HPS - 1);
  WriteData(SSD1963HorizPulseWidth - 1);
  WriteData(0x00);
  WriteData(0x00);
  WriteData(0x00);

  // Set vertical period
  WriteCommand(CMD_SET_VER_PERIOD);
  #define VT (SSD1963VertPulseWidth + SSD1963VertBackPorch + SSD1963VertFrontPorch + DisplayVRes)
  WriteData((VT - 1) >> 8);
  WriteData(VT - 1);
  #define VSP (SSD1963VertPulseWidth + SSD1963VertBackPorch)
  WriteData((VSP - 1) >> 8);
  WriteData(VSP - 1);
  WriteData(SSD1963VertPulseWidth - 1);
  WriteData(0x00);
  WriteData(0x00);

  // Set pixel data interface
  WriteCommand(CMD_SET_DATA_INTERFACE);
    WriteData(0x00);                                                // 8-bit colour format

    // initialise the GPIOs
  WriteCommand(CMD_SET_GPIO_CONF);                                  // Set all GPIOs to output, controlled by host
  WriteData(0x0f);                                                  // Set GPIO0 as output
  WriteData(0x01);                                                  // GPIO[3:0] used as normal GPIOs

  // LL Reset to LCD!!!
  GPIO_WR(LCD_SPENA, 1);
  GPIO_WR(LCD_SPCLK, 1);
  GPIO_WR(LCD_SPDAT,1);
  GPIO_WR(LCD_RESET,1);
  GPIO_WR(LCD_RESET,0);
  uSec(1000);
  GPIO_WR(LCD_RESET,1);

    // setup the pixel write order
    WriteCommand(CMD_SET_ADDR_MODE);
    switch(Option.DISPLAY_ORIENTATION) {
        case LANDSCAPE:     WriteData(SSD1963_LANDSCAPE); break;
        case PORTRAIT:      WriteData(SSD1963_PORTRAIT); break;
        case RLANDSCAPE:    WriteData(SSD1963_RLANDSCAPE); break;
        case RPORTRAIT:     WriteData(SSD1963_RPORTRAIT); break;
    }

    // Set the scrolling area
  WriteCommand(CMD_SET_SCROLL_AREA);
  WriteData(0);
  WriteData(0);
  WriteData(DisplayVRes >> 8);
  WriteData(DisplayVRes);
  WriteData(0);
  WriteData(0);
    ScrollStart = 0;

  ClearScreen(Option.DefaultBC);
    SetBacklightSSD1963(Option.DefaultBrightness);
  WriteCommand(CMD_ON_DISPLAY);                                     // Turn on display; show the image on display

    if(Option.LCD_RD) {
        RDport = (unsigned int)GetPortAddr(Option.LCD_RD, LATINV);
        RDpin = 1 << GetPinBit(Option.LCD_RD);
    }

}


/**********************************************************************************************
Draw a filled rectangle on the video output with physical frame buffer coordinates
     x1, y1 - the start physical frame buffer coordinate
     x2, y2 - the end physical frame buffer coordinate
     c - the colour to use for both the fill
 This is only called by DrawRectangleSSD1963() below
***********************************************************************************************/
void PhysicalDrawRect(int x1, int y1, int x2, int y2, int c) {
    int i;
    SetAreaSSD1963(x1, y1 , x2, y2);                                // setup the area to be filled
    WriteCommand(CMD_WR_MEMSTART);
    if(Has100Pins) {
        for(i = (x2 - x1 + 1) * (y2 - y1 + 1); i > 0; i--)
            WriteColor100Pins(c);
    } else {
        for(i = (x2 - x1 + 1) * (y2 - y1 + 1); i > 0; i--)
            WriteColor64Pins(c);
    }
}



////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Drawing primitives used by the functions in GUI.c and Draw.c
//
////////////////////////////////////////////////////////////////////////////////////////////////////////


/**********************************************************************************************
Draw a filled rectangle on the video output with logical (MMBasic) coordinates
     x1, y1 - the start coordinate
     x2, y2 - the end coordinate
     c - the colour to use for both the fill
***********************************************************************************************/
void DrawRectangleSSD1963(int x1, int y1, int x2, int y2, int c) {
    int t;

    // make sure the coordinates are kept within the display area
    if(x2 <= x1) { t = x1; x1 = x2; x2 = t; }
    if(y2 <= y1) { t = y1; y1 = y2; y2 = t; }
    if(x1 < 0) x1 = 0; if(x1 >= HRes) x1 = HRes - 1;
    if(x2 < 0) x2 = 0; if(x2 >= HRes) x2 = HRes - 1;
    if(y1 < 0) y1 = 0; if(y1 >= VRes) y1 = VRes - 1;
    if(y2 < 0) y2 = 0; if(y2 >= VRes) y2 = VRes - 1;

    t = y2 - y1;                                                    // get the distance between the top and bottom

    // set y1 to the physical location in the frame buffer (only really has an effect when scrolling is in action)
    if(Option.DISPLAY_ORIENTATION == RLANDSCAPE)
        y1 = (y1 + (VRes - ScrollStart)) % VRes;
    else
        y1 = (y1 + ScrollStart) % VRes;
    y2 = y1 + t;                                                    // and set y2 to the same
    if(y2 >= VRes) {                                                // if the box splits over the frame buffer boundary
        PhysicalDrawRect(x1, y1, x2, VRes - 1, c);                  // draw the top part
        PhysicalDrawRect(x1, 0, x2, y2 - VRes , c);                 // and the bottom part
    } else
        PhysicalDrawRect(x1, y1, x2, y2, c);                        // the whole box is within the frame buffer - much easier
}


// written by Peter Mather (matherp on the Back Shed forum)
void DrawBufferSSD1963(int x1, int y1, int x2, int y2, char* p) {
    int i,t;
    union colourmap
    {
    char rgbbytes[4];
    unsigned int rgb;
    } c;
    // make sure the coordinates are kept within the display area
    if(x2 <= x1) { t = x1; x1 = x2; x2 = t; }
    if(y2 <= y1) { t = y1; y1 = y2; y2 = t; }
    if(x1 < 0) x1 = 0; if(x1 >= HRes) x1 = HRes - 1;
    if(x2 < 0) x2 = 0; if(x2 >= HRes) x2 = HRes - 1;
    if(y1 < 0) y1 = 0; if(y1 >= VRes) y1 = VRes - 1;
    if(y2 < 0) y2 = 0; if(y2 >= VRes) y2 = VRes - 1;

    t = y2 - y1;                                                    // get the distance between the top and bottom

    if(Option.DISPLAY_ORIENTATION == RLANDSCAPE)
        y1 = (y1 + (VRes - ScrollStart)) % VRes;
    else
        y1 = (y1 + ScrollStart) % VRes;
    y2 = y1 + t;                                                    // and set y2 to the same
    if(y2 >= VRes) {
        SetAreaSSD1963(x1, y1, x2, VRes - 1);                       // if the box splits over the frame buffer boundary
        WriteCommand(CMD_WR_MEMSTART);
        for(i = (x2 - x1 + 1) * ((VRes - 1) - y1 + 1); i > 0; i--){
            c.rgbbytes[0] = *p++;                                   // this order swaps the bytes to match the .BMP file
            c.rgbbytes[1] = *p++;
            c.rgbbytes[2] = *p++;
            WriteColor(c.rgb);
        }
        SetAreaSSD1963(x1, 0, x2, y2 - VRes );
        WriteCommand(CMD_WR_MEMSTART);
        for(i = (x2 - x1 + 1) * (y2 - VRes + 1); i > 0; i--) {
            c.rgbbytes[0] = *p++;                                   // this order swaps the bytes to match the .BMP file
            c.rgbbytes[1] = *p++;
            c.rgbbytes[2] = *p++;
            WriteColor(c.rgb);
        }
    } else {
        // the whole box is within the frame buffer - much easier
        SetAreaSSD1963(x1, y1, x2, y2);                             // setup the area to be filled
        WriteCommand(CMD_WR_MEMSTART);
        for(i = (x2 - x1 + 1) * (y2 - y1 + 1); i > 0; i--){
            c.rgbbytes[0] = *p++;                                   // this order swaps the bytes to match the .BMP file
            c.rgbbytes[1] = *p++;
            c.rgbbytes[2] = *p++;
            WriteColor(c.rgb);
        }
    }
}


// Read RGB colour over an 8 bit bus
inline __attribute((always_inline)) unsigned int ReadColor(void) {
    return(ReadData() << 16) | (ReadData() << 8) | ReadData();
}


// Read RGB colour over an 8 bit bus
// but do it slowly to avoid timing issues with the first pixel
unsigned int ReadColorSlow(void) {
    return(ReadDataSlow() << 16) | (ReadDataSlow() << 8) | ReadDataSlow();
}


// written by Peter Mather (matherp on the Back Shed forum)
void ReadBufferSSD1963(int x1, int y1, int x2, int y2, char* p) {
    int i, t;
    union colourmap {
      char rgbbytes[4];
      unsigned int rgb;
    } c;

    // make sure the coordinates are kept within the display area
    if(x2 <= x1) { t = x1; x1 = x2; x2 = t; }
    if(y2 <= y1) { t = y1; y1 = y2; y2 = t; }
    if(x1 < 0) x1 = 0; if(x1 >= HRes) x1 = HRes - 1;
    if(x2 < 0) x2 = 0; if(x2 >= HRes) x2 = HRes - 1;
    if(y1 < 0) y1 = 0; if(y1 >= VRes) y1 = VRes - 1;
    if(y2 < 0) y2 = 0; if(y2 >= VRes) y2 = VRes - 1;

    t = y2 - y1;                                                    // get the distance between the top and bottom
    if(Option.DISPLAY_ORIENTATION == RLANDSCAPE)
        y1 = (y1 + (VRes - ScrollStart)) % VRes;
    else
        y1 = (y1 + ScrollStart) % VRes;
    y2 = y1 + t;                                                    // and set y2 to the same

    if(y2 >= VRes) {
        SetAreaSSD1963(x1, y1, x2, VRes - 1);                       // if the box splits over the frame buffer boundary
        WriteCommand(CMD_RD_MEMSTART);
        SSD1963_DATINV = 0xFF;
        i=(x2 - x1 + 1) * ((VRes - 1) - y1 + 1);
        uSec(10);
        c.rgb = ReadColorSlow();
        *p++ = c.rgbbytes[0];                                       // this order swaps the bytes to match the .BMP file
        *p++ = c.rgbbytes[1];
        *p++ = c.rgbbytes[2];
        for( ; i > 1; i--) {                                        // NB loop counter terminates 1 pixel earlier
            c.rgb = ReadColor();
            *p++ = c.rgbbytes[0];                                   // this order swaps the bytes to match the .BMP file
            *p++ = c.rgbbytes[1];
            *p++ = c.rgbbytes[2];
        }
        SSD1963_DATINV = 0xFF;
        SetAreaSSD1963(x1, 0, x2, y2 - VRes );
        WriteCommand(CMD_RD_MEMSTART);
        SSD1963_DATINV = 0xFF;
        uSec(10);
        c.rgb = ReadColorSlow();
        *p++ = c.rgbbytes[0];                                       // this order swaps the bytes to match the .BMP file
        *p++ = c.rgbbytes[1];
        *p++ = c.rgbbytes[2];
         for(i = (x2 - x1 + 1) * (y2 - VRes + 1); i > 1; i--) {     // NB loop counter terminates 1 pixel earlier
            c.rgb = ReadColor();
            *p++ = c.rgbbytes[0];                                   // this order swaps the bytes to match the .BMP file
            *p++ = c.rgbbytes[1];
            *p++ = c.rgbbytes[2];
        }
        SSD1963_DATINV = 0xFF;
    } else {
        SetAreaSSD1963(x1, y1 , x2, y2);                            // setup the area to be filled
        WriteCommand(CMD_RD_MEMSTART);
        SSD1963_DATINV = 0xFF;
        uSec(10);
        c.rgb=ReadColorSlow();
        *p++=c.rgbbytes[0];                                         // this order swaps the bytes to match the .BMP file
        *p++=c.rgbbytes[1];
        *p++=c.rgbbytes[2];
        for(i = (x2 - x1 + 1) * (y2 - y1 + 1); i > 0; i--){
            c.rgb=ReadColor();
            *p++=c.rgbbytes[0];                                     // this order swaps the bytes to match the .BMP file
            *p++=c.rgbbytes[1];
            *p++=c.rgbbytes[2];
        }
        SSD1963_DATINV = 0xFF;
    }
}

void fun_getscanline(void){
    if(!(Option.LCD_RD && Option.DISPLAY_TYPE <= SSD_PANEL)) error("Invalid on this display");

    WriteCommand(CMD_GET_SCANLINE);
    SSD1963_DATINV = 0xFF;                                          // set pins to read
    iret = (ReadData() << 8) | ReadData();                          // get the scan line
    SSD1963_DATINV = 0xFF;                                          // set pins to write
    targ = T_INT;
}


/***********************************************************************************************
Print the bitmap of a char on the video output
Modifications by Peter Mather (matherp on the Back Shed forum) to support transparent text
  x1, y1 - the top left of the char
    width, height - size of the char's bitmap
    scale - how much to scale the bitmap
  fg, bg - foreground and background colour
    bitmap - pointer to the butmap
***********************************************************************************************/
void DrawBitmapSSD1963(int x1, int y1, int width, int height, int scale, int fg, int bg, unsigned char *bitmap ){
    int i, j, k, m, y, yt, n ;
    int vertCoord, horizCoord, XStart, XEnd;
    char *buff;
    union car {
        char rgbbytes[4];
        unsigned int rgb;
    } c;

    if(bg == -1 && Option.LCD_RD == 0) bg = 0;
    buff = NULL;

    // adjust when part of the bitmap is outside the displayable coordinates
    vertCoord = y1; if(y1 < 0) y1 = 0;                                 // the y coord is above the top of the screen
    XStart = x1; if(XStart < 0) XStart = 0;                            // the x coord is to the left of the left marginn
    XEnd = x1 + (width * scale) - 1; if(XEnd >= HRes) XEnd = HRes - 1; // the width of the bitmap will extend beyond the right margin
    if(bg == -1) {
        buff = GetMemory(width * height * scale * scale * 3 );
        ReadBuffer(XStart, y1, XEnd, (y1 + (height * scale) - 1) , buff);
        n = 0;
    }

    // set y and yt to the physical location in the frame buffer (only is important when scrolling is in action)
    if(Option.DISPLAY_ORIENTATION == RLANDSCAPE)
        yt = y = (y1 + (VRes - ScrollStart)) % VRes;
    else
        yt = y = (y1 + ScrollStart) % VRes;

    SetAreaSSD1963(XStart, y, XEnd, (y + (height * scale) - 1)  % VRes);

  WriteCommand(CMD_WR_MEMSTART);
    for(i = 0; i < height; i++) {                                   // step thru the font scan line by line
        for(j = 0; j < scale; j++) {                                // repeat lines to scale the font
            if(vertCoord++ < 0) continue;                           // we are above the top of the screen
            if(vertCoord > VRes) {                                  // we have extended beyond the bottom of the screen
              if(buff != NULL) FreeMemory(buff);
              return;
            }
            // if we have scrolling in action we could run over the end of the frame buffer
            // if so, terminate this area and start a new one at the top of the frame buffer
            if(y++ == VRes) {
                SetAreaSSD1963(XStart, 0, XEnd, ((yt + (height * scale) - 1)  % VRes) - y);
                WriteCommand(CMD_WR_MEMSTART);
            }
            horizCoord = x1;
            if(Has100Pins) {
                // optimise by dedicating the code to just writing to the 100 pin chip
                for(k = 0; k < width; k++) {                        // step through each bit in a scan line
                    for(m = 0; m < scale; m++) {                    // repeat pixels to scale in the x axis
                        if(horizCoord++ < 0) continue;              // we have not reached the left margin
                        if(horizCoord > HRes) continue;             // we are beyond the right margin
                        if((bitmap[((i * width) + k)/8] >> (7 - (((i * width) + k) % 8))) & 1)
//                        if((bitmap[((i * width) + k)/8] >> (((height * width) - ((i * width) + k) - 1) %8)) & 1)
                            WriteColor100Pins(fg);
                        else {
                            if(buff != NULL){
                                c.rgbbytes[0] = buff[n];
                                c.rgbbytes[1] = buff[n+1];
                                c.rgbbytes[2] = buff[n+2];
                                WriteColor100Pins(c.rgb);
                            } else {
                                WriteColor100Pins(bg);
                            }
                        }
                        n+=3;
                    }
                }
            } else {
                // this loop is dedicated to writing to the 64 pin chip
                for(k = 0; k < width; k++) {                        // step through each bit in a scan line
                    for(m = 0; m < scale; m++) {                    // repeat pixels to scale in the x axis
                        if(horizCoord++ < 0) continue;              // we have not reached the left margin
                        if(horizCoord > HRes) continue;             // we are beyond the right margin
                        if((bitmap[((i * width) + k)/8] >> (7 - (((i * width) + k) % 8))) & 1)
//                        if((bitmap[((i * width) + k)/8] >> (((height * width) - ((i * width) + k) - 1) %8)) & 1)
                            WriteColor64Pins(fg);
                        else {
                            if(buff != NULL){
                                c.rgbbytes[0] = buff[n];
                                c.rgbbytes[1] = buff[n+1];
                                c.rgbbytes[2] = buff[n+2];
                                WriteColor64Pins(c.rgb);
                            } else {
                                WriteColor64Pins(bg);
                            }
                        }
                        n+=3;
                    }
                }
            }
        }
    }
    if(buff != NULL) FreeMemory(buff);
}


/**********************************************************************************************
 Scroll the image by a number of scan lines
 Will only work in landscape or reverse landscape
 lines - the number of scan lines to scroll
        if positive the display will scroll up
        if negative it will scroll down
***********************************************************************************************/
void ScrollSSD1963(int lines) {
    int t;

    t = ScrollStart;

    if(lines >= 0) {
        DrawRectangleSSD1963(0, 0, HRes - 1, lines - 1, gui_bcolour); // erase the line to be scrolled off
        while(lines--) {
            if(Option.DISPLAY_ORIENTATION == LANDSCAPE) {
                if(++t >= VRes) t = 0;
            } else if(Option.DISPLAY_ORIENTATION == RLANDSCAPE) {
                if(--t < 0) t = VRes - 1;
            }
        }
    } else {
        while(lines++) {
            if(Option.DISPLAY_ORIENTATION == LANDSCAPE) {
                if(--t < 0) t = VRes - 1;
            } else if(Option.DISPLAY_ORIENTATION == RLANDSCAPE) {
                if(++t >= VRes) t = 0;
            }
        }
        DrawRectangleSSD1963(0, 0, HRes - 1, lines - 1, gui_bcolour); // erase the line introduced at the top
    }

  WriteCommand(CMD_SET_SCROLL_START);
  WriteData(t >> 8);
  WriteData(t);

    ScrollStart = t;
}




////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Functions used to support the use of a SSD1963 display as the console
//
////////////////////////////////////////////////////////////////////////////////////////////////////////




/**********************************************************************************************
 Control the cursor
 This does all the work of displaying, flashing and removing the cursor.

 It is called by FullScreenEditor() and MMgetchar()
 Both of these functions keep calling ShowCursor() with the argument true while they are in a
 loop waiting for a character - this function will then display and flash the cursor.   When
 a character is received these functions will call ShowCursor() with the argument false which
 is the signal to remove the cursor from the screen.

 Note that CursorTimer is incremented by the millisecond interrupt
***********************************************************************************************/
void ShowCursor(int show) {
  static int visible = false;
    int newstate;

    if(!Option.DISPLAY_CONSOLE) return;
  newstate = ((CursorTimer <= CURSOR_ON) && show);                  // what should be the state of the cursor?
  if(visible == newstate) return;                                   // we can skip the rest if the cursor is already in the correct state
  visible = newstate;                                               // draw the cursor BELOW the font
    DrawLine(CurrentX, CurrentY + gui_font_height, CurrentX + gui_font_width, CurrentY + gui_font_height, 2, visible ? gui_fcolour : gui_bcolour);
}



/******************************************************************************************
 Print a char on the LCD display (SSD1963 and in landscape only).  It handles control chars
 such as newline and will wrap at the end of the line and scroll the display if necessary.

 The char is printed at the current location defined by CurrentX and CurrentY
 *****************************************************************************************/
void DisplayPutC(char c) {

    if(!BasicRunning || !Option.DISPLAY_CONSOLE) return;

    // if it is printable and it is going to take us off the right hand end of the screen do a CRLF
    if(c >= FontTable[gui_font >> 4][2] && c < FontTable[gui_font >> 4][2] + FontTable[gui_font >> 4][3]) {
        if(CurrentX + gui_font_width > HRes) {
            DisplayPutC('\r');
            DisplayPutC('\n');
        }
    }

    // handle the standard control chars
    switch(c) {
        case '\b':  CurrentX -= gui_font_width;
                    if(CurrentX < 0) CurrentX = 0;
                    return;
        case '\r':  CurrentX = 0;
                    return;
        case '\n':  CurrentY += gui_font_height;
                    if(CurrentY + gui_font_height >= VRes) {
                        ScrollLCD(CurrentY + gui_font_height - VRes);
                        CurrentY -= (CurrentY + gui_font_height - VRes);
                    }
                    return;
        case '\t':  do {
                        DisplayPutC(' ');
                    } while((CurrentX/gui_font_width) % Option.Tab);
                    return;
    }
    GUIPrintChar(gui_font, gui_fcolour, gui_bcolour, c, ORIENT_NORMAL);            // print it
}



/******************************************************************************************
 Print a string on the LCD display (SSD1963 and in landscape only).   It handles control
 chars such as newline and will wrap at the end of the line and scroll the display if
 necessary.

 The string is printed at the current location defined by CurrentX and CurrentY
*****************************************************************************************/
void DisplayPutS(char *s) {
    while(*s) DisplayPutC(*s++);
}
