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

#define COM2                        // comment this out if you do not want COM2:
#define COM_DEFAULT_BAUD_RATE       9600
#define COM_DEFAULT_BUF_SIZE        256
#define TX_BUFFER_SIZE              256


// global variables
extern char *com1_interrupt;                                        // pointer to the interrupt routine
extern int com1_ilevel;                                             // number nbr of chars in the buffer for an interrupt
extern char *com2_interrupt;                                        // pointer to the interrupt routine
extern int com2_ilevel;                                             // number nbr of chars in the buffer for an interrupt

extern volatile int com_interrupt;                                  // MMBasic interrupt flags for all serial ports

extern int com1_buf_size;                                           // buffer size
extern int com2_buf_size;

extern int com1_baud;                                               // determines the baud rate
extern int com2_baud;                                               // determines the baud rate

// global functions
void MIPS16 SerialOpen(char *spec);
void MIPS16 SerialClose(int comnbr);
unsigned char MIPS16 SerialPutchar(int comnbr, unsigned char c);
int SerialRxStatus(int comnbr);
int MIPS16 SerialTxStatus(int comnbr);

// int MIPS16 SerialGetchar(int comnbr);
int SerialGetchar(int comnbr);
