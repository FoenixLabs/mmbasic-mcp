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


// declare the USB I/O functions
void CheckUSB(void);

// COM4 buffers
extern unsigned char *com4Rx_buf;                                   // pointer to the buffer for received characters
extern volatile int com4Rx_head, com4Rx_tail;                       // head and tail of the ring buffer for com4 Rx
extern unsigned char *com4Tx_buf;                                   // pointer to the buffer for transmitted characters
extern volatile int com4Tx_head, com4Tx_tail;                       // head and tail of the ring buffer for com4 Tx

// USB buffers
char USB_RxBuf[USB_RX_BUFFER_SIZE];
char USB_TxBuf[USB_TX_BUFFER_SIZE];
volatile int USBTxBufHead = 0;
volatile int USBTxBufTail = 0;

volatile unsigned int USBTimer;                                     // used to timeout a stalled USB transmit queue

// Because the USB copies data direct to the serial Tx buf and sends data direct from the serial Rx queue
// it does not need its own I/O buffers (except for the hardware device buffers declared above).
// The only pointer that we need is this one which keep track of where we are while reading the serial Rx buffer
//volatile int USBSerialRxBufTail = 0;

char ConsoleRxBuf[CONSOLE_RX_BUF_SIZE];
volatile int ConsoleRxBufHead = 0;
volatile int ConsoleRxBufTail = 0;

char ConsoleTxBuf[CONSOLE_TX_BUF_SIZE];
volatile int ConsoleTxBufHead = 0;
volatile int ConsoleTxBufTail = 0;

// declare the console I/O functions in this file
void initConsole(void);
void putConsole(int c);
//int kbhitConsole(void);
void initSerialConsole(void);


void initConsole(void) {
    ConsoleRxBufHead = ConsoleRxBufTail = 0;
    mT4IntEnable(0);                                                // ensure clock interrupt doesn't also call CheckUSB()
    IPC7bits.USBIP = 7;                                             // Interrupt priority, must set to != 0.
    usb_init();                                                     // Initialise USB module SFRs and firmware
    CheckUSB();
    mT4IntEnable(1);                                                // re enable the clock interrupt
    initSerialConsole();
}


/*********************************************************************************************
* Serial I/O functions for the console
**********************************************************************************************/

// initialize the UART1 serial port
void initSerialConsole(void) {
    int ConsoleInvert = 0;

    if(Option.SerialConDisabled) return;

    PinSetBit(CONSOLE_RX_PIN, CNPUSET);                             // set the pullup on Rx
    ExtCurrentConfig[CONSOLE_RX_PIN] = EXT_BOOT_RESERVED;
    ExtCurrentConfig[CONSOLE_TX_PIN] = EXT_BOOT_RESERVED;

    COM4_RX_PPS_OPEN; COM4_TX_PPS_OPEN;

    // initially just configure for 38400 baud
    UARTConfigure(UART1, UART_ENABLE_PINS_TX_RX_ONLY);
    UARTSetFifoMode(UART1, UART_INTERRUPT_ON_TX_NOT_FULL | UART_INTERRUPT_ON_RX_NOT_EMPTY);
    UARTSetLineControl(UART1, UART_DATA_SIZE_8_BITS | UART_PARITY_NONE | UART_STOP_BITS_1);
    UARTEnable(UART1, UART_ENABLE_FLAGS(UART_PERIPHERAL | UART_RX | UART_TX));
    UARTSetDataRate(UART1, BusSpeed, 38400);

    // Configure UART1 RX Interrupt (the Tx Interrupt is enabled in SerialConsolePutC())
    INTEnable(INT_SOURCE_UART_RX(UART1), INT_ENABLED);
    INTSetVectorPriority(INT_VECTOR_UART(UART1), INT_PRIORITY_LEVEL_3);
    INTSetVectorSubPriority(INT_VECTOR_UART(UART1), INT_SUB_PRIORITY_LEVEL_0);

    INTEnableInterrupts();
    // this implements the emergency reset routine
    uSec(100000);                                                   // wait for 100mS
    if(getConsole() == '!') {                                       // did we get a !
        uSec(150000);                                               // if so, wait a further 150mS and check that we receive at least four more
        if(getConsole() == '!' && getConsole() == '!' && getConsole() == '!' && getConsole() == '!') {
            int i;
            uSec(2000000);                                          // now wait for 2 sec
            for(i = 0; i < 25; i++)
                if(getConsole() != '!')                             // and check that we get at least 25 consecutive !'s
                    goto exit_test;
            ResetAllFlash();                                        // must be a reset request
            MMPrintString("\r\nMMBasic reset completed\r\n");
            // wait for the user to stop sending characters
            do {
                while(getConsole() != -1);
                uSec(100000);
            } while(getConsole() != -1);
        }
    }
    exit_test:

   // check if we are to invert the console (for RS232)
   if(Option.Invert == 2) {
        uSec(200000);
        ConsoleInvert = !PinRead(CONSOLE_RX_PIN);

    } else
        ConsoleInvert = Option.Invert;

    // finish setting up the UART including the final baudrate
    ConsoleRxBufHead = ConsoleRxBufTail;
    PinSetBit(CONSOLE_RX_PIN, CNPUCLR);                             // clear the pullup on Rx
    PinSetBit(CONSOLE_RX_PIN, ConsoleInvert ? CNPDSET:CNPUSET);     // set a pulldown/pullup on Rx so that the input does not MMFLOAT
    UARTConfigure(UART1, UART_ENABLE_PINS_TX_RX_ONLY | ((ConsoleInvert) ? (UART_INVERT_RECEIVE_POLARITY | UART_INVERT_TRANSMIT_POLARITY): 0));
    UARTSetDataRate(UART1, BusSpeed, Option.Baudrate);
}


// close the serial console and UART1 serial port
void CloseSerialConsole(void) {
    INTEnable(INT_SOURCE_UART_RX(UART1), INT_DISABLED);
    INTEnable(INT_SOURCE_UART_TX(UART1), INT_DISABLED);
    UARTEnable(UART1, UART_ENABLE_FLAGS(UART_DISABLE | UART_PERIPHERAL));
    COM4_TX_PPS_CLOSE;
    PinSetBit(CONSOLE_RX_PIN, CNPUCLR);                             // clear the pullup or pulldown on Rx
    PinSetBit(CONSOLE_RX_PIN, CNPDCLR);
    ExtCurrentConfig[CONSOLE_RX_PIN] = EXT_COM_RESERVED;            // show that they are not specially reserved
    ExtCurrentConfig[CONSOLE_TX_PIN] = EXT_COM_RESERVED;
    ExtCfg(CONSOLE_RX_PIN, EXT_NOT_CONFIG, 0);
    ExtCfg(CONSOLE_TX_PIN, EXT_NOT_CONFIG, 0);
}


// UART 1 interrupt handler
void __ISR(_UART1_VECTOR, ipl3AUTO) IntConsoleHandler(void) {
    unsigned short cc;

    // The UART is being used for the console
    if(!Option.SerialConDisabled) {
        if(INTGetFlag(INT_SOURCE_UART_RX(UART1))) {                 // Is this an RX interrupt?
            while(UARTReceivedDataIsAvailable(UART1)) {             // while there is data to read
                if(UARTGetLineStatus(UART1) & 0b1110) {             // first check for errors
                    UARTGetDataByte(UART1);                         // and if there was an error throw away the char
                    U1STACLR = 0b1110;                              // clear the error on the UART
                    continue;                                       // and try the next char
                }
                ConsoleRxBuf[ConsoleRxBufHead]  = UARTGetDataByte(UART1);   // store the byte in the ring buffer
                if(BreakKey && ConsoleRxBuf[ConsoleRxBufHead] == BreakKey) {// if the user wants to stop the progran
                    MMAbort = true;                                         // set the flag for the interpreter to see
                    ConsoleRxBufHead = ConsoleRxBufTail;                    // empty the buffer
                    break;
                }
                ConsoleRxBufHead = (ConsoleRxBufHead + 1) % CONSOLE_RX_BUF_SIZE;     // advance the head of the queue
                if(ConsoleRxBufHead == ConsoleRxBufTail) {                           // if the buffer has overflowed
                    ConsoleRxBufTail = (ConsoleRxBufTail + 1) % CONSOLE_RX_BUF_SIZE; // throw away the oldest char
                }
            }
            INTClearFlag(INT_SOURCE_UART_RX(UART1));                // Clear the RX interrupt Flag
        }

        if(INTGetFlag(INT_SOURCE_UART_TX(UART1))) {                 // Is this a Tx interrupt?
            while(UARTTransmitterIsReady(UART1) && ConsoleTxBufTail != ConsoleTxBufHead) { // while Tx is free and there is data to send
                cc = ConsoleTxBuf[ConsoleTxBufTail];
                ConsoleTxBufTail = (ConsoleTxBufTail + 1) % CONSOLE_TX_BUF_SIZE;       // advance the tail of the queue
                INTDisableInterrupts();                             // see Errata #10
                UARTSendData(UART1, (UART_DATA)cc);                 // send the byte
                INTEnableInterrupts();
            }
            if(ConsoleTxBufTail == ConsoleTxBufHead)                // if there is nothing left to send
                INTEnable(INT_SOURCE_UART_TX(UART1), INT_DISABLED); // disable the interrupt
            INTClearFlag(INT_SOURCE_UART_TX(UART1));                // Clear the Tx interrupt Flag
        }
    } else {
        // The UART is being used for COM4
        if(INTGetFlag(INT_SOURCE_UART_RX(UART1))) {                 // Is this an RX interrupt?
            while(UARTReceivedDataIsAvailable(UART1)) {             // while there is data to read
                if(UARTGetLineStatus(UART1) & 0b1110) {             // first check for errors
                    UARTGetDataByte(UART1);                         // and if there was an error throw away the char
                    U2STACLR = 0b1110;                              // clear the error on the UART
                    continue;                                       // and try the next char
                }
                cc = UARTGetData(UART1).__data;
                com4Rx_buf[com4Rx_head] = cc;                       // store the data byte in the ring buffer
                com4Rx_head = (com4Rx_head + 1) % com4_buf_size;    // advance the head of the queue
                if(com4Rx_head == com4Rx_tail) {                    // if the buffer has overflowed
                    com4Rx_tail = (com4Rx_tail + 1) % com4_buf_size;// throw away the oldest char
                }
                if(com4_ilevel != 0) {                              // do we need to check for an interrupt?
                    if(com4_ilevel < 0) {                           // if we must interrupt on a certain char received...
                        if(cc == -com4_ilevel) com_interrupt |= (1 << 4);
                    } else {                                        // if we must interrupt on the nbr of bytes in the buffer...
                        int i;
                        i = com4Rx_head - com4Rx_tail;
                        if(i < 0) i += com4_buf_size;
                        if(i >= com4_ilevel) com_interrupt |= (1 << 4);
                    }
                }
            }
            INTClearFlag(INT_SOURCE_UART_RX(UART1));                // Clear the RX interrupt Flag
        }

        if(INTGetFlag(INT_SOURCE_UART_TX(UART1))) {                 // Is this a Tx interrupt?
            while(UARTTransmitterIsReady(UART1) && com4Tx_tail != com4Tx_head) { // while Tx is free and there is data to send
                cc = com4Tx_buf[com4Tx_tail];
                com4Tx_tail = (com4Tx_tail + 1) % TX_BUFFER_SIZE;   // advance the tail of the queue
                INTDisableInterrupts();                             // see Errata #10
                UARTSendData(UART1, (UART_DATA)cc);                 // send the byte
                INTEnableInterrupts();
            }
            if(com4Tx_tail == com4Tx_head)                          // if there is nothing left to send
                INTEnable(INT_SOURCE_UART_TX(UART1), INT_DISABLED); // disable the interrupt
            INTClearFlag(INT_SOURCE_UART_TX(UART1));                // Clear the Tx interrupt Flag
        }
    }
}




// get a keystroke from the console.  Will wait forever for input
// if the char is a newline (lf) then replace it with a cr
int MMgetchar(void) {
    int c;
    static char prevchar = 0;

    loopback:
    do {
        ProcessTouch();
        CheckSDCard();
        ShowCursor(true);
        c = MMInkey();
    } while(c == -1);
    if(c == '\n' && prevchar == '\r') {
        prevchar = 0;
        goto loopback;
    }
    ShowCursor(false);
    prevchar = c;
    if(c == '\n') c = '\r';
    return c;
}



// send a character to the Console serial port
void SerialConsolePutC(int c) {
    if(!Option.SerialConDisabled) {
        while(ConsoleTxBufTail == ((ConsoleTxBufHead + 1) % CONSOLE_TX_BUF_SIZE))  // wait if the buffer is full
            INTEnable(INT_SOURCE_UART_TX(UART1), INT_ENABLED);      // enable Tx interrupt in case it was off
          if(MMAbort) {                                             // allow the user to abort a hung serial port
              ConsoleTxBufTail = ConsoleTxBufHead = 0;              // clear the buffer
              USBTxBufTail = USBTxBufHead = 0;                      // clear the buffer
              longjmp(mark, 1);                                     // and abort
          }
      ConsoleTxBuf[ConsoleTxBufHead] = c;                           // add the char
      ConsoleTxBufHead = (ConsoleTxBufHead + 1) % CONSOLE_TX_BUF_SIZE;           // advance the head of the queue
        INTEnable(INT_SOURCE_UART_TX(UART1), INT_ENABLED);          // enable Tx interrupt in case it was off
    }
}

void USBPutC(int c) {
    if(U1OTGSTAT & 1) {
        mT4IntEnable(0); //the buffer can be changed in the interrupt routine so avoid this
      if(MMAbort) {                                                 // allow the user to abort a hung serial port
          ConsoleTxBufTail = ConsoleTxBufHead = 0;                  // clear the buffer
          USBTxBufTail = USBTxBufHead = 0;                          // clear the buffer
            mT4IntEnable(1);
          longjmp(mark, 1);                                         // and abort
      }
      USB_TxBuf[USBTxBufHead] = c;                                  // add the char
      USBTxBufHead = (USBTxBufHead + 1) % USB_TX_BUFFER_SIZE;       // advance the head of the queue
        if(USBTxBufHead==USBTxBufTail)USBTxBufTail = (USBTxBufTail + 1) % USB_TX_BUFFER_SIZE; //through away the oldest character if buffer full
        mT4IntEnable(1);
    }
}



// send a character to the USB, TFT LCD or Console serial port
void putConsole(int c) {
    if(HRes) DisplayPutC(c);
    USBPutC(c);
    SerialConsolePutC(c);
}


// print a char on the Serial and USB consoles only (used in the EDIT command and dp() macro)
void SerUSBPutC(char c) {
    SerialConsolePutC(c);
    USBPutC(c);
}

// print a string on the Serial and USB consoles only (used in the EDIT command and dp() macro)
void SerUSBPutS(char *s) {
    while(*s) SerUSBPutC(*s++);
}


// returns the number of character waiting in the console input queue
int kbhitConsole(void) {
    int i;
    INTEnable(INT_SOURCE_UART_RX(UART1), INT_DISABLED);
    i = ConsoleRxBufHead - ConsoleRxBufTail;
    INTEnable(INT_SOURCE_UART_RX(UART1), INT_ENABLED);
    if(i < 0) i += CONSOLE_RX_BUF_SIZE;
    return i;
}



// get a char from the console input queue
// will return immediately with -1 if there is no character waiting
int getConsole(void) {
    int c;
    CheckAbort();
    if(ConsoleRxBufHead == ConsoleRxBufTail) return -1;
    c = ConsoleRxBuf[ConsoleRxBufTail];
    ConsoleRxBufTail = (ConsoleRxBufTail + 1) % CONSOLE_RX_BUF_SIZE;// advance the head of the queue
    return c;
}


// this is called frequently to check if CTRL-C has been pressed
void CheckAbort(void) {
    usb_service();
    if(MMAbort) {
        CloseAudio();
        ShowCursor(false);                                          // turn off cursor in case it was visible
        ConsoleRxBufHead = ConsoleRxBufTail;                        // empty the keyboard input queue
        WDTimer = 0;                                                // turn off the watchdog timer
        longjmp(mark, 1);                                           // jump back to the input prompt
    }
}



/*********************************************************************************************
* USB I/O functions
**********************************************************************************************/



/******************************************************************************************
Check the USB for work to be done.
Used to send and get data to or from the USB interface.
*******************************************************************************************/
void CheckUSB(void) {
  int i;
    static int USB5V = 0;

  if(U1OTGSTAT & 1) {                                               // is there 5V on the USB?
        if(!USB5V) uSec(10000);
        if(!(U1OTGSTAT & 1)) return;
        USB5V = true;
      // do any USB work
        if(usb_is_configured()) {
          if (!usb_out_endpoint_halted(2) && usb_out_endpoint_has_data(2)){       // check for data to be read
                const unsigned char *out_buf;
                size_t out_buf_len;
                /* Check for an empty transaction. */
                out_buf_len = usb_get_out_buffer(2, &out_buf);
                if (out_buf_len > 0){

                    for(i = 0; i < out_buf_len; i++) {                                  // if we have some data, copy it into the keyboard buffer
                        ConsoleRxBuf[ConsoleRxBufHead]  = out_buf[i];                   // store the byte in the ring buffer
                        if(BreakKey && ConsoleRxBuf[ConsoleRxBufHead] == BreakKey) {    // if the user wants to stop the progran
                            MMAbort = true;                                             // set the flag for the interpreter to see
                            ConsoleRxBufHead = ConsoleRxBufTail;                        // empty the buffer
                            break;
                        }
                        ConsoleRxBufHead = (ConsoleRxBufHead + 1) % CONSOLE_RX_BUF_SIZE;    // advance the head of the queue
                        if(ConsoleRxBufHead == ConsoleRxBufTail) {                          // if the buffer has overflowed
                            ConsoleRxBufTail = (ConsoleRxBufTail + 1) % CONSOLE_RX_BUF_SIZE;// throw away the oldest char
                        }
                    }
                    if (out_buf_len == EP_LEN) {
                        /* Wait until the IN endpoint can accept it */
                        while (usb_in_endpoint_busy(2)) ;
                        usb_send_in_buffer(2, 0);
                    }
                }

                usb_arm_out_endpoint(2);
            }
            if(USBTxBufHead != USBTxBufTail && !usb_in_endpoint_busy(2)) {
                int a=0;
                unsigned char *p=usb_get_in_buffer(2);
                while(USBTxBufHead != USBTxBufTail && a<=60) {
                    p[a++] = USB_TxBuf[USBTxBufTail];
                    USBTxBufTail = (USBTxBufTail + 1) % USB_TX_BUFFER_SIZE;       // advance the tail of the queue
                }
                usb_send_in_buffer(2, a);
            }
        }
  } else {
        if(USB5V) {
            uSec(100000);
            usb_init();                                             // re-initialise USB module SFRs and firmware
        }
        USB5V = false;
    }
}



/* Callbacks. These function names are set in usb_config.h. */

uint16_t app_get_device_status_callback()
{
  return 0x0000;
}

int8_t app_unknown_setup_request_callback(const struct setup_packet *setup)
{
  /* To use the CDC device class, have a handler for unknown setup
   * requests and call process_cdc_setup_request() (as shown here),
   * which will check if the setup request is CDC-related, and will
   * call the CDC application callbacks defined in usb_cdc.h. For
   * composite devices containing other device classes, make sure
   * MULTI_CLASS_DEVICE is defined in usb_config.h and call all
   * appropriate device class setup request functions here.
   */
  return process_cdc_setup_request(setup);
}

int16_t app_unknown_get_descriptor_callback(const struct setup_packet *pkt, const void **descriptor)
{
  return 0;
}

void app_start_of_frame_callback(void)
{

}

void app_usb_reset_callback(void)
{

}

/* CDC Callbacks. See usb_cdc.h for documentation. */


int8_t app_set_line_coding_callback(uint8_t interface,
                                    const struct cdc_line_coding *coding)
{
  return 0;
}

int8_t app_get_line_coding_callback(uint8_t interface,
                                    struct cdc_line_coding *coding)
{
  /* This is where baud rate, data, stop, and parity bits are set. */
  return 0;
}


int8_t app_send_break_callback(uint8_t interface, uint16_t duration)
{
  return 0;
}
