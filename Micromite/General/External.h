/***********************************************************************************************************************
MMBasic

External.h

Define the MMBasic commands for reading and writing to the digital and analog input/output pins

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



/**********************************************************************************
 the C language function associated with commands, functions or operators should be
 declared here
**********************************************************************************/
#if !defined(INCLUDE_COMMAND_TABLE) && !defined(INCLUDE_TOKEN_TABLE)
// format:
//      void cmd_???(void)
//      void fun_???(void)
//      void op_???(void)

void MIPS16 cmd_setpin(void);
void cmd_pulse(void);

void cmd_pin(void);
void fun_pin(void);

void cmd_port(void);
void fun_port(void);

void MIPS16 cmd_ir(void);
#if defined(INCL_LCD)
  void MIPS16 cmd_lcd(void);
#endif
void MIPS16 cmd_keypad(void);
#if defined(INCL_DISTANCE)
void MIPS16 fun_distance(void);
#endif
void fun_pulsin(void);
#if defined(INCL_DHT22)
void MIPS16 cmd_dht22(void);
#endif

#endif



/**********************************************************************************
 All command tokens tokens (eg, PRINT, FOR, etc) should be inserted in this table
**********************************************************************************/
#ifdef INCLUDE_COMMAND_TABLE
// the format is:
//    TEXT        TYPE                P  FUNCTION TO CALL
// where type is always T_CMD
// and P is the precedence (which is only used for operators and not commands)

  { "Pin(",      T_CMD | T_FUN,   0, cmd_pin              },
  { "SetPin",        T_CMD,           0, cmd_setpin       },
  { "Pulse",         T_CMD,           0, cmd_pulse        },
  { "Port(",         T_CMD | T_FUN,   0, cmd_port         },
  { "IR",            T_CMD,           0, cmd_ir           },

#if !defined(LITE)
#if defined(INCL_LCD)
  { "LCD",           T_CMD,           0, cmd_lcd          },
#endif
  { "KeyPad",        T_CMD,           0, cmd_keypad       },
#endif

#if defined(INCL_DHT22)
  { "DHT22",         T_CMD,           0, cmd_dht22        },
  { "HUMID",         T_CMD,           0, cmd_dht22        },
#endif

#endif


/**********************************************************************************
 All other tokens (keywords, functions, operators) should be inserted in this table
**********************************************************************************/
#ifdef INCLUDE_TOKEN_TABLE
// the format is:
//    TEXT        TYPE                P  FUNCTION TO CALL
// where type is T_NA, T_FUN, T_FNA or T_OPER augmented by the types T_STR and/or T_NBR
// and P is the precedence (which is only used for operators)
  { "Pin(",          T_FUN | T_NBR | T_INT, 0, fun_pin     },
  { "Port(",         T_FUN | T_INT,   0, fun_port          },

#if defined(INCL_DISTANCE)
  { "Distance(",     T_FUN | T_NBR,   0, fun_distance      },
#endif

  { "Pulsin(",       T_FUN | T_NBR,   0, fun_pulsin        },

#endif


#if !defined(INCLUDE_COMMAND_TABLE) && !defined(INCLUDE_TOKEN_TABLE)
// General definitions used by other modules

#ifndef EXTERNAL_HEADER
#define EXTERNAL_HEADER

#define NBR_PULSE_SLOTS     5                       // number of concurrent pulse commands, each entry is 8 bytes


extern char *InterruptReturn;
extern int check_interrupt(void);
extern void MIPS16 ClearExternalIO(void);


/****************************************************************************************************************************
New, more portable, method of manipulating an I/O pin
*****************************************************************************************************************************/

// the basic functions
extern void PinSetBit(int pin, unsigned int offset);
extern int PinRead(int pin);
extern volatile unsigned int *GetPortAddr(int pin, unsigned int offset);
extern int GetPinBit(int pin);

// some useful defines
#define PinOpenCollectorOn(x)   PinSetBit(x, ODCSET)
#define PinOpenCollectorOff(x)  PinSetBit(x, ODCCLR)
#define PinHigh(x)              PinSetBit(x, LATSET)
#define PinLow(x)               PinSetBit(x, LATCLR)
#define PinSetOutput(x)         PinSetBit(x, TRISCLR)
#define PinSetInput(x)          PinSetBit(x, TRISSET)

// Define the offsets from the PORT address
#define ANSEL               -8
#define ANSELCLR            -7
#define ANSELSET            -6
#define ANSELINV            -5
#define TRIS                -4
#define TRISCLR             -3
#define TRISSET             -2
#define TRISINV             -1
#define PORT                0
#define PORTCLR             1
#define PORTSET             2
#define PORTINV             3
#define LAT                 4
#define LATCLR              5
#define LATSET              6
#define LATINV              7
#define ODC                 8
#define ODCCLR              9
#define ODCSET              10
#define ODCINV              11
#define CNPU                12
#define CNPUCLR             13
#define CNPUSET             14
#define CNPUINV             15
#define CNPD                16
#define CNPDCLR             17
#define CNPDSET             18
#define CNPDINV             19
#define CNCON               20
#define CNCONCLR            21
#define CNCONSET            22
#define CNCONINV            23
#define CNEN                24
#define CNENCLR             25
#define CNENSET             26
#define CNENINV             27
#define CNSTAT              28
#define CNSTATCLR           29
#define CNSTATSET           30
#define CNSTATINV           31


#define EXT_NOT_CONFIG            0
#define EXT_ANA_IN                1
#define EXT_DIG_IN                2
#define EXT_FREQ_IN               3
#define EXT_PER_IN                4
#define EXT_CNT_IN                5
#define EXT_INT_HI                6
#define EXT_INT_LO                7
#define EXT_DIG_OUT               8
#define EXT_OC_OUT                9
#define EXT_INT_BOTH             10
#define EXT_COM_RESERVED        100                 // this pin is reserved and SETPIN and PIN cannot be used
#define EXT_BOOT_RESERVED       101                 // this pin is reserved at bootup and cannot be used
#define EXT_DS18B20_RESERVED    102                 // this pin is reserved for DS18B20 and cannot be used

extern int ExtCurrentConfig[MAXNBRPINS + 1];
extern volatile int INT1Count, INT1Value, INT1InitTimer, INT1Timer;
extern volatile int INT2Count, INT2Value, INT2InitTimer, INT2Timer;
extern volatile int INT3Count, INT3Value, INT3InitTimer, INT3Timer;
extern volatile int INT4Count, INT4Value, INT4InitTimer, INT4Timer;

extern void MIPS16 initExtIO(void);
extern void MIPS16 ExtCfg(int pin, int cfg, int option) ;
extern void ExtSet(int pin, int val);
extern int ExtInp(int pin);

// for CheckPin() action can be set to:
#define CP_CHECKALL          0b0000     // abort with an error if invalid, in use or reserved
#define CP_NOABORT           0b0001     // the function will not abort with an error
#define CP_IGNORE_INUSE      0b0010     // the function will ignore pins that are in use (but not including reserved pins)
#define CP_IGNORE_RESERVED   0b0100     // the function will ignore reserved pins (EXT_COM_RESERVED and EXT_BOOT_RESERVED)
#define CP_IGNORE_BOOTRES    0b1000     // the function will ignore the boot reserved pins (EXT_BOOT_RESERVED)
extern int MIPS16 CheckPin(int pin, int action);

extern int InterruptUsed;

// IR related stuff
extern void *IrDev, *IrCmd;
extern char IrVarType, IrState, IrGotMsg;
extern int IrBits, IrCount;
extern char *IrInterrupt;
void MIPS16 IrInit(void);
void MIPS16 IrReset(void);
//void IRSendSignal(int pin, int half_cycles);

// numpad declares
extern char *KeypadInterrupt;
int KeypadCheck(void);

// various states for the IR decoder
#define IR_CLOSED                   0
#define IR_WAIT_START               1
#define IR_WAIT_START_END           2
#define SONY_WAIT_BIT_START         3
#define SONY_WAIT_BIT_END           4
#define NEC_WAIT_FIRST_BIT_START    5
#define NEC_WAIT_BIT_START          7
#define NEC_WAIT_BIT_END            8
#define elapsed             ((1000 * TMR1) / (BusSpeed / 8000))


#endif
#endif

