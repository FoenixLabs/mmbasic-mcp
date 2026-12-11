' Exercise the signed 32-bit operators and their boundaries.
left%=65535:right%=65535
IF left%*right%<>-131071 THEN ERROR "32-bit wrapping product"
left%=-32768:right%=32767
IF left%*right%<>-1073709056 THEN ERROR "Signed short product"
left%=65537:right%=65539
IF left%*right%<>262147 THEN ERROR "32-bit low product"
left%=-70001:right%=60001
IF left%*right%<>94837295 THEN ERROR "Signed wrapping product"
IF left%\right%<>-1 OR left% MOD right%<>-10000 THEN ERROR "Signed quotient and remainder"
left%=70001:right%=-60001
IF left%\right%<>-1 OR left% MOD right%<>10000 THEN ERROR "Negative divisor"
left%=-2147483648:right%=-1
IF left% MOD right%<>0 THEN ERROR "Remainder overflow boundary"
ON ERROR SKIP
ignored%=left%\right%
IF INSTR(MM.ERRMSG$,"Number too large")=0 THEN ERROR "Division overflow"
ON ERROR CLEAR
IF left%>=2147483647 OR 2147483647<=left% THEN ERROR "Signed comparison extremes"
IF VAL("-2147483648")<>left% OR VAL("&H80000000")<>left% THEN ERROR "Integer parsing"
IF 2147483647+1<>left% OR left%-1<>2147483647 THEN ERROR "Integer wrap"
IF 2^31<>left% OR 2^32<>0 THEN ERROR "Integer powers"
IF (&H80000000 >> 31)<>1 OR (1 << 31)<>left% THEN ERROR "32-bit shifts"
IF HEX$(-1)<>"FFFFFFFF" OR LEN(BIN$(-1))<>32 THEN ERROR "Base formatting width"
ON ERROR SKIP
ignored%=2147483648
IF INSTR(MM.ERRMSG$,"Number too large")=0 THEN ERROR "Decimal literal overflow"
ON ERROR CLEAR
ON ERROR SKIP
ignored%=&H100000000
IF INSTR(MM.ERRMSG$,"Number too large")=0 THEN ERROR "Base literal overflow"
ON ERROR CLEAR
ON ERROR SKIP
ignored%=1 << 32
IF MM.ERRNO=0 THEN ERROR "Shift count overflow"
ON ERROR CLEAR
COUNT%=0
FOR i%=2147483646 TO 2147483647
  INC COUNT%
NEXT
FOR i%=-2147483647 TO -2147483648 STEP -1
  INC COUNT%
NEXT
IF COUNT%<>4 THEN ERROR "FOR integer boundary"
right%=0
ON ERROR SKIP
ignored%=left%\right%
IF INSTR(MM.ERRMSG$,"Divide by zero")=0 THEN ERROR "Divide by zero"
ON ERROR CLEAR
PRINT "INTEGER HELPERS PASS"

' Separate BASIC statements give the Gen2 results time to settle.
mathBase%=&HFEC03000
POKE WORD mathBase%,65537
POKE WORD mathBase%+4,65539
IF PEEK(WORD mathBase%+8)<> &H40003 OR PEEK(WORD mathBase%+12)<>1 THEN ERROR "FPGA unsigned product"
POKE WORD mathBase%+16,-70001
POKE WORD mathBase%+20,60001
IF PEEK(WORD mathBase%+24)<> &H05A71A2F OR PEEK(WORD mathBase%+28)<> &HFFFFFFFF THEN ERROR "FPGA signed product"
POKE WORD mathBase%+32,&H12345
POKE WORD mathBase%+36,&HFEDCBA98
IF PEEK(WORD mathBase%+40)<>57344 OR PEEK(WORD mathBase%+44)<>23192 THEN ERROR "FPGA unsigned quotient and remainder"
POKE WORD mathBase%+48,60001
POKE WORD mathBase%+52,-70001
IF PEEK(WORD mathBase%+56)<> &HFFFFFFFF OR PEEK(WORD mathBase%+60)<> &HFFFFD8F0 THEN ERROR "FPGA signed quotient and remainder"
PRINT "FPGA INTEGER MATH PASS"
