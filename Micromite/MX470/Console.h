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

#define CONSOLE_RX_BUF_SIZE 256
extern char ConsoleRxBuf[CONSOLE_RX_BUF_SIZE];
extern volatile int ConsoleRxBufHead;
extern volatile int ConsoleRxBufTail;

#define CONSOLE_TX_BUF_SIZE 2048                    // this is made a large size so that the serial console does not slow down the USB and LCD consoles
extern char ConsoleTxBuf[CONSOLE_TX_BUF_SIZE];
extern volatile int ConsoleTxBufHead;
extern volatile int ConsoleTxBufTail;

// declare the console I/O functions
extern void initConsole(void);
extern int MMgetchar(void);
extern int kbhitConsole(void);
extern void putConsole(int c);
extern int getConsole(void);

extern void CheckAbort(void);

extern void putConsole(int c);
extern int kbhitConsole(void);

extern void initSerialConsole(void);
extern void CloseSerialConsole(void);
extern void SerialConsolePutC(int c);

extern void USBPutC(int c);
extern void SerUSBPutC(char c);
extern void SerUSBPutS(char *s);


/*****************************************************************************************************************************
USB specific defines
******************************************************************************************************************************/

extern void CheckUSB(void);

#define USB_RX_BUFFER_SIZE    128
#define USB_TX_BUFFER_SIZE    2048
extern volatile int USBTxBufHead;
extern volatile int USBTxBufTail;
extern char USB_RxBuf[USB_RX_BUFFER_SIZE];
extern char USB_TxBuf[USB_TX_BUFFER_SIZE];


extern volatile unsigned int USBTimer;
#define USBTIMEOUT  30                  // timeout for USB transmit data
