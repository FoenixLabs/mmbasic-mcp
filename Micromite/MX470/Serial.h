/***********************************************************************************************************************
MMBasic

Serial.h

Include file that contains the globals and defines for serial.c in MMBasic.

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

#define COM_DEFAULT_BAUD_RATE       9600
#define COM_DEFAULT_BUF_SIZE        256
#define TX_BUFFER_SIZE              256


// global variables
extern char *com1_interrupt;                                        // pointer to the interrupt routine
extern int com1_ilevel;                                             // number nbr of chars in the buffer for an interrupt
extern char *com2_interrupt;
extern int com2_ilevel;
extern char *com3_interrupt;
extern int com3_ilevel;
extern char *com4_interrupt;
extern int com4_ilevel;

extern volatile int com_interrupt;                                  // MMBasic interrupt flags for all serial ports

extern int com1_buf_size;                                           // buffer size
extern int com2_buf_size;
extern int com3_buf_size;
extern int com4_buf_size;

extern int com1_baud;                                               // determines the baud rate
extern int com2_baud;
extern int com3_baud;
extern int com4_baud;

// global functions
void SerialOpen(char *spec);
void SerialClose(int comnbr);
unsigned char SerialPutchar(int comnbr, unsigned char c);
int SerialRxStatus(int comnbr);
int SerialTxStatus(int comnbr);
int SerialGetchar(int comnbr);
