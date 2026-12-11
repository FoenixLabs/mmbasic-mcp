OPTION BASE 1
OPTION EXPLICIT

TYPE Extra
  id AS INTEGER
END TYPE
TYPE LabelInfo
  text AS STRING LENGTH 8
END TYPE
TYPE CounterInfo
  label AS LabelInfo
  total AS INTEGER
END TYPE

INC passes%
IF BOUND(weights!(), 0) <> 1 OR BOUND(state()) <> 1 THEN ERROR "CHAIN lost array base"
IF weights!(2) <> 7.25 OR names$(2) <> "two" OR salt% <> 42 THEN ERROR "CHAIN lost scalar or array"
IF state(1).label.text <> "apples" OR state(1).total <> 42 THEN ERROR "CHAIN lost nested record array"
IF LEN(note$) <> 6 OR ASC(RIGHT$(note$, 1)) <> 255 THEN ERROR "CHAIN lost binary string"
IF large%(32200) <> 137 OR reserve%(1) <> 59 THEN ERROR "CHAIN lost large arrays"
IF NextStatic() <> 1 THEN ERROR "CHAIN carried STATIC state"

IF passes% = 1 THEN
  IF LEN(MM.CMDLINE$) <> 255 OR MM.CMDLINE$ <> handoff$ THEN ERROR "CHAIN changed explicit arguments"
  IF MM.ERRNO <> 0 THEN ERROR "CHAIN retained error state"
  ON ERROR SKIP
  PRINT #1, "closed"
  IF INSTR(MM.ERRMSG$, "not open") = 0 THEN ERROR "CHAIN retained disk handle"
  ON ERROR CLEAR
  OPEN "CHAINIO.TXT" FOR INPUT AS #1
  DIM line$
  LINE INPUT #1, line$
  CLOSE #1
  IF line$ <> "alive" THEN ERROR "CHAIN did not flush file"
  OPEN "COM2:" AS #3
  CLOSE #3
  READ oldData%
  IF oldData% <> 321 THEN ERROR "CHAIN did not reset DATA cursor"
  PAUSE 120
  IF tickCount% <> before% THEN ERROR "CHAIN retained timer handler"
  ON ERROR SKIP
  names$(1) = "sixxxx"
  IF MM.ERRNO = 0 OR names$(1) <> "one" THEN ERROR "CHAIN changed string array LENGTH"
  ON ERROR CLEAR
  ON ERROR SKIP
  salt% = 0
  IF MM.ERRNO = 0 OR salt% <> 42 THEN ERROR "CHAIN changed constant"
  ON ERROR CLEAR
ELSE
  IF MM.CMDLINE$ <> "" OR line$ <> "alive" THEN ERROR "repeated CHAIN lost globals or retained arguments"
ENDIF
IF passes% < 8 THEN CHAIN "CHAINB"
IF amount% <> 18 OR chain% <> 6 THEN ERROR "CHAIN lost source globals"
PRINT "CHAIN PASS"
END

DATA 321

FUNCTION NextStatic() AS INTEGER
  STATIC count%
  INC count%
  NextStatic = count%
END FUNCTION
