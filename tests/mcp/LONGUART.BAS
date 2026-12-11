DIM packet%(256), tickLimit%
portFirst% = 1
portLast% = 3
IF MM.DEVICE$ = "mcp-gen1" THEN
  portFirst% = 2
  portLast% = 2
ENDIF
FOR port% = portFirst% TO portLast%
  OPEN "COM" + FORMAT$(port%) + ":" AS #1
  n% = LINPUT(packet%(), #1, 800)
  IF n% <> 0 THEN ERROR "LINPUT did not return immediately from empty UART"
  PRINT #1, "MCP-LONG-READY";
  tickLimit% = TIMER + 5000
  DO WHILE LOC(#1) < 600
    IF TIMER > tickLimit% THEN ERROR "LONGSTRING UART receive timed out"
  LOOP
  n% = LINPUT(packet%(), #1, 800)
  IF n% <> 600 OR LLEN(packet%()) <> 600 THEN ERROR "LINPUT UART short read"
  IF LGETBYTE(packet%(), 0) <> 0 OR LGETBYTE(packet%(), 255) <> 255 THEN ERROR "LINPUT UART changed binary bytes"
  LONGSTRING PRINT #1, packet%();
  LONGSTRING LOAD packet%(), 3, "END"
  LONGSTRING PRINT #1, packet%()
  CLOSE #1
NEXT
PRINT "LONGSTRING UART PASS"
