/************************************************************************************************************************
Micromite

I2C.c

Routines to handle I2C access.

Copyright 2011 Gerard Sexton
Copyright 2011-2020 Geoff Graham

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

  *  Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.

  *  Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in the
     documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

************************************************************************************************************************/

#include "../../Version.h"


#define I2C_10BitAddr_Mask            0x78

// Declare functions
void i2cEnable(char *p);
void i2cDisable(char *p);
void i2cSend(char *p);
void i2cReceive(char *p);
void i2c_disable(void);
void i2c_enable(int bps);
void i2c_masterCommand(int timer);

#ifdef INCLUDE_I2C_SLAVE
void i2cSlaveEnable(char *p);
void i2cSlaveDisable(char *p);
void i2cSlaveSend(char *p);
void i2cSlaveReceive(char *p);
void i2c_slave_disable(void);
void i2c_slave_enable(int options);
void i2c_slave_send(int sendlen);
void i2c_slave_receive(int rcvlen, long long int *IntPtr, MMFLOAT *FloatPtr, char *CharPtr, MMFLOAT *rcvdlenFloat, long long int *rcvdlenInt);
#endif


volatile unsigned int I2C_State;                                    // the state of the master state machine
volatile unsigned int I2C_Status;                                   // status flags
unsigned int I2C_Timer;                                             // master timeout counter
char *I2C_IntLine;                                                  // pointer to the master interrupt line number

static MMFLOAT *I2C_Rcvbuf_Float;                                   // pointer to the master receive buffer for a MMFLOAT
static long long int *I2C_Rcvbuf_Int;                               // pointer to the master receive buffer for an integer
static char *I2C_Rcvbuf_String;                                     // pointer to the master receive buffer for a string
static unsigned int I2C_Addr;                                       // I2C device address
static unsigned int I2C_Prev_Addr = 0xffff;                         // previous I2C device address
static unsigned int I2C_Timeout;                                    // master timeout value
static volatile unsigned int I2C_Sendlen;                           // length of the master send buffer
static volatile unsigned int I2C_Rcvlen;                            // length of the master receive buffer
static volatile unsigned int I2C_Send_Index;                        // current index into I2C_Send_Buffer
static volatile unsigned int I2C_Rcv_Head;                          // Receive buffer head
static volatile unsigned int I2C_Rcv_Tail;                          // Receive buffer tail
static char *I2C_Send_Buffer = NULL;                                // I2C send buffer

static unsigned int I2C_Slave_Mask;                                 // slave address mask
static unsigned int I2C_Slave_Addr;                                 // slave address
static volatile unsigned int I2C_Slave_Sendlen;                     // length of the slave send buffer

#ifdef INCLUDE_I2C_SLAVE
    static char I2C_Rcv_Buffer[256];                                // I2C receive buffer
    char *I2C_Slave_Send_IntLine;                                   // pointer to the slave send interrupt line number
    char *I2C_Slave_Receive_IntLine;                                // pointer to the slave receive interrupt line number
#else
    void i2c_slave_disable(void) {}
#endif

// defines for MM.I2C
#define I2C_MMI2C_NoAck           1
#define I2C_MMI2C_Timeout         2
#define I2C_MMI2C_GeneralCall     4
static int mmI2Cvalue;                                              // value of MM.I2C



/*******************************************************************************************
                            I2C related commands in MMBasic
                              ===============================
These are the functions responsible for executing the I2C related commands in MMBasic
They are supported by utility functions that are grouped at the end of this file

********************************************************************************************/


void cmd_i2c(void) {
    char *p, *pp;

    if((p = checkstring(cmdline, "OPEN")) != NULL)
        i2cEnable(p);
    else if((p = checkstring(cmdline, "CLOSE")) != NULL)
        i2cDisable(p);
    else if((p = checkstring(cmdline, "WRITE")) != NULL)
        i2cSend(p);
    else if((p = checkstring(cmdline, "READ")) != NULL)
        i2cReceive(p);
#ifdef INCLUDE_I2C_SLAVE
    else if((pp = checkstring(cmdline, "SLAVE")) != NULL) {
        if((p = checkstring(pp, "OPEN")) != NULL)
            i2cSlaveEnable(p);
        else if((p = checkstring(pp, "CLOSE")) != NULL)
            i2cSlaveDisable(p);
        else if((p = checkstring(pp, "WRITE")) != NULL)
            i2cSlaveSend(p);
        else if((p = checkstring(pp, "READ")) != NULL)
            i2cSlaveReceive(p);
        else
            error("Unknown command");
    }
#endif
    else
        error("Unknown command");
}



/****************************************************************************************************************************
Real Time Clock routines
*****************************************************************************************************************************/

#if !defined(LITE)
#if defined(MX470)
    // these are the functions used for bit banging I2C
    // they are used if Option.RTC_Xxxx is used to specify arbitary I/O pins

    #define BBTIMEOUT 5                     // timeout for bit banged I2C
    #define SetHi(p) PinSetBit(p, TRISSET)
    #define SetLo(p) PinSetBit(p, TRISCLR)

    // bit banged I2C Start condition, data line goes low when clock is high
    void BBStart(void) {
        SetHi(Option.RTC_Data); SetHi(Option.RTC_Clock);
        uSec(5);
        SetLo(Option.RTC_Data);
        uSec(5);
        SetLo(Option.RTC_Clock);
        uSec(5);
    }


    // bit banged I2C Stop condition, clock goes high when data is low
    void BBStop (void) {
        SetLo(Option.RTC_Clock);
        SetLo(Option.RTC_Data);
        uSec(5);
        SetHi(Option.RTC_Clock);
        uSec(5);
        SetHi(Option.RTC_Data);
        uSec(5);
    }


    // bit banged I2C write a bit
    void BBWriteBit(int bit) {
        if(bit)
            SetHi(Option.RTC_Data);
        else
            SetLo(Option.RTC_Data);
        uSec(4); SetHi(Option.RTC_Clock);
        PauseTimer = 0;
        while(!PinRead(Option.RTC_Clock))                           // Wait for clock to go high - clock stretching
            if(PauseTimer >= BBTIMEOUT)
                return;                                             // Abort if timeout
        uSec(5); SetLo(Option.RTC_Clock);
    }


    // bit banged I2C read a bit
    int BBReadBit(void) {
        int i;
        SetHi(Option.RTC_Data); uSec(4);
        SetHi(Option.RTC_Clock); uSec(5);
        PauseTimer = 0;
        while(!PinRead(Option.RTC_Clock))                           // Wait for clock to go high - clock stretching
            if(PauseTimer >= BBTIMEOUT)
                return 0;                                           // Return nothing if timeout
        i = PinRead(Option.RTC_Data);
        SetLo(Option.RTC_Clock);
        return i;
    }


    // bit banged I2C Write, returns true if ACK received
    int BBWriteByte(int data) {
        int i;

        for(i = 0; i < 8; i++) {
            BBWriteBit(data & 0x80);
            data  <<= 1;
        }
        return !BBReadBit();                                        // read the ACK bit and return true is ACK received
    }


    // bit banged I2C Read, returns the byte read
    int BBReadByte(int ack) {
        int i, inData;

        inData = 0x00;
        for(i = 0; i < 8; i++) {
            inData <<= 1;
            inData |= BBReadBit();
        }
       BBWriteBit(!ack);
       return inData;
    }
#endif


// universal function to send/receive data to/from the RTC
// addr is the I2C address WITHOUT the read/write bit
int DoRtcI2C(int addr) {
#if defined(MX470)
    if(Option.RTC_Data != 0 && !(Option.RTC_Data == P_I2C_SDA && Option.RTC_Clock == P_I2C_SCL)) {
        BBStart();
        addr <<= 1;
        if(I2C_Rcvlen) addr |= 1;
        if(!BBWriteByte(addr)) return false;
        if(I2C_Rcvlen) {
            int i = I2C_Rcvlen;
            char *p = I2C_Rcvbuf_String;
            while(i--) *p++ = BBReadByte(i?1:0);
        }
        if(I2C_Sendlen) {
            int i = I2C_Sendlen;
            char *p = I2C_Send_Buffer;
            while(i--) if(!BBWriteByte(*p++)) return false;
        }
        BBStop();
        return true;
    }
#endif
    I2C_Addr = addr;                                                // address of the device
    i2c_masterCommand(1);
    while (!(I2C_Status & I2C_Status_Completed)) { CheckAbort(); }
    I2C_Status &= ~I2C_Status_Completed;
    return !mmI2Cvalue;
}


char CvtToBCD(char *p, int min, int max) {
    long long int t;
    t = getint(p, min, max) % 100;
    return ((t / 10) << 4) | (t % 10);
}


char CvtCharsToBCD(char *p, int min, int max) {
    int t;
    t = (p[0] - '0') * 10 + (p[1] - '0');
//    dp("|%c|  |%c|  %d   %d   %d", p[0], p[1], t, min, max);
    if(!isdigit(p[0]) || !isdigit(p[1]) || t < min || t > max) error("Date/time format");
    return ((t / 10) << 4) | (t % 10);
}


static int CloseI2C = false;

void RtcSetupI2C(void) {
#if defined(MX470)
    if(Option.RTC_Data != 0 && !(Option.RTC_Data == P_I2C_SDA && Option.RTC_Clock == P_I2C_SCL)) {
        I2C_Send_Buffer = GetTempMemory(255);
        SetAndReserve(Option.RTC_Data, true, 0, EXT_BOOT_RESERVED);
        SetAndReserve(Option.RTC_Clock, true, 0, EXT_BOOT_RESERVED);
        PinSetBit(Option.RTC_Data, LATCLR);
        PinSetBit(Option.RTC_Clock, LATCLR);
        PinSetBit(Option.RTC_Data, CNPUSET);
        PinSetBit(Option.RTC_Clock, CNPUSET);
        return;
    }
#endif
    if(I2C_Send_Buffer == NULL) {
        I2C_Timeout = 5;
        i2c_enable(100);                                            // initialise the I2C interface
        PinSetBit(P_I2C_SDA, CNPUSET);
        PinSetBit(P_I2C_SCL, CNPUSET);
        CloseI2C =  true;
    } else
        CloseI2C = false;
}


void RtcGetTime(void) {
    char buff[7];                                                   // Received data is stored here
    int DS1307;

    RtcSetupI2C();
    I2C_Sendlen = 1;                                                // send one byte
    I2C_Rcvlen = 0;
    *I2C_Send_Buffer = 0;                                           // the first register to read
    if(!(DS1307 = DoRtcI2C(0x68))) {
        *I2C_Send_Buffer = 2;                                       // the first register is different for the PCF8563
        if(!DoRtcI2C(0x51)) goto error_exit;
    }
    I2C_Rcvbuf_String = buff;                                       // we want a string of bytes
    I2C_Rcvbuf_Float = NULL;
    I2C_Rcvbuf_Int = NULL;
    I2C_Rcvlen = 7;                                                 // get 7 bytes
    I2C_Sendlen = 0;
    if(!DoRtcI2C(DS1307 ? 0x68 : 0x51)) goto error_exit;

    mT4IntEnable(0);
    second = ((buff[0] & 0x7f) >> 4) * 10 + (buff[0] & 0x0f);
    minute = ((buff[1] & 0x7f) >> 4) * 10 + (buff[1] & 0x0f);
    hour = ((buff[2] & 0x3f) >> 4) * 10 + (buff[2] & 0x0f);
    day = ((buff[DS1307 ? 4:3] & 0x3f) >> 4) * 10 + (buff[DS1307 ? 4:3] & 0x0f);
    month = ((buff[5] & 0x1f) >> 4) * 10 + (buff[5] & 0x0f);
    year = (buff[6] >> 4) * 10 + (buff[6] & 0x0f) + 2000;
    mT4IntEnable(1);
    if(CloseI2C) i2c_disable();
    return;

error_exit:
    if(CurrentLinePtr) error("RTC not responding");
    MMPrintString("RTC not responding");
    MMPrintString("\r\n");
}


void cmd_rtc(void) {
    char buff[7];                                                   // Received data is stored here
    int DS1307;
    char *p;
    void *ptr = NULL;

    if(checkstring(cmdline, "GETTIME")) {
        RtcGetTime();
        return;
    }

    RtcSetupI2C();                                                  // RtcGetTime() does not need this but the rest of this function does

    if((p = checkstring(cmdline, "SETTIME")) != NULL) {
        getargs(&p, 11, ",");
    #if defined(MX470)
		if(argc == 1) {
		    // single argument - assume the data is in DATETIME2 format used by GUI FORMATBOX
		    p = getCstring(argv[0]);
		    if(p[2] != '/' || p[11] != ':') error("Date/time format");
		    if(p[14] == ':') 
                I2C_Send_Buffer[1] = CvtCharsToBCD(p + 15, 0, 59);  // seconds
            else
                I2C_Send_Buffer[1] = 0;                             // seconds defaults to zero
		    I2C_Send_Buffer[2] = CvtCharsToBCD(p + 12, 0, 59);      // minutes
		    I2C_Send_Buffer[3] = CvtCharsToBCD(p + 9, 0, 23);       // hour
		    I2C_Send_Buffer[5] = CvtCharsToBCD(p, 1, 31);           // day
		    I2C_Send_Buffer[6] = CvtCharsToBCD(p + 3, 1, 12);       // month
		    I2C_Send_Buffer[7] = CvtCharsToBCD(p + 6, 0, 99);       // year
		    } else
    #endif
	    {
	        // multiple arguments - data should be in the original yy, mm, dd, etc format
			if(argc != 11) error("Argument count");
	        I2C_Send_Buffer[1] = CvtToBCD(argv[10], 0, 59);         // seconds
	        I2C_Send_Buffer[2] = CvtToBCD(argv[8], 0, 59);          // minutes
	        I2C_Send_Buffer[3] = CvtToBCD(argv[6], 0, 23);          // hour
	        I2C_Send_Buffer[5] = CvtToBCD(argv[4], 1, 31);          // day
	        I2C_Send_Buffer[6] = CvtToBCD(argv[2], 1, 12);          // month
	        I2C_Send_Buffer[7] = CvtToBCD(argv[0], 0, 2099);        // year
	    }
        I2C_Send_Buffer[0] = 0;                                     // turn off the square wave
        I2C_Send_Buffer[4] = 1;
        I2C_Rcvlen = 0;
        I2C_Sendlen = 9;                                            // send 7 bytes
        if(!DoRtcI2C(0x68)) {
            I2C_Send_Buffer[9] = I2C_Send_Buffer[7];                // year
            I2C_Send_Buffer[8] = I2C_Send_Buffer[6];                // month
            I2C_Send_Buffer[7] = 1;
            I2C_Send_Buffer[6] = I2C_Send_Buffer[5];                // day
            I2C_Send_Buffer[5] = I2C_Send_Buffer[3];                // hour
            I2C_Send_Buffer[4] = I2C_Send_Buffer[2];                // minutes
            I2C_Send_Buffer[3] = I2C_Send_Buffer[1];                // seconds
            I2C_Send_Buffer[0] = I2C_Send_Buffer[1] = I2C_Send_Buffer[2] = 0;  // set the register pointer to the first register then zero the first two registers
            I2C_Sendlen = 10;                                       // send 10 bytes
            if(!DoRtcI2C(0x51)) error("RTC not responding");
        }
        RtcGetTime();
    } else if((p = checkstring(cmdline, "GETREG")) != NULL) {
        getargs(&p, 3, ",");
        if(argc != 3) error("Argument count");
        I2C_Sendlen = 1;                                            // send one byte
        I2C_Rcvlen = 0;
        *I2C_Send_Buffer = getint(argv[0], 0, 255);                 // the register to read
        ptr = findvar(argv[2], V_FIND);
        if(vartbl[VarIndex].type & T_CONST) error("Cannot change a constant");
        if(vartbl[VarIndex].type & T_STR)  error("Invalid variable");

        if(!(DS1307 = DoRtcI2C(0x68))) {
            if(!DoRtcI2C(0x51)) error("RTC not responding");
        }
        I2C_Rcvbuf_String = buff;                                   // we want a string of bytes
        I2C_Rcvbuf_Float = NULL;
        I2C_Rcvbuf_Int = NULL;
        I2C_Rcvlen = 1;                                             // get 1 byte
        I2C_Sendlen = 0;
        if(!DoRtcI2C(DS1307 ? 0x68 : 0x51)) error("RTC not responding1");
        if(vartbl[VarIndex].type & T_NBR)
            *(MMFLOAT *)ptr = buff[0];
        else
            *(long long int *)ptr = buff[0];
    } else if((p = checkstring(cmdline, "SETREG")) != NULL) {
        getargs(&p, 3, ",");
        if(argc != 3) error("Argument count");
        I2C_Rcvlen = 0;
        I2C_Send_Buffer[0] = getint(argv[0], 0, 255);               // set the register pointer
        I2C_Send_Buffer[1] = getint(argv[2], 0, 255);               // and the data to be written
        I2C_Sendlen = 2;                                            // send 2 bytes
        if(!DoRtcI2C(0x68)) {
            if(!DoRtcI2C(0x51)) error("RTC not responding");
        }
    } else
        error("Unknown command");

    if(CloseI2C) i2c_disable();
}
#endif

/**************************************************************************************************/



// enable the I2C1 module - master mode
void i2cEnable(char *p) {
    int i, speed, timeout, pullup;
    getargs(&p, 5, ",");
    if(!(argc == 3 || argc == 5)) error("Argument count");
    speed = getint(argv[0], 10, 400);
    timeout = getinteger(argv[2]);
    if(timeout < 0 || (timeout > 0 && timeout < 100)) error("Number out of bounds" );
      if(argc == 5) {
          if(!checkstring(argv[4], "PU")) error("Invalid option $", argv[4]);
          pullup = true;
      } else
          pullup = false;
    I2C_Timeout = timeout;
    if(I2C_Status & I2C_Status_InProgress) error("I2C is busy");
      PinSetBit(P_I2C_SDA, TRISSET);
      if(PinRead(P_I2C_SDA) == 0) {
          // it appears as if something is holding SLA low
          // try pulsing the clock to get rid of it
          PinSetBit(P_I2C_SCL, TRISCLR);
          PinSetBit(P_I2C_SCL, LATCLR);
          for(i = 0; i < 20; i++) {
              uSec(25);
              PinSetBit(P_I2C_SCL, LATINV);
              if(PinRead(P_I2C_SDA) == 0) break;
          }
          PinSetBit(P_I2C_SCL, TRISSET);
    }
//    if(argc == 5) {
//        I2C_IntLine = GetIntAddress(argv[4]);                     // get the interrupt routine's location
//        InterruptUsed = true;
//        I2C_Status |= I2C_Status_Interrupt;                       // and set interrupt flag
//    } else {
//        I2C_Status &= ~I2C_Status_Interrupt;                      // else clear interrupt flag
//        I2C_IntLine = NULL;                                       // and set line to null
//    }
    i2c_enable(speed);
    if(pullup) {
        PinSetBit(P_I2C_SDA, CNPUSET);
        PinSetBit(P_I2C_SCL, CNPUSET);
    }
}


// disable the I2C1 module - master mode
void i2cDisable(char *p) {
    checkend(p);
    i2c_disable();
    PinSetBit(P_I2C_SDA, CNPUCLR);
    PinSetBit(P_I2C_SCL, CNPUCLR);
}


// send data to an I2C slave - master mode
void i2cSend(char *p) {
    int addr, i2c_options, sendlen, i;
    void *ptr = NULL;
    unsigned char *cptr = NULL;

    getargs(&p, 99, ",");
    if(!(argc & 0x01) || (argc < 7)) error("Argument count");
    if(!(I2C_Status & I2C_Status_Master)) error("Not enabled");
    if(I2C_Status & I2C_Status_InProgress) error("I2C is busy");
    addr = getinteger(argv[0]);
    i2c_options = getint(argv[2], 0, 3);
    if(i2c_options & 0x01) I2C_Status |= I2C_Status_BusHold;
    else I2C_Status &= ~I2C_Status_BusHold;
    if(i2c_options & 0x02) {
        I2C_Status |= I2C_Status_10BitAddr;
        if(addr < 0x0000 || addr > 0x03ff) error("Invalid address");
    } else {
        I2C_Status &= ~I2C_Status_10BitAddr;
        if(addr < 0x00 || (addr > 0x00 && addr > 0x77)) error("Invalid address");
    }
    if(I2C_Status & I2C_Status_Slave && ((addr | I2C_Slave_Mask) == (I2C_Slave_Addr | I2C_Slave_Mask)))
        error("Invalid address");
    I2C_Addr = addr;
    sendlen = getint(argv[4], 1, 255);

    if(sendlen == 1 || argc > 7) {      // numeric expressions for data
        if(sendlen != ((argc - 5) >> 1)) error("Argument count");
        for (i = 0; i < sendlen; i++) {
            I2C_Send_Buffer[i] = getinteger(argv[i + i + 6]);
        }
    } else {        // an array of MMFLOAT, integer or a string
        ptr = findvar(argv[6], V_EMPTY_OK | V_NOFIND_ERR);
        if((vartbl[VarIndex].type & T_STR) && vartbl[VarIndex].dims[0] == 0) {      // string
            cptr = (unsigned char *)ptr;
            cptr++;                                                                 // skip the length byte in a MMBasic string
            for (i = 0; i < sendlen; i++) {
                I2C_Send_Buffer[i] = (int)(*(cptr + i));
            }
        } else if((vartbl[VarIndex].type & T_NBR) && vartbl[VarIndex].dims[0] > 0 && vartbl[VarIndex].dims[1] == 0) {   // numeric array
            if( (((MMFLOAT *)ptr - vartbl[VarIndex].val.fa) + sendlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) ) {
                error("Insufficient data");
            } else {
                for (i = 0; i < sendlen; i++) {
                    I2C_Send_Buffer[i] = (int)(*((MMFLOAT *)ptr + i));
                }
            }
        } else if((vartbl[VarIndex].type & T_INT) && vartbl[VarIndex].dims[0] > 0 && vartbl[VarIndex].dims[1] == 0) {   // integer array
            if( (((long long int *)ptr - vartbl[VarIndex].val.ia) + sendlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) ) {
                error("Insufficient data");
            } else {
                for (i = 0; i < sendlen; i++) {
                    I2C_Send_Buffer[i] = (int)(*((long long int *)ptr + i));
                }
            }
        } else error("Invalid variable");
    }
    I2C_Sendlen = sendlen;
    I2C_Rcvlen = 0;

    i2c_masterCommand(1);
    while (!(I2C_Status & I2C_Status_Completed)) { CheckAbort(); }
    I2C_Status &= ~I2C_Status_Completed;
}


// receive data from an I2C slave - master mode
void i2cReceive(char *p) {
    int addr, i2c_options, rcvlen;
    void *ptr = NULL;

    getargs(&p, 7, ",");
    if(argc != 7) error("Argument count");
    if(!(I2C_Status & I2C_Status_Master)) error("Not enabled");
    if(I2C_Status & I2C_Status_InProgress) error("I2C is busy");
    addr = getinteger(argv[0]);
    i2c_options = getint(argv[2], 0, 3);
    if(i2c_options & 0x01) I2C_Status |= I2C_Status_BusHold;
    else I2C_Status &= ~I2C_Status_BusHold;
    if(i2c_options & 0x02) {
        I2C_Status |= I2C_Status_10BitAddr;
        if(addr < 0x0000 || addr > 0x03ff) error("Invalid address");
    } else {
        I2C_Status &= ~I2C_Status_10BitAddr;
        if(addr < 0x01 || (addr > 0x00 && addr > 0x77)) error("Invalid address");
    }
    if(I2C_Status & I2C_Status_Slave && ((addr | I2C_Slave_Mask) == (I2C_Slave_Addr | I2C_Slave_Mask)))
        error("Invalid address");
    I2C_Addr = addr;
    rcvlen = getint(argv[4], 1, 255);

    ptr = findvar(argv[6], V_FIND | V_EMPTY_OK | V_NOFIND_ERR);
    if(vartbl[VarIndex].type & T_CONST) error("Cannot change a constant");
    if(vartbl[VarIndex].type & T_NBR) {
          if(vartbl[VarIndex].dims[1] != 0) error("Invalid variable");
          if(vartbl[VarIndex].dims[0] <= 0) {   // Not an array
              if(rcvlen != 1) error("Invalid variable");
          } else {      // An array
              if( (((MMFLOAT *)ptr - vartbl[VarIndex].val.fa) + rcvlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) )
                  error("Insufficient space in array");
          }
          I2C_Rcvbuf_Float = (MMFLOAT*)ptr;
      } else if(vartbl[VarIndex].type & T_INT) {
          if(vartbl[VarIndex].dims[1] != 0) error("Invalid variable");
          if(vartbl[VarIndex].dims[0] <= 0) {   // Not an array
              if(rcvlen != 1) error("Invalid variable");
          } else {      // An array
              if( (((long long int *)ptr - vartbl[VarIndex].val.ia) + rcvlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) )
                  error("Insufficient space in array");
          }
          I2C_Rcvbuf_Int = (long long int *)ptr;
          I2C_Rcvbuf_Float = NULL;
      } else if(vartbl[VarIndex].type & T_STR) {
          if(vartbl[VarIndex].dims[0] != 0) error("Invalid variable");
          *(char *)ptr = rcvlen;
          I2C_Rcvbuf_String = (char *)ptr + 1;
          I2C_Rcvbuf_Float = NULL;
          I2C_Rcvbuf_Int = NULL;
      } else
          error("Invalid variable");
    I2C_Rcvlen = rcvlen;

    I2C_Sendlen = 0;

    i2c_masterCommand(1);
    while (!(I2C_Status & I2C_Status_Completed)) { CheckAbort(); }
    I2C_Status &= ~I2C_Status_Completed;
}


#ifdef INCLUDE_I2C_SLAVE

// enable the I2C1 module - slave mode
void i2cSlaveEnable(char *p) {
    int options, addr, mask;
    getargs(&p, 9, ",");
    if(argc != 9) error("Argument count");
    addr = getinteger(argv[0]);
    mask = getinteger(argv[2]);
    options = getint(argv[4], 0, 3);
    if(options & 0x02) {    // 10 bit addressing
        if(addr < 0x0000 || addr > 0x03ff) error("Invalid address");
        if(mask < 0x0000 || mask > 0x03ff) error("Invalid mask");
    } else {    // 7 bit addressing
        if(addr < 0x00 || (addr > 0x00 && addr > 0x77) || (addr == 0x00 && !(options & 0x01)))
            error("Device address");
        if(mask < 0x00 || mask > 0x77) error("Invalid mask");
    }
    if(I2C_Status & I2C_Status_Slave) error("Slave enabled");
    I2C_Slave_Addr = addr;
    I2C_Slave_Mask = mask;
    I2C_Slave_Send_IntLine = GetIntAddress(argv[6]);                // get the interrupt routine's location
    I2C_Slave_Receive_IntLine = GetIntAddress(argv[8]);             // get the interrupt routine's location
    InterruptUsed = true;
    i2c_slave_enable(options);
}


// disable the I2C1 module - slave mode
void i2cSlaveDisable(char *p) {
    checkend(p);
    i2c_slave_disable();
}


// send data to the I2C master - slave mode
void i2cSlaveSend(char *p) {
    int sendlen, i;
    void *ptr;
    unsigned char *cptr = NULL;

    getargs(&p, 99, ",");
    if(!(argc & 0x01) || argc < 3) error("Argument count");
    if(!(I2C_Status & I2C_Status_Slave)) error("Slave not enabled");
    if(!(I2C_Status & I2C_Status_Slave_Send)) error("Not in slave send state");
    sendlen = getint(argv[0], 1, 255);
    if(sendlen == 1 || argc > 3) {      // numeric expressions for data
        if(sendlen != ((argc - 1) >> 1)) error("Argument count");
        for (i = 0; i < sendlen; i++) {
            I2C_Send_Buffer[i] = getinteger(argv[i + i + 2]);
        }
    } else {        // an array of MMFLOAT or a string
        ptr = findvar(argv[2], V_EMPTY_OK | V_NOFIND_ERR);
        if((vartbl[VarIndex].type & T_STR) && vartbl[VarIndex].dims[0] == 0) {      // string
            cptr = (unsigned char *)ptr;
            cptr++;                                                                 // skip the length byte in a MMBasic string
            for (i = 0; i < sendlen; i++) {
                I2C_Send_Buffer[i] = (int)(*(cptr + i));
            }
        } else if((vartbl[VarIndex].type & T_NBR) && vartbl[VarIndex].dims[0] > 0 && vartbl[VarIndex].dims[1] == 0) {   // numeric array
            if( (((MMFLOAT *)ptr - vartbl[VarIndex].val.fa) + sendlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) ) {
                error("Insufficient data");
            } else {
                for (i = 0; i < sendlen; i++) {
                    I2C_Send_Buffer[i] = (int)(*((MMFLOAT *)ptr + i));
                }
            }
        } else if((vartbl[VarIndex].type & T_INT) && vartbl[VarIndex].dims[0] > 0 && vartbl[VarIndex].dims[1] == 0) {   // integer array
            if( (((long long int *)ptr - vartbl[VarIndex].val.ia) + sendlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) ) {
                error("Insufficient data");
            } else {
                for (i = 0; i < sendlen; i++) {
                    I2C_Send_Buffer[i] = (int)(*((long long int *)ptr + i));
                }
            }
        } else error("Invalid variable");
    }
    i2c_slave_send(sendlen);
}


// receive data from the I2C master - slave mode
void i2cSlaveReceive(char *p) {
    int rcvlen;
    void *floatptr, *intptr, *charptr, *rcvdlenFloat, *rcvdlenInt;
    getargs(&p, 5, ",");
    if(argc != 5) error("Argument count");
    if(!(I2C_Status & I2C_Status_Slave)) error("Slave not enabled");
    if(!(I2C_Status & I2C_Status_Slave_Receive)) error("Not in slave read state");
    rcvlen = getint(argv[0], 1, 255);
    charptr = floatptr = intptr = findvar(argv[2], V_EMPTY_OK | V_NOFIND_ERR);
      if(vartbl[VarIndex].type & T_CONST) error("Cannot change a constant");
    if(vartbl[VarIndex].type & T_NBR) {
          if(vartbl[VarIndex].dims[1] != 0) error("Invalid variable");
          if(vartbl[VarIndex].dims[0] == 0) {                         // Not an array
              if(rcvlen != 1) error("Invalid variable");
          } else {      // An array
              if( (((MMFLOAT *)floatptr - vartbl[VarIndex].val.fa) + rcvlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) )
                  error("Invalid variable");
          }
          intptr = NULL;
      } else if(vartbl[VarIndex].type & T_INT) {
          if(vartbl[VarIndex].dims[1] != 0) error("Invalid variable");
          if(vartbl[VarIndex].dims[0] == 0) {                         // Not an array
              if(rcvlen != 1) error("Invalid variable");
          } else {      // An array
              if( (((long long int *)floatptr - vartbl[VarIndex].val.ia) + rcvlen) > (vartbl[VarIndex].dims[0] + 1 - OptionBase) )
                  error("Invalid variable");
          }
      } else if(vartbl[VarIndex].type & T_STR) {
          if(vartbl[VarIndex].dims[0] != 0) error("Invalid variable");
          floatptr = intptr = NULL;
      } else
          error("Invalid variable");
    rcvdlenFloat = rcvdlenInt = findvar(argv[4], V_FIND | V_NOFIND_ERR);
      if(vartbl[VarIndex].type & T_CONST) error("Cannot change a constant");
    if(!(vartbl[VarIndex].type & T_NBR)) {
          rcvdlenFloat = NULL;
          if(!(vartbl[VarIndex].type & T_INT)) error("Invalid variable");
      }
    i2c_slave_receive(rcvlen, intptr, floatptr, charptr, rcvdlenFloat, rcvdlenInt);
}

#endif



void fun_mmi2c(void) {
    iret = mmI2Cvalue;
    targ = T_INT;
}



/**************************************************************************************************
I2C 1 interrupt.
Used to process the I2C requests
***************************************************************************************************/
void __ISR(_I2C_1_VECTOR, ipl5AUTO) I2C1Interrupt(void) {

    if(mI2C1MGetIntFlag() && (I2C_Status & I2C_Status_Timeout)) { // Timeout interrupt
        I2C_Status &= ~(I2C_Status_Timeout | I2C_Status_NoAck | I2C_Status_InProgress | I2C_Status_BusOwned |  I2C_Status_BusHold |
                                        I2C_Status_10BitAddr | I2C_Status_Send | I2C_Status_Receive | I2C_Status_MasterCmd);
        if(!(I2C_Status & I2C_Status_Disable)) {
            I2C1CONCLR = _I2C1CON_I2CEN_MASK;                       // disable I2C1 module
            I2C1STATCLR = _I2C1STAT_BCL_MASK;                       // clear BCL flag
            I2C_State = I2C_State_Idle;
            I2C_Send_Index = 0;
            I2C_Prev_Addr = 0xffff;
            mmI2Cvalue = I2C_MMI2C_Timeout;
            I2C_Status |= I2C_Status_Completed;
              I2C1CONSET = _I2C1CON_DISSLW_MASK;
            I2C1CONSET = _I2C1CON_I2CEN_MASK;                       // enable I2C1 module
            mI2C1BClearIntFlag();                                   // clear the interrupt flag
            mI2C1MClearIntFlag();                                   // clear the interrupt flag
        }
    }

    if(mI2C1BGetIntFlag()) {                                        // Bus collision detected
        I2C1STATCLR = _I2C1STAT_BCL_MASK;                           // clear BCL flag
        I2C_Status &= ~(I2C_Status_InProgress | I2C_Status_BusOwned | I2C_Status_Send | I2C_Status_Receive);
        I2C_State = I2C_State_Idle;
        I2C_Prev_Addr = 0xffff;
        if(I2C_Status & I2C_Status_Disable) {
            I2C_Status |= I2C_Status_Completed;
        } else {
            i2c_masterCommand(0);
        }
        mI2C1BClearIntFlag();                                       // clear the interrupt flag
    }

    if(mI2C1MGetIntFlag()) {                                        // Master interrupt
        if(I2C1STAT & _I2C1STAT_P_MASK) {
            I2C_State = I2C_State_Stop;
        }
        switch (I2C_State) {                                        // master state machine
            case I2C_State_Start:                                   // 1
                if(I2C_Status & I2C_Status_Send) {                  // send to I2C device
                    I2C_Status |= I2C_Status_BusOwned;
                    if(I2C_Status & I2C_Status_10BitAddr) {         // 10 bit addressing
                        I2C_State = I2C_State_10Bit;
                        I2C1TRN = ((I2C_10BitAddr_Mask + (I2C_Addr >> 8)) << 1);
                    } else {    // 7 bit addressing
                        I2C_Prev_Addr = 0xffff;
                        I2C_State = I2C_State_Send;
                        I2C1TRN = (I2C_Addr << 1);
                    }
                } else {                                            // receive from I2C device
                    if(I2C_Status & I2C_Status_10BitAddr) {         // 10 bit addressing
                        if(I2C_Status & I2C_Status_BusOwned && I2C_Addr == I2C_Prev_Addr) {
                            I2C_State = I2C_State_RcvAddr;
                            I2C1TRN = ((I2C_10BitAddr_Mask + (I2C_Addr >> 8)) << 1) + 1;
                        } else {
                            I2C_Status |= I2C_Status_BusOwned;
                            I2C_State = I2C_State_10Bit;
                            I2C1TRN = ((I2C_10BitAddr_Mask + (I2C_Addr >> 8)) << 1);
                        }
                    } else {    // 7 bit addressing
                        I2C_Status |= I2C_Status_BusOwned;
                        I2C_State = I2C_State_RcvAddr;
                        I2C1TRN = (I2C_Addr << 1) + 1;
                    }
                }
                break;

            case I2C_State_10Bit:   // 2
                if(I2C1STAT & _I2C1STAT_ACKSTAT_MASK) {
                    I2C_Status |= I2C_Status_NoAck;
                    I2C_State = I2C_State_Stop;
                    I2C1CONSET = _I2C1CON_PEN_MASK;
                } else {
                    I2C_Prev_Addr = I2C_Addr;
                    if(I2C_Status & I2C_Status_Send) {
                        I2C_State = I2C_State_Send;
                        I2C1TRN = (I2C_Addr & 0xff);
                    } else {
                        I2C_State = I2C_State_10BitRcv;
                        I2C1TRN = (I2C_Addr & 0xff);
                    }
                }
                break;

            case I2C_State_10BitRcv:   // 3
                if(I2C1STAT & _I2C1STAT_ACKSTAT_MASK) {
                    I2C_Status |= I2C_Status_NoAck;
                    I2C_State = I2C_State_Stop;
                    I2C1CONSET = _I2C1CON_PEN_MASK;
                } else {
                    I2C_State = I2C_State_Start;
                    I2C1CONSET = _I2C1CON_RSEN_MASK;
                }
                break;

            case I2C_State_RcvAddr:   // 4
                if(I2C1STAT & _I2C1STAT_ACKSTAT_MASK) {
                    I2C_Status |= I2C_Status_NoAck;
                    I2C_State = I2C_State_Stop;
                    I2C1CONSET = _I2C1CON_PEN_MASK;
                } else {
                    I2C_State = I2C_State_Receive;
                    I2C1CONSET = _I2C1CON_RCEN_MASK;
                }
                break;

            case I2C_State_Send:        // 5
                if(I2C1STAT & _I2C1STAT_ACKSTAT_MASK) {
                    I2C_Status |= I2C_Status_NoAck;
                    I2C_State = I2C_State_Stop;
                    I2C1CONSET = _I2C1CON_PEN_MASK;
                } else {
                    if(I2C_Send_Index < I2C_Sendlen) {
                          INTDisableInterrupts();                   // see Errata #10
                        I2C1TRN = I2C_Send_Buffer[I2C_Send_Index++];
                          INTEnableInterrupts();
                    } else {
                        I2C_Status &= ~I2C_Status_Send;
                        I2C_Send_Index = 0;
                        if(I2C_Status & I2C_Status_Receive) {
                            I2C_State = I2C_State_Start;
                            I2C1CONSET = _I2C1CON_RSEN_MASK;
                        } else {
                            if(I2C_Status & I2C_Status_BusHold) {
                                I2C_State = I2C_State_Idle;
                                I2C_Timer = 0;
                                I2C_Status &= ~(I2C_Status_NoAck | I2C_Status_Timeout | I2C_Status_InProgress | I2C_Status_Send | I2C_Status_Receive);
                                I2C_Status |= I2C_Status_Completed;
                            } else {
                                I2C_State = I2C_State_Stop;
                                I2C1CONSET = _I2C1CON_PEN_MASK;
                            }
                        }
                    }
                }
                break;

            case I2C_State_Receive:   // 6
                  if(I2C_Rcvbuf_Float != NULL)
                      I2C_Rcvbuf_Float[I2C_Send_Index++] = I2C1RCV;
                  else if(I2C_Rcvbuf_Int != NULL)
                      I2C_Rcvbuf_Int[I2C_Send_Index++] = I2C1RCV;
                  else
                      I2C_Rcvbuf_String[I2C_Send_Index++] = I2C1RCV;
                  if(I2C_Send_Index < I2C_Rcvlen) {
                    I2C1CONCLR = _I2C1CON_ACKDT_MASK;
                } else {
                    I2C1CONSET = _I2C1CON_ACKDT_MASK;
                }
                I2C_State = I2C_State_Ack;
                I2C1CONSET = _I2C1CON_ACKEN_MASK;
                break;

            case I2C_State_Ack:         // 7
                if(I2C_Send_Index < I2C_Rcvlen) {
                    I2C_State = I2C_State_Receive;
                    I2C1CONSET = _I2C1CON_RCEN_MASK;
                } else {
                    if(I2C_Status & I2C_Status_BusHold) {
                        I2C_State = I2C_State_Idle;
                        I2C_Timer = 0;
                        I2C_Status &= ~(I2C_Status_NoAck | I2C_Status_Timeout | I2C_Status_InProgress | I2C_Status_Send | I2C_Status_Receive);
                        I2C_Status |= I2C_Status_Completed;
                    } else {
                        I2C_State = I2C_State_Stop;
                        I2C1CONSET = _I2C1CON_PEN_MASK;
                    }
                }
                break;

            case I2C_State_Stop:        // 8
                I2C_Timer = 0;
                I2C_Send_Index = 0;
                I2C_Slave_Sendlen = 0;
                I2C_Rcv_Tail = I2C_Rcv_Head;
                I2C_State = I2C_State_Idle;
                if(I2C_Status & I2C_Status_NoAck) {
                    mmI2Cvalue = I2C_MMI2C_NoAck;
                }
                I2C_Status &= ~(I2C_Status_NoAck | I2C_Status_Timeout | I2C_Status_BusOwned | I2C_Status_InProgress |
                                                I2C_Status_10BitAddr | I2C_Status_Send | I2C_Status_Receive | I2C_Status_Slave_Send |
                                                I2C_Status_Slave_Receive | I2C_Status_Slave_Send_Rdy | I2C_Status_Slave_Receive_Rdy | I2C_Status_Slave_Receive_Full);
                I2C_Prev_Addr = 0xffff;
                I2C1CONSET = _I2C1CON_SCLREL_MASK;
                I2C_Status |= I2C_Status_Completed;
                break;
        }
        mI2C1MClearIntFlag();                                       // clear the interrupt flag
    }


    if(mI2C1SGetIntFlag()) {                                        // Slave interrupt
#ifdef INCLUDE_I2C_SLAVE
        unsigned int i;
        if(!(I2C1STAT & _I2C1STAT_S_MASK) || I2C1STAT & _I2C1STAT_P_MASK) {
            i = I2C1RCV;
            I2C_Status &= ~(I2C_Status_Slave_Send | I2C_Status_Slave_Receive | I2C_Status_Slave_Send_Rdy |
                                            I2C_Status_Slave_Receive_Rdy | I2C_Status_Slave_Receive_Full);
            I2C_Slave_Sendlen = 0;
            I2C_Rcv_Tail = I2C_Rcv_Head;
            I2C1CONSET = _I2C1CON_SCLREL_MASK;
        } else {
            if(I2C1STAT & _I2C1STAT_R_W_MASK) {                     // send to master
                if(!(I2C1STAT & _I2C1STAT_D_A_MASK)) {              // address processing
                    I2C_Status |= I2C_Status_Slave_Send;
                    I2C_Slave_Sendlen = 0;
                    I2C_Send_Index = 0;
                    if(I2C1STAT & _I2C1STAT_RBF_MASK) {
                        i = I2C1RCV;
                    }
                }
                if(!(I2C1STAT & _I2C1STAT_ACKSTAT_MASK)) {
                    if(I2C_Slave_Sendlen > 0) {                     // write from buffer
                        I2C1TRN = I2C_Send_Buffer[I2C_Send_Index++];
                        I2C_Status &= ~I2C_Status_Slave_Receive;
                        I2C_Slave_Sendlen--;
                        I2C1CONSET = _I2C1CON_SCLREL_MASK;
                    } else {                                        // raise MMBasic slave send interrupt
                        I2C_Status |= I2C_Status_Slave_Send_Rdy;
                    }
                } else {
                    I2C_Status &= ~(I2C_Status_Slave_Send | I2C_Status_Slave_Receive | I2C_Status_Slave_Send_Rdy |
                                                    I2C_Status_Slave_Receive_Rdy | I2C_Status_Slave_Receive_Full);
                    I2C_Slave_Sendlen = 0;
                    I2C_Rcv_Tail = I2C_Rcv_Head;
                    I2C1CONSET = _I2C1CON_SCLREL_MASK;
                }
            } else {                                                // receive from master
                if(I2C1STAT & _I2C1STAT_D_A_MASK) {                 // data processing
                    i = (I2C_Rcv_Head + 1) & 0x000000ff;
                    if(i != I2C_Rcv_Tail) {                         // room available in receive buffer
                        I2C_Rcv_Buffer[I2C_Rcv_Head] = I2C1RCV;
                        I2C_Rcv_Head = i;
                        I2C1CONSET = _I2C1CON_SCLREL_MASK;
                    } else {                                        // no room in receive buffer
                        I2C_Status |= I2C_Status_Slave_Receive_Full;
                    }
                    I2C_Status &= ~I2C_Status_Slave_Send;
                    I2C_Status |= I2C_Status_Slave_Receive | I2C_Status_Slave_Receive_Rdy;
                } else {                                            // address processing
                    I2C_Slave_Sendlen = 0;
                    if(I2C1STAT & _I2C1STAT_GCSTAT_MASK) {          // general call
                        mmI2Cvalue = I2C_MMI2C_GeneralCall;
                    } else {
                        mmI2Cvalue = 0;
                    }
                    if(I2C1STAT & _I2C1STAT_RBF_MASK) {
                        i = I2C1RCV;
                        I2C1CONSET = _I2C1CON_SCLREL_MASK;
                    }
                }
            }
        }
#endif
        mI2C1SClearIntFlag();                                       // clear the interrupt flag
    }
}


/**************************************************************************************************
Enable the I2C1 module - master mode
***************************************************************************************************/
void i2c_enable(int bps) {
    if(I2C_Send_Buffer == NULL) I2C_Send_Buffer = GetMemory(255);
    I2C1BRG = (BusSpeed / (2000 * bps)) - 2;
    if(!(I2C_Status & I2C_Status_Master)) {
        mI2C1BClearIntFlag();                                       // ensure bus collision flag is clear
        mI2C1MClearIntFlag();                                       // ensure master flag is clear
        mI2C1BIntEnable(1);                                         // enable bus collision interrupt
        mI2C1MIntEnable(1);                                         // enable master interrupt
        I2C_Status |= I2C_Status_Master;
    }
    if(!(I2C_Status & I2C_Status_Enabled)) {
        I2C_Status |= I2C_Status_Enabled;
        ExtCfg(P_I2C_SDA, EXT_COM_RESERVED, 0);                     // clear BASIC interrupts and disable PIN and SETPIN
          PinSetBit(P_I2C_SDA, CNPUSET);
        ExtCfg(P_I2C_SCL, EXT_COM_RESERVED, 0);
        mI2C1SetIntPriority(5);                                     // priority 5
        I2C1CONSET = _I2C1CON_DISSLW_MASK;
        I2C1CONSET = _I2C1CON_I2CEN_MASK | _I2C1CON_STRICT_MASK;    // enable I2C1 module & strict addressing enforced
    }
    I2C_Rcv_Tail = I2C_Rcv_Head = 0;                                // reset receive buffer pointers
    I2C_Send_Index = 0;                                             // current index into I2C_Send_Buffer
}


/**************************************************************************************************
Disable the I2C1 module - master mode
***************************************************************************************************/
void i2c_disable() {
    FreeMemory(I2C_Send_Buffer);
    I2C_Send_Buffer = NULL;

    I2C_Status |= I2C_Status_Disable;
    I2C_Status &= ~(I2C_Status_Interrupt | I2C_Status_MasterCmd);
    I2C_IntLine = NULL;
    I2C_Timer = 0;
    if((I2C_Status & I2C_Status_BusOwned) && !(I2C_Status & I2C_Status_InProgress)) { // send stop if required
        I2C_State = I2C_State_Stop;
        I2C1CONSET = _I2C1CON_PEN_MASK;
        while (!(I2C_Status & I2C_Status_Completed)) {}
    }
    I2C_Status &= 0xffff000f;                                       // clear master status flags
    I2C_Rcvbuf_String = NULL;                                       // pointer to the master receive buffer
    I2C_Rcvbuf_Float = NULL;
    I2C_Rcvbuf_Int = NULL;
    I2C_Sendlen = 0;                                                // length of the master send buffer
    I2C_Rcvlen = 0;                                                 // length of the master receive buffer
    I2C_Addr = 0;                                                   // I2C device address
    I2C_Prev_Addr = 0xffff;                                         // previous I2C address
    I2C_Timeout = 0;                                                // master timeout value
    I2C_State = 0;                                                  // the state of the master state machine
    I2C_Send_Index = 0;                                             // current index into I2C_Send_Buffer
    mI2C1BIntEnable(0);                                             // disable bus collision interrupt
    mI2C1MIntEnable(0);                                             // disable master interrupt
    mI2C1BClearIntFlag();                                           // ensure bus collision flag is clear
    mI2C1MClearIntFlag();                                           // ensure master flag is clear
    if(!(I2C_Status & I2C_Status_Slave)) {
        I2C1CONCLR = _I2C1CON_I2CEN_MASK;                           // disable I2C1 module
        I2C_Status = 0;                                             // clear status flags
    }
    I2C_Rcv_Tail = I2C_Rcv_Head = 0;                                // reset receive buffer pointers

    if(ExtCurrentConfig[P_I2C_SDA] != EXT_COM_RESERVED) return;     // not open in the first place
    PinSetBit(P_I2C_SDA, CNPUCLR);                                  // remove pullup resitors that may have been set
    PinSetBit(P_I2C_SCL, CNPUCLR);
    ExtCfg(P_I2C_SDA, EXT_NOT_CONFIG, 0);                           // set pins to unconfigured
    ExtCfg(P_I2C_SCL, EXT_NOT_CONFIG, 0);
}

/**************************************************************************************************
Send and/or Receive data - master mode
***************************************************************************************************/
void i2c_masterCommand(int timer) {
    int start_type;
    if(I2C_Sendlen) I2C_Status |= I2C_Status_Send;
    if(I2C_Rcvlen) I2C_Status |= I2C_Status_Receive;
    I2C_Status &= ~(I2C_Status_Completed | I2C_Status_NoAck | I2C_Status_Timeout | I2C_Status_MasterCmd |
                                    I2C_Status_Slave_Receive | I2C_Status_Slave_Send | I2C_Status_Slave_Send_Rdy | I2C_Status_Slave_Receive_Rdy);
    I2C_Status |= I2C_Status_InProgress;
    I2C_Send_Index = 0;
    mmI2Cvalue = 0;
    if(timer) I2C_Timer = I2C_Timeout;
    if(I2C_Status & I2C_Status_BusOwned) {
        start_type = _I2C1CON_RSEN_MASK;
    } else {
        if(I2C1STAT & _I2C1STAT_S_MASK) {
            I2C_Status |= I2C_Status_MasterCmd;
            return;
        } else {
            start_type = _I2C1CON_SEN_MASK;
        }
    }
    I2C_State = I2C_State_Start;
    I2C1CONSET = start_type;
}

#ifdef INCLUDE_I2C_SLAVE


/**************************************************************************************************
Enable the I2C1 module - slave mode
***************************************************************************************************/
void i2c_slave_enable(int options) {
    int i;
    if(I2C_Send_Buffer == NULL) I2C_Send_Buffer = GetMemory(255);
    if(options & 0x01) {                                            // respond to general call
        I2C1CONSET = _I2C1CON_GCEN_MASK;
    } else {
        I2C1CONCLR = _I2C1CON_GCEN_MASK;
    }
    if(options & 0x02) {                                            // 10 bit addressing
        I2C1CONSET = _I2C1CON_A10M_MASK;
    } else {
        I2C1CONCLR = _I2C1CON_A10M_MASK;
    }
    I2C1CONSET = _I2C1CON_STREN_MASK;                               // clock stretching enabled
    I2C_Slave_Sendlen = 0;                                          // set length of the slave send buffer to 0
    I2C1ADD = I2C_Slave_Addr;
    I2C1MSK = I2C_Slave_Mask;
    I2C_Rcv_Tail = I2C_Rcv_Head = 0;                                // reset receive buffer pointers
    I2C_Send_Index = 0;                                             // current index into I2C_Send_Buffer
    if(!(I2C_Status & I2C_Status_Slave)) {
        mI2C1SClearIntFlag();                                       // ensure slave flag is clear
        mI2C1SIntEnable(1);                                         // enable slave interrupt
        I2C_Status |= I2C_Status_Slave;
    }
    if(!(I2C_Status & I2C_Status_Enabled)) {
        I2C_Status |= I2C_Status_Enabled;
        ExtCfg(P_I2C_SDA, EXT_COM_RESERVED, 0);                     // clear BASIC interrupts and disable PIN and SETPIN
        ExtCfg(P_I2C_SCL, EXT_COM_RESERVED, 0);
        mI2C1SetIntPriority(5);                                     // priority 5
        I2C1CONSET = _I2C1CON_DISSLW_MASK;
        I2C1CONSET = _I2C1CON_I2CEN_MASK | _I2C1CON_STRICT_MASK;    // enable I2C1 module & strict addressing enforced
        mmI2Cvalue = 0;
    }
    for(i = 0; i < 256; i++) I2C_Rcv_Buffer[i] = 0;
}


/**************************************************************************************************
Disable the I2C1 module - slave mode
***************************************************************************************************/
void i2c_slave_disable() {
    FreeMemory(I2C_Send_Buffer);
    I2C_Send_Buffer = NULL;
    I2C1CONCLR = _I2C1CON_GCEN_MASK | _I2C1CON_A10M_MASK;
    I2C1ADD = 0;
    I2C1MSK = 0;
    I2C_Status &= 0xff00ffff;                                       // clear slave status flags
    I2C_Slave_Send_IntLine = NULL;                                  // clear send interrupt location
    I2C_Slave_Receive_IntLine = NULL;                               // clear receive interrupt location
    I2C_Slave_Sendlen = 0;                                          // set length of the slave send buffer to 0
    I2C_Slave_Addr = 0;                                             // slave address
    I2C_Slave_Mask = 0;                                             // slave address mask
    I2C_Rcv_Tail = I2C_Rcv_Head = 0;                                // reset receive buffer pointers
    I2C_Send_Index = 0;                                             // current index into I2C_Send_Buffer
    mI2C1SIntEnable(0);                                             // disable slave interrupt
    mI2C1SClearIntFlag();                                           // ensure slave flag is clear
    I2C1CONSET = _I2C1CON_SCLREL_MASK;                              // release the clock line
    if(!(I2C_Status & I2C_Status_Master)) {
        I2C1CONCLR = _I2C1CON_I2CEN_MASK;                           // disable I2C1 module
        I2C_Status = 0;                                             // clear status flags
    }
      if(ExtCurrentConfig[P_I2C_SDA] != EXT_COM_RESERVED) return;   // not open in the first place
    ExtCfg(P_I2C_SDA, EXT_NOT_CONFIG, 0);                           // set pins to unconfigured
    ExtCfg(P_I2C_SCL, EXT_NOT_CONFIG, 0);
}


/**************************************************************************************************
Send data - slave mode
***************************************************************************************************/
void i2c_slave_send(int sendlen) {
    I2C1TRN = I2C_Send_Buffer[0];
    I2C_Status &= ~I2C_Status_Slave_Receive;
    I2C_Send_Index = 1;
    I2C_Slave_Sendlen = --sendlen;
    I2C1CONSET = _I2C1CON_SCLREL_MASK;
}


/**************************************************************************************************
Receive data - slave mode
***************************************************************************************************/
void i2c_slave_receive(int rcvlen, long long int *IntPtr, MMFLOAT *FloatPtr, char *CharPtr, MMFLOAT *rcvdlenFloat, long long int *rcvdlenInt) {
    unsigned int i, tail, tail_save;
    char *tp;
    tp = CharPtr++;
    tail = tail_save = I2C_Rcv_Tail;
    for (i = 0; i < rcvlen; i++) {
        if(tail != I2C_Rcv_Head) {
            if(FloatPtr != NULL)
                  FloatPtr[i] = I2C_Rcv_Buffer[tail];
              else if(IntPtr != NULL)
                  IntPtr[i] = I2C_Rcv_Buffer[tail];
              else
                  CharPtr[i] = I2C_Rcv_Buffer[tail];
            tail = (tail + 1) & 0x000000ff;
        } else {
            break;
        }
    }
    if(!(rcvdlenFloat == NULL))
          *rcvdlenFloat = i;
      else
          *rcvdlenInt = i;
      if(FloatPtr == NULL && IntPtr == NULL) *tp = i;
    if(i != 0) {
        mI2C1SIntEnable(0);                                         // disable slave interrupt
        if(tail_save == I2C_Rcv_Tail) {
            I2C_Rcv_Tail = tail;
            if(I2C_Status & I2C_Status_Slave_Receive_Full) {
                I2C_Status &= ~I2C_Status_Slave_Receive_Full;
                mI2C1SSetIntFlag();
            }
        }
        mI2C1SIntEnable(1);                                         // enable slave interrupt
    }
}

#endif
