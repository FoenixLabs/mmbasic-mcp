OPTION BASE 1
DIM board%(3,3), dx!(2), dy!(2), hits%(2)
dx!(1)=-1.5:dy!(1)=2.75:dx!(2)=3:dy!(2)=-4
board%(2,3)=5
DIM total%=0
FOR pass%=1 TO 3
  FOR actor%=1 TO 2
    col%=CINT(dx!(actor%))+4
    row%=FIX(ABS(dy!(actor%)))
    IF col%>=1 AND col%<=3 AND row%>=1 AND row%<=3 THEN
      board%(col%,row%)=board%(col%,row%)+2*pass%
      hits%(actor%)=board%(col%,row%)-pass%
      INC total%,board%(col%,row%)
    ENDIF
  NEXT actor%
NEXT pass%
IF board%(2,2)<>12 OR board%(2,3)<>5 OR hits%(1)<>9 OR hits%(2)<>0 OR total%<>20 THEN ERROR "collision indexing"
IF CINT(dx!(1))<>-2 OR INT(dx!(1))<>-2 OR FIX(dx!(1))<>-1 THEN ERROR "float conversion"
IF 24\4\3<>2 OR 1+2*3<>7 OR -(1+2)*3<>-9 OR (NOT -1)<>0 THEN ERROR "precedence"

DIM weight% = 2
Probe 0
IF readout%<>7 THEN ERROR "initial global binding"
Probe 1
IF readout%<>15 THEN ERROR "local shadow"
Probe 0
IF readout%<>7 THEN ERROR "restored global binding"
ERASE weight%
DIM unrelated%=27
DIM weight%=6
Probe 0
IF readout%<>11 THEN ERROR "reused variable slot"

ReadEdge 3
IF readout%<>5 THEN ERROR "initial array"
REDIM PRESERVE board%(3,4)
board%(2,4)=53
ReadEdge 4
IF readout%<>53 THEN ERROR "resized array"

calls%=0
value%=7+Compute%(2)
IF value%<>13 OR calls%<>1 THEN ERROR "function fallback"
message$="abc"
IF LEFT$(message$,2)<>"ab" THEN ERROR "string fallback"
CONST limit%=7
ON ERROR SKIP
limit%=1
IF MM.ERRNO=0 OR limit%<>7 THEN ERROR "constant assignment"
ON ERROR CLEAR
divisor%=0
ON ERROR SKIP
value%=15\divisor%
IF INSTR(MM.ERRMSG$,"Divide by zero")=0 OR value%<>13 THEN ERROR "division recovery"
ON ERROR CLEAR
ON ERROR SKIP
board%(0,2)=99
IF INSTR(MM.ERRMSG$,"Dimensions")=0 OR board%(2,2)<>12 THEN ERROR "invalid subscript"
ON ERROR CLEAR
REDIM board%(4,4)
board%(2,4)=94
ReadEdge 4
IF readout%<>94 THEN ERROR "cached matrix stride"
CheckSlots
ON ERROR SKIP
DIM z%
IF INSTR(MM.ERRMSG$,"A sub/fun has the same name")=0 THEN ERROR "routine name conflict"
ON ERROR CLEAR
z
IF readout%<>57 THEN ERROR "single-letter routine"
PRINT "BYTECODE PASS"
END

SUB Probe(useLocal%)
  IF useLocal% THEN LOCAL weight% = 10
  readout%=weight%+board%(2,3)
END SUB

SUB ReadEdge(column%)
  readout%=board%(2,column%)
END SUB

FUNCTION Compute%(n%)
  INC calls%
  Compute%=3*n%
END FUNCTION

SUB CheckSlots
  LOCAL lowSlot%, s00%, s01%, s02%, s03%, s04%, s05%, s06%, s07%, s08%, s09%, s10%, s11%
  LOCAL s12%, s13%, s14%, s15%, s16%, s17%, s18%, s19%, s20%, s21%, s22%, s23%, s24%
  LOCAL s25%, s26%, s27%, s28%, s29%, s30%, s31%, s32%, highSlot%, lowAddr%, highAddr%
  lowAddr%=PEEK(VARADDR lowSlot%)
  highAddr%=PEEK(VARADDR highSlot%)
  ERASE lowSlot%, highSlot%
  LOCAL highReuse%, lowReuse%
  IF PEEK(VARADDR highReuse%)<>highAddr% THEN ERROR "highest free variable slot"
  IF PEEK(VARADDR lowReuse%)<>lowAddr% THEN ERROR "free variable slot in an earlier word"
END SUB

SUB Z
  readout%=57
END SUB
