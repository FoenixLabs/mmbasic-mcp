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

#include <stdarg.h>
#include "../../Version.h"

#define LCD_SPI_SPEED    10000000                                   // the speed of the SPI bus when talking to an SPI LCD display controller

void spi_write_data(unsigned char data);
void spi_write_command(unsigned char data);
void spi_write_cd(unsigned char command, int data, ...);
void MIPS16 ResetController(void);
void DefineRegion(int xstart, int ystart, int xend, int yend, int rw);
void DrawBitmapSPI(int x1, int y1, int width, int height, int scale, int fc, int bc, unsigned char *bitmap);


#if defined(MX170)
    #define SPICON *(volatile unsigned int *)(0xbf805800)           // SPI1 control register #1
    #define SPICON2 *(volatile unsigned int *)(0xbf805840)          // SPI1 control register #2
    #define SPISTAT *(volatile unsigned int *)(0xbf805810)          // SPI1 status register
    #define SPISTATCLR *(volatile unsigned int *)(0xbf805814)       // SPI1 status clear register
    #define SPIBRG *(volatile unsigned int *)(0xbf805830)           // SPI1 speed register
    #define SPIBUF *(volatile unsigned int *)(0xbf805820)           // SPI1 output buffer
#elif defined(MX470)
    #define SPICON *(volatile unsigned int *)(0xbf805A00)           // SPI2 control register #1
    #define SPICON2 *(volatile unsigned int *)(0xbf805A40)          // SPI2 control register #2
    #define SPISTAT *(volatile unsigned int *)(0xbf805A10)          // SPI2 status register
    #define SPISTATCLR *(volatile unsigned int *)(0xbf805A14)       // SPI1 status clear register
    #define SPIBRG *(volatile unsigned int *)(0xbf805A30)           // SPI2 speed register
    #define SPIBUF *(volatile unsigned int *)(0xbf805A20)           // SPI2 output buffer
#endif

#define SPIsend(a) {int j;SPIBUF=a; while((SPISTAT & 0x80)==0); j=SPIBUF;}
#define SPIqueue(a) {while(SPISTAT & 0x02){};  /*nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;*/  SPIBUF=a;}

// utility function for routines that want to reserve a pin for special I/O
// this ignores any previous settings and forces the pin to its new state
// pin is the pin number
// inp is true if an input or false if an output
// init is the value used to initialise the pin if it is an output (hi or lo)
// type is the final tag for the pin in ExtCurrentConfig[]
void MIPS16 SetAndReserve(int pin, int inp, int init, int type) {
    if(pin == 0) return;                                            // do nothing if not set
    *GetPortAddr(pin, ANSELCLR) = (1 << GetPinBit(pin));            // not analog
    PinSetBit(pin, ODCCLR);                                         // not open drain
    if(inp) {
        PinSetBit(pin, TRISSET);
    } else {
        PinSetBit(pin, init ? LATSET : LATCLR);                     // set LAT
        PinSetBit(pin, TRISCLR);                                    // is an output
    }
    ExtCurrentConfig[pin] = type;
}


void MIPS16 ConfigDisplaySPI(char *p) {
    getargs(&p, 9, ",");
    if(!(argc == 7 || argc == 9)) error("Argument count");

    if(checkstring(argv[0], "ILI9341")) {
        Option.DISPLAY_TYPE = ILI9341;
    } else if(checkstring(argv[0], "ILI9341_I")) {
        Option.DISPLAY_TYPE = ILI9341_I;
    }
#if defined(MX470)
    else if(checkstring(argv[0], "ILI9163")) {
        Option.DISPLAY_TYPE = ILI9163;
    } else if(checkstring(argv[0], "ST7735")) {
        Option.DISPLAY_TYPE = ST7735;
    }
#endif
    else
        error("Invalid display type");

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

    CheckPin(getinteger(argv[4]), OptionErrorCheck);
    CheckPin(getinteger(argv[6]), OptionErrorCheck);
    if(argc == 9) {
        CheckPin(getinteger(argv[8]), OptionErrorCheck);
        Option.LCD_CS = getinteger(argv[8]);
    } else
        Option.LCD_CS = 0;

    Option.LCD_CD = getinteger(argv[4]);
    Option.LCD_Reset = getinteger(argv[6]);

    Option.TOUCH_XZERO = Option.TOUCH_YZERO = 0;                    // record the touch feature as not calibrated
}



// initialise the display controller
// this is used in the initial boot sequence of the Micromite
void MIPS16 InitDisplaySPI(int InitOnly) {

    if(Option.DISPLAY_TYPE >= DISP_USER || Option.DISPLAY_TYPE <= SSD_PANEL) return;

    if(!InitOnly) {
        SetAndReserve(Option.LCD_CD, P_OUTPUT, 1, EXT_BOOT_RESERVED);                            // config data/command as an output
        SetAndReserve(Option.LCD_Reset, P_OUTPUT, 1, EXT_BOOT_RESERVED);                         // config reset as an output
        if(Option.LCD_CS) SetAndReserve(Option.LCD_CS, P_OUTPUT, 1, EXT_BOOT_RESERVED);          // config chip select as an output

        // open the SPI port and reserve the I/O pins
        OpenSpiChannel();

        // setup the pointers to the drawing primitives
        DrawRectangle = DrawRectangleSPI;
        DrawBitmap = DrawBitmapSPI;
    #ifdef MX470
        DrawBuffer = DrawBufferSPI;
        if(Option.DISPLAY_TYPE == ILI9341 || Option.DISPLAY_TYPE == ILI9341_I) ReadBuffer = ReadBufferSPI;
    #endif
    }

    // the parameters for the display panel are set here
    // the initialisation sequences and the SPI driver code was written by Peter Mather (matherp on The Back Shed forum)
    switch(Option.DISPLAY_TYPE) {
        case ILI9341:
        case ILI9341_I:
            DisplayHRes = 320;
            DisplayVRes = 240;
            ResetController();
          spi_write_command(ILI9341_DISPLAYOFF);
          spi_write_cd(ILI9341_POWERCONTROL1,1,0x23);
          spi_write_cd(ILI9341_POWERCONTROL2,1,0x10);
          spi_write_cd(ILI9341_VCOMCONTROL1,2,0x2B,0x2B);
          spi_write_cd(ILI9341_VCOMCONTROL2,1,0xC0);
          spi_write_cd(ILI9341_PIXELFORMAT,1,0x55);
          spi_write_cd(ILI9341_FRAMECONTROL,2,0x00,0x1B);
          spi_write_cd(ILI9341_ENTRYMODE,1,0x07);
          spi_write_cd(ILI9341_SLEEPOUT,1,0);
          if(Option.DISPLAY_TYPE == ILI9341_I)  spi_write_cd(ILI9341_INVERTON,1,0);
          uSec(50000);
          spi_write_command(ILI9341_NORMALDISP);
          spi_write_command(ILI9341_DISPLAYON);
          uSec(100000);
            switch(Option.DISPLAY_ORIENTATION) {
                case LANDSCAPE:     spi_write_cd(ILI9341_MEMCONTROL,1,ILI9341_Landscape); break;
                case PORTRAIT:      spi_write_cd(ILI9341_MEMCONTROL,1,ILI9341_Portrait); break;
                case RLANDSCAPE:    spi_write_cd(ILI9341_MEMCONTROL,1,ILI9341_Landscape180); break;
                case RPORTRAIT:     spi_write_cd(ILI9341_MEMCONTROL,1,ILI9341_Portrait180); break;
            }
            break;

#if defined(MX470)
        case ILI9163:
            DisplayHRes = 128;
            DisplayVRes = 128;
            ResetController();
          spi_write_command(ILI9163_SLPOUT);                        //exit sleep
              uSec(5000);
              spi_write_cd(ILI9163_PIXFMT,1,0x05);
              uSec(5000);
              spi_write_cd(ILI9163_GAMMASET,1,0x04);                //0x04
              uSec(1000);
              spi_write_cd(ILI9163_GAMRSEL,1,0x01);
              uSec(1000);
              spi_write_command(ILI9163_NORML);
              spi_write_cd(ILI9163_DFUNCTR,2,0b11111111,0b00000110);  //
              spi_write_cd(ILI9163_PGAMMAC,15,0x36,0x29,0x12,0x22,0x1C,0x15,0x42,0xB7,0x2F,0x13,0x12,0x0A,0x11,0x0B,0x06);//Positive Gamma Correction Setting
              spi_write_cd(ILI9163_NGAMMAC,15,0x09,0x16,0x2D,0x0D,0x13,0x15,0x40,0x48,0x53,0x0C,0x1D,0x25,0x2E,0x34,0x39);//Negative Gamma Correction Setting
              spi_write_cd(ILI9163_FRMCTR1,2,0x08,0x02);            // 0x0C//0x08
          uSec(1000);
              spi_write_cd(ILI9163_DINVCTR,1,0x07);
              uSec(1000);
              spi_write_cd(ILI9163_PWCTR1,2,0x0A,0x02);             // 4.30 - 0x0A
              uSec(1000);
              spi_write_cd(ILI9163_PWCTR2,1,0x02);
              uSec(1000);
              spi_write_cd(ILI9163_VCOMCTR1,2,0x50,99);             // 0x50
              uSec(1000);
              spi_write_cd(ILI9163_VCOMOFFS,1,0);                   // 0x40
              uSec(1000);
              spi_write_cd(ILI9163_VSCLLDEF,5,0,0,DisplayVRes,0,0);
          spi_write_command(ILI9163_DISPON);                        // display ON
              uSec(1000);
            switch(Option.DISPLAY_ORIENTATION) {
                case LANDSCAPE:     spi_write_cd(ILI9163_MADCTL,1,ILI9163_Landscape); break;
                case PORTRAIT:      spi_write_cd(ILI9163_MADCTL,1,ILI9163_Portrait); break;
                case RLANDSCAPE:    spi_write_cd(ILI9163_MADCTL,1,ILI9163_Landscape180); break;
                case RPORTRAIT:     spi_write_cd(ILI9163_MADCTL,1,ILI9163_Portrait180); break;
            }
              uSec(1000);
            break;
        case ST7735:
            DisplayHRes = 160;
            DisplayVRes = 128;
            ResetController();
          spi_write_command(ST7735_SLPOUT);                         // out of sleep mode
          uSec(500000);
          spi_write_cd(ST7735_FRMCTR1,3,0x01,0x2C,0x2d);            // frame rate control - normal mode
          spi_write_cd(ST7735_FRMCTR2,3,0x01,0x2C,0x2D);            // frame rate control - idle mode
          spi_write_cd(ST7735_FRMCTR3,6,0x01,0x2c,0x2D,0x01,0x2C,0x2D);// frame rate control - partial mode
          spi_write_cd(ST7735_INVCTR,1,0x07);                       // display inversion control
          spi_write_cd(ST7735_PWCTR1,3,0xA2,0x02,0x84);             // power control
          spi_write_cd(ST7735_PWCTR2,1,0xC5);                       // power control
          spi_write_cd(ST7735_PWCTR3,2,0x0A,0x00);                  // power control
          spi_write_cd(ST7735_PWCTR4,2,0x8A,0x2A);                  // power control
          spi_write_cd(ST7735_PWCTR5,2,0x8A,0xEE);                  // power control
          spi_write_cd(ST7735_VMCTR1,1,0x0E);                       // power control
          spi_write_command(ST7735_INVOFF);                         // don't invert display
          spi_write_cd(ST7735_MADCTL,1,0xC0);                       // memory access control (directions);
          spi_write_cd(ST7735_COLMOD,1,0x05);                       // set color mode
          spi_write_cd(ST7735_CASET,4,0,0,0,0x7F);                  // column addr set
          spi_write_cd(ST7735_RASET,4,0,0,0,0x9F);                  // row addr set
          spi_write_cd(ST7735_GMCTRP1,16,0x02,0x1c,0x07,0x12,0x37,0x32,0x29,0x2D,0x25,0x29,0x2B,0x39,0x00,0x01,0x03,0x10);
          spi_write_cd(ST7735_GMCTRN1,16,0x03,0x1d,0x07,0x06,0x2E,0x2c,0x29,0x2d,0x2E,0x2E,0x37,0x3f,0x00,0x00,0x02,0x10);
          spi_write_command(ST7735_NORON);                          // normal display on
          uSec(10000);
          spi_write_command(ST7735_DISPON);
            switch(Option.DISPLAY_ORIENTATION) {
                case LANDSCAPE:     spi_write_cd(ST7735_MADCTL, 1, ST7735_Landscape); break;
                case PORTRAIT:      spi_write_cd(ST7735_MADCTL, 1, ST7735_Portrait); break;
                case RLANDSCAPE:    spi_write_cd(ST7735_MADCTL, 1, ST7735_Landscape180); break;
                case RPORTRAIT:     spi_write_cd(ST7735_MADCTL, 1, ST7735_Portrait180); break;
            }
            break;
#endif
    }

    if(Option.DISPLAY_ORIENTATION & 1) {
        VRes=DisplayVRes;
        HRes=DisplayHRes;
    } else {
        VRes=DisplayHRes;
        HRes=DisplayVRes;
    }

    ResetDisplay();
    ClearScreen(gui_bcolour);
}


// set Chip Select for the LCD low
// this also checks the configuration of the SPI channel and if required reconfigures it to suit the LCD controller
void set_cs(void) {
    SpiCsLow(Option.LCD_CS, SPI_OPEN_MSTEN | SPI_OPEN_CKE_REV | SPI_OPEN_MODE8 | SPI_OPEN_ON, LCD_SPI_SPEED);
}



void spi_write_data(unsigned char data){
    PinSetBit(Option.LCD_CD, LATSET);
    set_cs();
    SPIsend(data);
    SpiCsHigh(Option.LCD_CS);
}


void spi_write_command(unsigned char data){
    PinSetBit(Option.LCD_CD, LATCLR);
    set_cs();
    SPIsend(data);
    SpiCsHigh(Option.LCD_CS);
}


void spi_write_cd(unsigned char command, int data, ...){
   int i;
   va_list ap;
   va_start(ap, data);
   spi_write_command(command);
   for(i = 0; i < data; i++) spi_write_data((char)va_arg(ap, int));
   va_end(ap);
}


void MIPS16 ResetController(void){
//    PinSetBit(Option.LCD_Reset, LATSET);
    uSec(100000);
    PinSetBit(Option.LCD_Reset, LATCLR);
    uSec(100000);
    PinSetBit(Option.LCD_Reset, LATSET);
    uSec(200000);
    spi_write_command(ILI9341_SOFTRESET);                           //software reset
    uSec(200000);
}


void DefineRegion(int xstart, int ystart, int xend, int yend, int rw) {
    if(Option.DISPLAY_TYPE == 0) error("Display not configured");
#if defined(MX170)
    if(SPIOpen) error("SPI is open");
#endif
    PinSetBit(Option.LCD_CD, LATCLR);
    if(rw) set_cs();
    SPIsend(ILI9341_COLADDRSET);
    PinSetBit(Option.LCD_CD, LATSET);
    SPIsend(xstart >> 8);
    SPIsend(xstart);
    SPIsend(xend >> 8);
    SPIsend(xend);
    PinSetBit(Option.LCD_CD, LATCLR);
    SPIsend(ILI9341_PAGEADDRSET);
    PinSetBit(Option.LCD_CD, LATSET);
    SPIsend(ystart >> 8);
    SPIsend(ystart);
    SPIsend(yend >> 8);
    SPIsend(yend);
    PinSetBit(Option.LCD_CD, LATCLR);
    if(rw) {
        SPIsend(ILI9341_MEMORYWRITE);
    } else {
        SPIsend(ILI9341_RAMRD);
    }
    PinSetBit(Option.LCD_CD, LATSET);                               //set CD high
}


/****************************************************************************************************
 ****************************************************************************************************

 Basic drawing primitives
 all drawing on the LCD is done using either DrawRectangleSPI() or DrawBitmapSPI()

 ****************************************************************************************************
****************************************************************************************************/


// Draw a filled rectangle
// this is the basic drawing primitive used by most drawing routines
//    x1, y1, x2, y2 - the coordinates
//    c - the colour
void DrawRectangleSPI(int x1, int y1, int x2, int y2, int c){
  int i, t;
    unsigned int oldSPICON;
    unsigned char hb, lb;
    // make sure the coordinates are kept within the display area
    if(x2 <= x1) { t = x1; x1 = x2; x2 = t; }
    if(y2 <= y1) { t = y1; y1 = y2; y2 = t; }
    if(x1 < 0) x1 = 0; if(x1 >= HRes) x1 = HRes - 1;
    if(x2 < 0) x2 = 0; if(x2 >= HRes) x2 = HRes - 1;
    if(y1 < 0) y1 = 0; if(y1 >= VRes) y1 = VRes - 1;
    if(y2 < 0) y2 = 0; if(y2 >= VRes) y2 = VRes - 1;

    // convert the colours to 565 format
    hb = ((c >> 16) & 0b11111000) | ((c >> 13) & 0b00000111);
    lb = ((c >> 5) & 0b11100000) | ((c >> 3) & 0b00011111);

    DefineRegion(x1, y1, x2, y2, 1);
    PinSetBit(Option.LCD_CD, LATSET);                               //set CD high
    set_cs();
  i = x2 - x1 + 1;
  i *= (y2 - y1 + 1);

    // switch to SPI enhanced mode for the bulk transfer
    oldSPICON = SPICON;
    SPICON = 0x0;
    SPICON = oldSPICON | (1 << 16);

    while(i--){
        SPIqueue(hb);
        SPIqueue(lb);
     }

    SpiCsHigh(Option.LCD_CS);                                       //set CS high

    // revert to non enhanced SPI mode
    SPICON=0x0;
    SPICON = oldSPICON;
}

//Print the bitmap of a char on the video output
//    x, y - the top left of the char
//    width, height - size of the char's bitmap
//    scale - how much to scale the bitmap
//    fc, bc - foreground and background colour
//    bitmap - pointer to the bitmap
void DrawBitmapSPI(int x1, int y1, int width, int height, int scale, int fc, int bc, unsigned char *bitmap){
    int i, j, k, m, n;
    unsigned char fhb, flb, bhb, blb;
    int vertCoord, horizCoord, XStart, XEnd, YEnd;
    unsigned int oldSPICON;
#ifdef MX470
    char *p=0;
    union colourmap {
    char rgbbytes[4];
    unsigned int rgb;
    } c;
    if(bc == -1 && !(Option.DISPLAY_TYPE == ILI9341 || Option.DISPLAY_TYPE == ILI9341_I)) bc = 0xFFFFFF;
#endif
    // adjust when part of the bitmap is outside the displayable coordinates
    vertCoord = y1; if(y1 < 0) y1 = 0;                                     // the y coord is above the top of the screen
    XStart = x1; if(XStart < 0) XStart = 0;                                // the x coord is to the left of the left margin
    XEnd = x1 + (width * scale) - 1; if(XEnd >= HRes) XEnd = HRes - 1;     // the width of the bitmap will extend beyond the right margin
    YEnd = y1 + (height * scale) - 1; if(YEnd >= VRes - 1) YEnd = VRes - 1;// the height of the bitmap will extend beyond the bottom margin
#ifdef MX470
    if(bc == -1) {                                                  //special case of overlay text
        i = 0;
        j = width * height * scale * scale * 3;
        p = GetMemory(j);                                           //allocate some temporary memory
        ReadBuffer(XStart, y1, XEnd, YEnd, p);
    }
#endif
    // convert the colours to 565 format
    fhb = ((fc >> 16) & 0b11111000) | ((fc >> 13) & 0b00000111);
    flb = ((fc >>  5) & 0b11100000) | ((fc >>  3) & 0b00011111);
    bhb = ((bc >> 16) & 0b11111000) | ((bc >> 13) & 0b00000111);
    blb = ((bc >>  5) & 0b11100000) | ((bc >>  3) & 0b00011111);

    DefineRegion(XStart, y1, XEnd, YEnd, 1);

    // switch to SPI enhanced mode for the bulk transfer
    oldSPICON = SPICON;
    SPICON = 0x0;
    SPICON = oldSPICON | (1 << 16);

    PinSetBit(Option.LCD_CD, LATSET);                               //set CD high
    set_cs();
    n = 0;
    for(i = 0; i < height; i++) {                                   // step thru the font scan line by line
        for(j = 0; j < scale; j++) {                                // repeat lines to scale the font
            if(vertCoord++ < 0) continue;                           // we are above the top of the screen
            if(vertCoord > VRes) break;                             // we have extended beyond the bottom of the screen
            horizCoord = x1;
            for(k = 0; k < width; k++) {                            // step through each bit in a scan line
                for(m = 0; m < scale; m++) {                        // repeat pixels to scale in the x axis
                    if(horizCoord++ < 0) continue;                  // we have not reached the left margin
                    if(horizCoord > HRes) continue;                 // we are beyond the right margin
                    if((bitmap[((i * width) + k)/8] >> (7 - (((i * width) + k) % 8))) & 1) {
//                    if((bitmap[((i * width) + k)/8] >> (((height * width) - ((i * width) + k) - 1) %8)) & 1) {
                        SPIqueue(fhb); SPIqueue(flb);
                    } else {
#ifdef MX470
                        if(bc == -1){
                            c.rgbbytes[0] = p[n];
                            c.rgbbytes[1] = p[n+1];
                            c.rgbbytes[2] = p[n+2];
                            bhb = ((c.rgb >> 16) & 0b11111000) | ((c.rgb >> 13) & 0b00000111);
                            blb = ((c.rgb >>  5) & 0b11100000) | ((c.rgb >>  3) & 0b00011111);
                        }
                        SPIqueue(bhb); SPIqueue(blb);

#else
                        SPIqueue(bhb); SPIqueue(blb);
#endif
                    }
                    n += 3;
                }
            }
        }
    }

#ifdef MX470
    if(p != NULL) FreeMemory(p);
#endif
    SpiCsHigh(Option.LCD_CS);                                       //set CS high

    // revert to non enhanced SPI mode
    SPICON=0x0;
    SPICON = oldSPICON;
#ifdef MX470
    if(p != NULL) FreeMemory(p);
#endif

}


// the default function for DrawRectangle() and DrawBitmap()
void DisplayNotSet(void) {
    error("Display not configured");
}


/****************************************************************************************************
 ****************************************************************************************************

 The MX470 version has the ability to read the video display into a buffer and use it for drawing.
 These functions provide the basis for transparent text, BLIT, etc and were written by Peter Mather
 (matherp on the Back Shed Forum) who also implemented other supporting code.

 ****************************************************************************************************
****************************************************************************************************/



#if defined(MX470)
void ReadBufferSPI(int x1, int y1, int x2, int y2, char* p) {
    unsigned int oldSPICON,oldSPICON2;
    int r, N, t;
    // make sure the coordinates are kept within the display area
    if(x2 <= x1) { t = x1; x1 = x2; x2 = t; }
    if(y2 <= y1) { t = y1; y1 = y2; y2 = t; }
    if(x1 < 0) x1 = 0; if(x1 >= HRes) x1 = HRes - 1;
    if(x2 < 0) x2 = 0; if(x2 >= HRes) x2 = HRes - 1;
    if(y1 < 0) y1 = 0; if(y1 >= VRes) y1 = VRes - 1;
    if(y2 < 0) y2 = 0; if(y2 >= VRes) y2 = VRes - 1;
    N=(x2- x1+1) * (y2- y1+1);
    spi_write_cd(ILI9341_PIXELFORMAT,1,0x66); //change to RDB666 for read
    oldSPICON = SPICON;
    oldSPICON2 = SPICON2;
    SPICON = 0x0;
    SPICON=0x018260;
    SPICON2=0xC00;
    PinSetBit(Option.LCD_CS, LATCLR);
    DefineRegion(x1, y1, x2, y2, 0);
    SPIsend(0); //dummy read
    while(!(SPISTAT & 0x20)){r=SPIBUF;}   // clean up rx fifo if not empty
    r=0;
    while(N--) {
        SPIBUF = 0;
        SPIBUF = 0;
        SPIBUF = 0;           // set up three reads
        while((SPISTAT & 0x80)==0);
        p[r+2] = SPIBUF;
        p[r+1] = SPIBUF;
        p[r] = SPIBUF;
        r+=3;
    }

    PinSetBit(Option.LCD_CD, LATCLR);
    SpiCsHigh(Option.LCD_CS);                  //set CS high
    // revert to non enhanced SPI mode
    SPICON=0x0;
    SPICON = oldSPICON;
    SPICON2 = oldSPICON2;
    spi_write_cd(ILI9341_PIXELFORMAT,1,0x55); //change back to rdb565
}

void DrawBufferSPI(int x1, int y1, int x2, int y2, char* p) {
  int i, t;
    unsigned int oldSPICON;
    unsigned char hb, lb;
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


    DefineRegion(x1, y1, x2, y2, 1);
    PinSetBit(Option.LCD_CD, LATSET);                               //set CD high
    set_cs();

    // switch to SPI enhanced mode for the bulk transfer
    oldSPICON = SPICON;
    SPICON = 0x0;
    SPICON = oldSPICON | (1 << 16);

    for(i = (x2 - x1 + 1) * (y2 - y1 + 1); i > 0; i--){
        c.rgbbytes[0]=*p++; //this order swaps the bytes to match the .BMP file
        c.rgbbytes[1]=*p++;
        c.rgbbytes[2]=*p++;
    // convert the colours to 565 format
        hb = ((c.rgb >> 16) & 0b11111000) | ((c.rgb >> 13) & 0b00000111);
        lb = ((c.rgb >> 5) & 0b11100000) | ((c.rgb >> 3) & 0b00011111);
        SPIqueue(hb);
        SPIqueue(lb);
    }

    SpiCsHigh(Option.LCD_CS);                  //set CS high

    // revert to non enhanced SPI mode
    SPICON=0x0;
    SPICON = oldSPICON;
}
#endif



////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// These three functions allow the SPI port to be used by multiple drivers (LCD/touch/SD card)
// The BASIC use of the SPI port does NOT use these functions
// The MX170 uses SPI channel 1 which is shared by the BASIC program
// The MX470 uses SPI channel 2 which it has exclusive control of (needed because touch can be used at any time)
//
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// config the SPI port for output
// it will not touch the port if it has already been opened
void MIPS16 OpenSpiChannel(void) {
#if defined(MX170)
    if(ExtCurrentConfig[SPI_OUT_PIN] != EXT_BOOT_RESERVED) {
        ExtCfg(SPI_OUT_PIN, EXT_DIG_OUT, 0); ExtCfg(SPI_OUT_PIN, EXT_BOOT_RESERVED, 0);
        ExtCfg(SPI_INP_PIN, EXT_DIG_IN, 0); ExtCfg(SPI_INP_PIN, EXT_BOOT_RESERVED, 0);
        ExtCfg(SPI_CLK_PIN, EXT_DIG_OUT, 0); ExtCfg(SPI_CLK_PIN, EXT_BOOT_RESERVED, 0);
        SPI_PPS_OPEN;                                                  // this is defined in IOPorts.h
        SpiChnOpen(SPI_CHANNEL1, SPI_OPEN_MSTEN | SPI_OPEN_CKE_REV | SPI_OPEN_MODE8 | SPI_OPEN_ON, BusSpeed/1000000);
    }
#endif
#if defined(MX470)
    if(ExtCurrentConfig[SPI2_OUT_PIN] != EXT_BOOT_RESERVED) {
        ExtCfg(SPI2_OUT_PIN, EXT_DIG_OUT, 0); ExtCfg(SPI2_OUT_PIN, EXT_BOOT_RESERVED, 0);
        ExtCfg(SPI2_INP_PIN, EXT_DIG_IN, 0); ExtCfg(SPI2_INP_PIN, EXT_BOOT_RESERVED, 0);
        ExtCfg(SPI2_CLK_PIN, EXT_DIG_OUT, 0); ExtCfg(SPI2_CLK_PIN, EXT_BOOT_RESERVED, 0);
        SPI2_PPS_OPEN;                                                  // this is defined in IOPorts.h
        SpiChnOpen(SPI_CHANNEL2, SPI_OPEN_MSTEN | SPI_OPEN_CKE_REV | SPI_OPEN_MODE8 | SPI_OPEN_ON, BusSpeed/1000000);
    }
#endif
}


// set the chip select for the SPI to low (enabled)
// if the SPI is currently set to a different mode or baudrate this will change it accordingly
// also, it checks if the chip select pin needs to be changed
void SpiCsLow(int pin, int mode, int speed) {
    int currentmode;
#if defined(MX170)
    currentmode = (SPI1CON) & 0x8D60;
    if(currentmode != mode) {
        while(!SpiChnTxBuffEmpty(SPI_CHANNEL1));                    // wait for the buffer to empty
        SpiChnClose(SPI_CHANNEL1);
        SpiChnOpen(SPI_CHANNEL1, mode, BusSpeed/speed);
    }
    SpiChnSetBrg(SPI_CHANNEL1, SpiBrgVal(BusSpeed, speed));
    while(SpiChnIsBusy(SPI_CHANNEL1));                              // wait for any speed or config change to settle
#endif
#if defined(MX470)
    currentmode = (SPI2CON) & 0x8D60;
    if(currentmode != mode) {
        while(!SpiChnTxBuffEmpty(SPI_CHANNEL2));                    // wait for the buffer to empty
        SpiChnClose(SPI_CHANNEL2);
        SpiChnOpen(SPI_CHANNEL2, mode, BusSpeed/speed);
    }
    SpiChnSetBrg(SPI_CHANNEL2, SpiBrgVal(BusSpeed, speed));
    while(SpiChnIsBusy(SPI_CHANNEL2));                              // wait for any speed or config change to settle
#endif
    if(pin) PinSetBit(pin, LATCLR);                                 // set CS low
}


// set the chip select for SPI to high (disabled)
void SpiCsHigh(int pin) {
    int i;
    while((SPISTAT & 0x80) == 0);                                   // wait for all writes to complete
    while(!(SPISTAT & 0x20)) {i = SPIBUF;}                          // empty the rx fifo
    SPISTATCLR = 0x40;                                              // clear the overflow bit

    if(pin) PinSetBit(pin, LATSET);                                 // set CS high
}
