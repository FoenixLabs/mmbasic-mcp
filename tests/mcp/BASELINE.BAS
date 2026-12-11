IF MM.CMDLINE$ <> "BASELINE.BAS" THEN ERROR "startup arguments"
DIM total%, values%(3)
FOR i% = 1 TO 3
  values%(i%) = i% * i%
  total% = total% + values%(i%)
NEXT i%
IF total% <> 14 OR ABS(SQR(2) ^ 2 - 2) > 0.000001 THEN ERROR "numeric expressions"
IF twice(total%) <> 28 OR MID$("abcd", 2, 2) <> "bc" THEN ERROR "functions"
PRINT "BASELINE LANGUAGE PASS"

DIM ticks%
SETTICK 50, onTick
PAUSE 300
SETTICK 0, 0
IF ticks% < 3 THEN ERROR "tick did not dispatch during PAUSE"
stopped% = ticks%
PAUSE 150
IF ticks% <> stopped% THEN ERROR "tick did not stop"
SETTICK 50, tickLabel, 2
PAUSE 200
SETTICK 0, 0, 2
IF ticks% <= stopped% THEN ERROR "label handler did not return"
PRINT "BASELINE TIMERS PASS"

root$ = CWD$
IF UCASE$(DIR$("FIXTURE", DIR)) <> "FIXTURE" THEN ERROR "directory search"
CHDIR "FIXTURE"
IF INSTR(UCASE$(CWD$), "FIXTURE") = 0 THEN ERROR "working directory"
OPEN "DATA.BIN" FOR OUTPUT AS #1
PRINT #1, CHR$(0) + CHR$(255) + "AB";
IF LOC(#1) <> 5 OR LOF(#1) <> 4 THEN ERROR "output position or length"
CLOSE #1
OPEN "DATA.BIN" FOR APPEND AS #1
PRINT #1, "C";
CLOSE #1
OPEN "DATA.BIN" FOR INPUT AS #1
IF EOF(#1) OR LOC(#1) <> 1 OR LOF(#1) <> 5 THEN ERROR "input position or length"
IF INPUT$(2, #1) <> CHR$(0) + CHR$(255) THEN ERROR "binary file read"
IF LOC(#1) <> 3 OR INPUT$(9, #1) <> "ABC" OR NOT EOF(#1) THEN ERROR "short read at EOF"
SEEK #1, 4
IF LOC(#1) <> 4 OR INPUT$(1, #1) <> "B" THEN ERROR "seek after EOF"
CLOSE #1
COPY "DATA.BIN" TO "COPY.BIN"
OPEN "COPY.BIN" FOR OUTPUT AS #1
PRINT #1, "old destination";
CLOSE #1
COPY "DATA.BIN" TO "./COPY.BIN"
NAME "COPY.BIN" AS "RENAMED.BIN"
OPEN "RENAMED.BIN" FOR INPUT AS #1
IF INPUT$(8, #1) <> CHR$(0) + CHR$(255) + "ABC" THEN ERROR "copy or rename"
CLOSE #1
KILL "RENAMED.BIN"
KILL "DATA.BIN"
IF DIR$("*", FILE) <> "" THEN ERROR "deleted file still present"
CHDIR root$
PRINT "BASELINE FILES PASS"

ON ERROR SKIP
OPEN "MISSING.BIN" FOR INPUT AS #1
IF MM.ERRNO = 0 OR MM.ERRMSG$ = "" THEN ERROR "missing file did not report an error"
ON ERROR CLEAR
IF MM.ERRNO <> 0 OR MM.ERRMSG$ <> "" THEN ERROR "error state did not clear"
OPEN "REUSE.TXT" FOR OUTPUT AS #1
PRINT #1, "reused";
CLOSE #1
KILL "REUSE.TXT"
PRINT "BASELINE RECOVERY PASS"

IF MM.DEVICE$ = "mcp-gen1" THEN
  reserved$ = "COM1:"
ELSE
  reserved$ = "COM4:"
ENDIF
ON ERROR SKIP
OPEN reserved$ AS #1
IF INSTR(MM.ERRMSG$, "console") = 0 THEN ERROR "console UART not reserved"
ON ERROR CLEAR
IF MM.DEVICE$ = "mcp-gen2" THEN
  port$ = "COM1:"
  GOSUB uartTransfer
ENDIF
port$ = "COM2: baud=9600 parity=N data=8 stop=1"
GOSUB uartTransfer
IF MM.DEVICE$ = "mcp-gen2" THEN
  port$ = "COM3: baud=115200"
  GOSUB uartTransfer
ENDIF
PRINT "BASELINE UART PASS"
END

uartTransfer:
OPEN port$ AS #1
IF LOC(#1) <> 0 OR NOT EOF(#1) OR LOF(#1) <> 0 THEN ERROR "empty UART status"
IF INPUT$(10, #1) <> "" THEN ERROR "empty UART read"
PRINT #1, "MCP-UART-READY";
started! = TIMER
DO WHILE LOC(#1) < 4
  IF TIMER - started! > 6000 THEN ERROR "UART peer timeout"
  PAUSE 10
LOOP
packet$ = INPUT$(4, #1)
IF packet$ <> CHR$(0) + CHR$(255) + CHR$(3) + "x" THEN ERROR "UART binary input"
PRINT #1, packet$;
LINE INPUT #1, serialLine$
IF serialLine$ <> "first" THEN ERROR "UART first line"
LINE INPUT #1, serialLine$
IF serialLine$ <> "second" THEN ERROR "UART second line"
PRINT #1, "MCP-UART-DONE";
CLOSE #1
RETURN

tickLabel:
ticks% = ticks% + 1
IRETURN

SUB onTick
  LOCAL one% = 1
  ticks% = ticks% + one%
END SUB

FUNCTION twice(n%)
  twice = n% * 2
END FUNCTION
