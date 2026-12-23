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

#define _SUPPRESS_PLIB_WARNING                      // required for XC1.33  Later compiler versions will need PLIB to be installed
#include <plib.h>                                   // the pre Harmony peripheral libraries

#include "../MMBasic_Includes.h"
#include "../Hardware_Includes.h"

extern unsigned int *GetSendDataList(char *p, unsigned int *nbr);
extern long long int *GetReceiveDataBuffer(char *p, unsigned int *nbr);

void cmd_spi2(void) {
    int speed, mode;
    char *p;
    unsigned int junk,nbr, *d;
    long long int *dd;

    if(ExtCurrentConfig[SPI2_OUT_PIN] == EXT_BOOT_RESERVED) error("SPI2 is reserved on startup");

    if((p = checkstring(cmdline, "OPEN")) != NULL) {
        if(ExtCurrentConfig[SPI2_OUT_PIN] == EXT_COM_RESERVED) error("SPI2 is in use");
        CheckPin(SPI2_OUT_PIN, CP_CHECKALL);
        CheckPin(SPI2_INP_PIN, CP_CHECKALL);
        CheckPin(SPI2_CLK_PIN, CP_CHECKALL);

        { // start a new block for getargs()
            getargs(&p, 5, ",");
            if(argc != 5) error("Incorrect argument count");

            speed = getinteger(argv[0]);
            if(speed > BusSpeed/2) error("CPU speed too low");

            mode = SPI_OPEN_MSTEN;// | SPI_OPEN_SMP_END;
            switch(getinteger(argv[2])) {
                case 0:  mode |= SPI_OPEN_CKE_REV;      break;
                case 1:                                 break;
                case 2:  mode |= SPI_OPEN_CKP_HIGH | SPI_OPEN_CKE_REV; break;
                case 3:  mode |= SPI_OPEN_CKP_HIGH;     break;
                default: error("Invalid mode");
            }
            switch(getinteger(argv[4])) {
                case 8:  mode |= SPI_OPEN_MODE8;        break;
                case 16: mode |= SPI_OPEN_MODE16;       break;
                case 32: mode |= SPI_OPEN_MODE32;       break;
                default: error("Invalid size");
            }
            ExtCfg(SPI2_OUT_PIN, EXT_DIG_OUT, 0); ExtCfg(SPI2_OUT_PIN, EXT_COM_RESERVED, 0);
            ExtCfg(SPI2_INP_PIN, EXT_DIG_IN, 0); ExtCfg(SPI2_INP_PIN, EXT_COM_RESERVED, 0);
            ExtCfg(SPI2_CLK_PIN, EXT_DIG_OUT, 0); ExtCfg(SPI2_CLK_PIN, EXT_COM_RESERVED, 0);
            SPI2_PPS_OPEN;                                          // this is defined in IOPorts.h
            SpiChnOpen(SPI_CHANNEL2, mode, BusSpeed/speed);
        }
        return;
    }

    if(ExtCurrentConfig[SPI2_OUT_PIN] != EXT_COM_RESERVED) error("Not open");

    if(checkstring(cmdline, "CLOSE")) {
        SPI2Close();
        return;
    }

    if((p = checkstring(cmdline, "WRITE")) != NULL) {
        d = GetSendDataList(p, &nbr);
        SpiChnGetRov(SPI_CHANNEL2, true);
        while(nbr--) {
            while(!SpiChnTxBuffEmpty(SPI_CHANNEL2));                // wait for the buffer to empty
            INTDisableInterrupts();                                 // see Errata #10
            SpiChnPutC(SPI_CHANNEL2, *d++);
            INTEnableInterrupts();
            junk = SpiChnGetC(SPI_CHANNEL2);
        }
        return;
    }

    if((p = checkstring(cmdline, "READ")) != NULL) {
        dd = GetReceiveDataBuffer(p, &nbr);
        SpiChnGetRov(SPI_CHANNEL2, true);
        while(nbr--) {
            while(!SpiChnTxBuffEmpty(SPI_CHANNEL2));                // wait for the buffer to empty
            INTDisableInterrupts();                                 // see Errata #10
            SpiChnPutC(SPI_CHANNEL2, 0);
            INTEnableInterrupts();
            *dd++ = SpiChnGetC(SPI_CHANNEL2);
        }
        return;
    }
    error("Invalid syntax");
}



// output and get a byte via SPI
void fun_spi2(void) {
    int c;
    if(ExtCurrentConfig[SPI2_OUT_PIN] == EXT_BOOT_RESERVED) error("SPI2 reserved at startup");
    if(ExtCurrentConfig[SPI2_OUT_PIN] != EXT_COM_RESERVED) error("Not open");
    c = getinteger(ep);
    SpiChnGetRov(SPI_CHANNEL2, true);                               // clear any receive buffer overrun
    while(!SpiChnTxBuffEmpty(SPI_CHANNEL2));                        // wait for the buffer to empty
    INTDisableInterrupts();                                         // see Errata #10
    SpiChnPutC(SPI_CHANNEL2, c);
    INTEnableInterrupts();
    iret = SpiChnGetC(SPI_CHANNEL2);
    targ = T_INT;
}



void SPI2Close(void) {
    if(ExtCurrentConfig[SPI2_OUT_PIN] == EXT_BOOT_RESERVED) return;
    SpiChnClose(SPI_CHANNEL2);
    SPI2_PPS_CLOSE;                                                 // this is defined in IOPorts.h
    ExtCfg(SPI2_OUT_PIN, EXT_NOT_CONFIG, 0); ExtCfg(SPI2_INP_PIN, EXT_NOT_CONFIG, 0);      // reset to not in use
    ExtCfg(SPI2_CLK_PIN, EXT_NOT_CONFIG, 0);
}
