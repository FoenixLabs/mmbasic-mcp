' Exercise statement and expression bytecode through the BASIC entry points.
OPTION EXPLICIT
DIM counter%, repeats%, total%, phase%, observed%, checks%
DIM labelText$
DIM table!(1,1,1)
DIM tileCode!=33, tileKind!
SelectTile(tileCode!-32,tileKind!)
IF tileKind!<>12 THEN ERROR "VM SELECT routine parameter and reference result"
SelectTile(98,tileKind!)
IF tileKind!<>610 THEN ERROR "VM SELECT routine case range"
SelectLocalTile
table!(1,1,1)=2.5
labelText$=MakeLabel$("Ab,C")
IF labelText$<>"[AB,C]" OR LEN(labelText$)<>6 THEN ERROR "VM string expression"
IF EVAL("2^4+3*4")<>28 OR EVAL("1.25e1/2")<>6.25 THEN ERROR "VM numeric precedence"
IF table!(1,ABS(-1),CINT(0.5))<>2.5 THEN ERROR "VM array subscripts"
IF &HF0000000>>28<>15 OR -2147483648<>(&H80000000) THEN ERROR "VM bit pattern"

FOR RePeAtS%=1 TO 3
  GOSUB Accumulate
  IF repeats%=2 THEN IF labelText$="[AB,C]" THEN INC checks%
  IF repeats%=3 THEN labelText$="[A]" ELSE labelText$=MakeLabel$("Ab,C")
NEXT repeats%
IF checks%<>1 OR total%<>18 OR labelText$<>"[A]" THEN ERROR "VM branch or call"
SELECT CASE labelText$
  CASE < "[B]"+"x"
    INC checks%
  CASE ELSE
    ERROR "VM string relation"
END SELECT
SELECT CASE total%
  CASE >= 3*6
    INC checks%
  CASE ELSE
    ERROR "VM numeric relation"
END SELECT

' Native functions can call back into the VM while the outer expression is running.
IF Recursive%(5)<>15 OR EVAL("MakeLabel$("+CHR$(34)+"x"+CHR$(34)+")")<>"[X]" THEN ERROR "VM nested execution"
ON ERROR IGNORE
observed%=Touch%()+1\0
ON ERROR ABORT
IF INSTR(MM.ERRMSG$,"Divide by zero")=0 OR phase%<>1 OR observed%<>0 THEN ERROR "VM recovery"
ON ERROR CLEAR
ON ERROR IGNORE
observed%=Touch%() + (3*4
ON ERROR ABORT
IF INSTR(MM.ERRMSG$,"No closing bracket")=0 OR phase%<>2 THEN ERROR "VM error order"
ON ERROR CLEAR
IF checks%<>3 THEN ERROR "VM select result"
PRINT "VM COMPAT PASS"
END

Accumulate:
FOR counter%=1 TO 3
  IF counter%=2 THEN CONTINUE FOR
  INC total%,counter%+1
NEXT counter%
RETURN

FUNCTION MakeLabel$(input$)
  MakeLabel$="["+UCASE$(input$)+"]"
END FUNCTION

FUNCTION Recursive%(n%)
  IF n%>0 THEN Recursive%=n%+recursive%(n%-1)
END FUNCTION

FUNCTION Touch%()
  INC phase%
  Touch%=1
END FUNCTION

SUB SelectTile(code, kind)
  SELECT CASE code
    CASE 0: kind=0
    CASE 1: kind=12
    CASE 88 TO 105: kind=512+code
  END SELECT
END SUB

SUB SelectLocalTile
  LOCAL kind
  SelectTile(33-32,kind)
  IF kind<>12 THEN ERROR "VM SELECT result passed through caller LOCAL"
END SUB
