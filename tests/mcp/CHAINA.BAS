OPTION BASE 1
OPTION EXPLICIT

TYPE LabelInfo
  text AS STRING LENGTH 8
END TYPE
TYPE CounterInfo
  label AS LabelInfo
  total AS INTEGER
END TYPE

DIM state(1) AS CounterInfo
state(1).label.text = "apples"
state(1).total = 42
DIM weights!(2) = (2.5, 7.25)
DIM names$(2) LENGTH 5 = ("one", "two")
DIM amount% = 17, tickCount%, passes%, before%, oldData%, chain% = 5
CONST salt% = 42
DIM note$ = "keep" + CHR$(0) + CHR$(255)
DIM prefix$ = "  batch," + CHR$(34) + "north side" + CHR$(34) + CHR$(0)
DIM handoff$ = prefix$ + STRING$(255 - LEN(prefix$), " ")
DIM originArgs$ = MM.CMDLINE$

IF NextStatic() <> 1 OR NextStatic() <> 2 THEN ERROR "source STATIC"
GOSUB chain
IF chain% <> 6 THEN ERROR "CHAIN keyword collision"
TryNested
IF amount% <> 18 THEN ERROR "nested CHAIN recovery"

OPEN "CHAINIO.TXT" FOR OUTPUT AS #1
OPEN "COM2:" AS #3
READ oldData%
IF oldData% <> 100 THEN ERROR "source DATA cursor"
ON ERROR SKIP
CHAIN "ABSENT", "missing file"
IF MM.ERRNO = 0 THEN ERROR "CHAIN accepted a missing file"
ON ERROR CLEAR
ON ERROR SKIP
CHAIN "CHAINLONG", "invalid line"
IF MM.ERRNO = 0 THEN ERROR "CHAIN accepted a long line"
ON ERROR CLEAR
ON ERROR SKIP
CHAIN "CHAINBAD", "wrong TYPE"
IF INSTR(MM.ERRMSG$, "changes TYPE") = 0 THEN ERROR "CHAIN accepted a changed TYPE"
ON ERROR CLEAR
ON ERROR SKIP
CHAIN "CHAINDUP", "duplicate SUBs"
IF INSTR(MM.ERRMSG$, "Duplicate name") = 0 THEN ERROR "CHAIN accepted duplicate routines"
ON ERROR CLEAR
IF MM.CMDLINE$ <> originArgs$ OR state(1).label.text <> "apples" THEN ERROR "failed CHAIN changed arguments or globals"
READ oldData%
IF oldData% <> 200 OR NextStatic() <> 3 THEN ERROR "failed CHAIN changed DATA cursor or routines"
IF LOC(#3) <> 0 THEN ERROR "failed CHAIN changed UART"
DIM large%(32200), reserve%(32200)
DIM heapPad%(32200, 2)
large%(32200) = 137
reserve%(1) = 59
ON ERROR SKIP
CHAIN "CHAINMEM", "allocation failure"
IF INSTR(MM.ERRMSG$, "Not enough memory") = 0 THEN ERROR "CHAIN preflight memory check"
ON ERROR CLEAR
IF large%(32200) <> 137 OR reserve%(1) <> 59 THEN ERROR "failed allocation changed arrays"
PRINT #1, "alive"
SETTICK 100, OldTick
before% = tickCount%
CHAIN "CHAIN" + "B", handoff$
ERROR "CHAIN returned to source"

chain:
INC chain%
RETURN

DATA 100, 200

FUNCTION NextStatic() AS INTEGER
  STATIC count%
  INC count%
  NextStatic = count%
END FUNCTION

SUB TryNested
  LOCAL private% = 8
  ON ERROR SKIP
  CHAIN "CHAINB"
  IF INSTR(MM.ERRMSG$, "top level") = 0 OR private% <> 8 THEN ERROR "CHAIN inside sub"
  INC amount%
END SUB

SUB OldTick
  INC tickCount%
END SUB
