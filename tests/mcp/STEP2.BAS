' Existing variables and labels can still have the new command names.
inc% = 4
INC inc%
INC inc%, -2
IF inc% <> 3 THEN ERROR "INC integer or name collision"
rename = 1.5
INC rename, 0.25
IF rename <> 1.75 THEN ERROR "INC float or RENAME assignment"
GOSUB inc
IF inc% <> 8 THEN ERROR "INC label"
ERASE rename
DIM rename%(2)
rename%(1) = 5
INC rename%(1), 2
IF rename%(1) <> 7 THEN ERROR "INC array or RENAME array assignment"

DIM bounded$(2) LENGTH 4
bounded$(1) = "ab"
INC bounded$(1), bounded$(1)
IF bounded$(1) <> "abab" THEN ERROR "INC string or self append"
ON ERROR SKIP
INC bounded$(1), "c"
IF MM.INFO(ERRNO) = 0 OR bounded$(1) <> "abab" THEN ERROR "INC string capacity"
ON ERROR CLEAR
CONST constant% = 1
ON ERROR SKIP
INC constant%
IF MM.ERRNO = 0 OR constant% <> 1 THEN ERROR "INC constant"
ON ERROR CLEAR
maxint% = &H7FFFFFFF
ON ERROR SKIP
INC maxint%
IF MM.ERRNO = 0 OR maxint% <> &H7FFFFFFF THEN ERROR "INC overflow"
ON ERROR CLEAR

' Float storage, fast arithmetic, and integer and binary conversions.
DIM singles!(1)
singles!(0) = 16777216.0
IF singles!(0) + 1.0 <> singles!(0) OR singles!(0) + 2.0 <> 16777218 THEN ERROR "single precision"
IF PEEK(VARADDR singles!(1)) - PEEK(VARADDR singles!(0)) <> 4 THEN ERROR "float array stride"
addr% = PEEK(VARADDR singles!(0))
singles!(1) = 3.5
POKE FLOAT addr%, 1.5
IF singles!(0) <> 1.5 OR PEEK(FLOAT addr%) <> 1.5 OR singles!(1) <> 3.5 THEN ERROR "float memory access"
IF VAL("16777217.0") <> 16777216.0 THEN ERROR "single precision VAL"
IF INT(16777217) <> 16777217 OR FIX(16777217) <> 16777217 THEN ERROR "integer precision"
IF INT(-1.5) <> -2 OR FIX(-1.5) <> -1 THEN ERROR "INT and FIX rounding"
IF CINT(0.49999997) <> 0 OR CINT(-0.5) <> -1 THEN ERROR "float integer rounding"
IF CINT(-2147483648.0) <> &H80000000 THEN ERROR "least integer"
ON ERROR SKIP
rounded% = CINT(2147483648.0)
IF MM.ERRNO = 0 THEN ERROR "float integer overflow"
ON ERROR CLEAR
encoded$ = BIN2STR$(SINGLE, 16777217)
IF LEN(encoded$) <> 4 OR STR2BIN(SINGLE, encoded$) <> 16777216.0 THEN ERROR "single rounding tie"
IF STR2BIN(SINGLE, BIN2STR$(SINGLE, 16777219)) <> 16777220.0 THEN ERROR "single rounding carry"
IF STR2BIN(SINGLE, BIN2STR$(SINGLE, -16777217)) <> -16777216.0 THEN ERROR "negative single rounding tie"
IF STR2BIN(SINGLE, BIN2STR$(SINGLE, &H7FFFFFFF)) <> 2147483648.0 THEN ERROR "32-bit integer to single carry"
IF VAL("1.000000059604644775390625") <> 1.0 THEN ERROR "decimal midpoint rounding"
IF VAL("1.000000059604644775390626") <> 1.0000001192092896 THEN ERROR "decimal midpoint rounded twice"
IF VAL("0x1.4p-1") <> 0.625 THEN ERROR "hexadecimal float input"
ON ERROR SKIP
encoded$ = BIN2STR$(DOUBLE, 1.5)
IF INSTR(MM.ERRMSG$, "Invalid binary type") = 0 THEN ERROR "DOUBLE binary type still enabled"
ON ERROR CLEAR
DIM cells%(1) = (0, 42)
addr% = PEEK(VARADDR cells%(0))
IF PEEK(VARADDR cells%(1)) - addr% <> 4 THEN ERROR "integer array stride"
POKE INTEGER addr%, -27
IF cells%(0) <> -27 OR PEEK(INTEGER addr%) <> -27 OR cells%(1) <> 42 THEN ERROR "integer memory access"
IF PEEK(VAR cells%(0), 3) <> &HE5 THEN ERROR "integer byte layout"
encoded$ = BIN2STR$(INT64, -27)
IF LEN(encoded$) <> 8 OR STR2BIN(INT64, encoded$) <> -27 THEN ERROR "signed wide file encoding"
encoded$ = BIN2STR$(UINT64, &HFFFFFFFF)
IF LEN(encoded$) <> 8 OR STR2BIN(UINT64, encoded$) <> -1 OR ASC(MID$(encoded$, 5, 1)) <> 0 THEN ERROR "unsigned wide file encoding"
ON ERROR SKIP
rounded% = STR2BIN(INT64, STRING$(4, CHR$(0)) + CHR$(1) + STRING$(3, CHR$(0)))
IF MM.ERRNO = 0 THEN ERROR "wide integer decoding overflow"
ON ERROR CLEAR
tiny! = STR2BIN(SINGLE, CHR$(1) + STRING$(3, CHR$(0)))
IF VAL(STR$(tiny!)) <> tiny! OR tiny! = 0 THEN ERROR "float subnormal formatting"
IF STR$(1.5) <> "1.5" OR STR$(1.25, 4, 3, "0") <> "0001.250" THEN ERROR "float formatting"
IF FORMAT$(16777217, "%.0f") <> "16777217" OR STR$(16777217, 0, -7) <> "1.6777217e+07" THEN ERROR "integer formatting"
IF STR$(-9.223372e18, 22, 0, "0") <> "-009223372036854775808" THEN ERROR "large float formatting"
IF FORMAT$(&H80000000, "%.0f") <> "-2147483648" OR FORMAT$(2.5, "%.0f") <> "2" OR FORMAT$(3.5, "%.0f") <> "4" THEN ERROR "format exact integers and ties"
IF STR$(2.5, 0, 0) <> "3" OR STR$(-2.5, 0, 0) <> "-3" THEN ERROR "STR ties"
IF FORMAT$(99.5, "%.2g") <> "1e+02" OR FORMAT$(0.125, "%.2E") <> "1.25E-01" THEN ERROR "format scientific or carry"
IF FORMAT$(1.25, "[%-+08.2f]") <> "[+1.25   ]" THEN ERROR "format flags and padding"
IF FORMAT$(tiny!, "%.8e") <> "1.40129846e-45" THEN ERROR "format subnormal precision"
IF FORMAT$(3.402823466e38, "%.0f") <> "340282346638528859811704183484516925440" THEN ERROR "format FLT_MAX"
IF STR$(STR2BIN(SINGLE, CHR$(0) + CHR$(0) + CHR$(128) + CHR$(127))) <> "inf" THEN ERROR "format infinity"
IF FORMAT$(STR2BIN(SINGLE, CHR$(0) + CHR$(0) + CHR$(0) + CHR$(128)), "%+.1f") <> "-0.0" THEN ERROR "format negative zero"

' These vectors run through the FPGA on supported Gen2 hardware and software elsewhere.
IF 1.5 + 2.25 <> 3.75 OR 1.5 - 2.25 <> -0.75 THEN ERROR "float add and subtract"
IF 3.0 * 2.5 <> 7.5 OR 15.0 / 2.0 <> 7.5 OR SQR(2.25) <> 1.5 THEN ERROR "float mul div sqrt"
small! = STR2BIN(SINGLE, CHR$(0) + CHR$(0) + CHR$(&H80) + CHR$(0))
IF BIN2STR$(SINGLE, small! / 2.0) <> CHR$(0) + CHR$(0) + CHR$(&H40) + CHR$(0) THEN ERROR "float underflow"
IF BIN2STR$(SINGLE, tiny! * 2.0) <> CHR$(2) + STRING$(3, CHR$(0)) THEN ERROR "float subnormal operand"
IF MM.DEVICE$ = "mcp-gen2" THEN
  IF PEEK(WORD &HFEC0401C) = &H46505531 THEN
    ctrl% = PEEK(WORD &HFEC04000)
    oldA% = PEEK(WORD &HFEC04008)
    oldB% = PEEK(WORD &HFEC0400C)
    POKE WORD &HFEC04000, &H400
    POKE WORD &HFEC04008, &H3F800000
    POKE WORD &HFEC0400C, &H40000000
    IF 3.0 * 2.5 <> 7.5 OR SQR(2.25) <> 1.5 THEN ERROR "FPGA result with saved registers"
    IF PEEK(WORD &HFEC04000) <> &H400 OR PEEK(WORD &HFEC04008) <> &H3F800000 OR PEEK(WORD &HFEC0400C) <> &H40000000 THEN ERROR "FPGA operand preservation"
    POKE WORD &HFEC04000, ctrl%
    POKE WORD &HFEC04008, oldA%
    POKE WORD &HFEC0400C, oldB%
  ENDIF
ENDIF

IF ABS(ATAN2(1, -1) - 3 * PI / 4) > 0.0000001 THEN ERROR "ATAN2 quadrant"
IF CHOICE(0.5, 7, 1 / 0) <> 7 THEN ERROR "CHOICE true branch"
IF CHOICE(0, 1 / 0, "text") <> "text" THEN ERROR "CHOICE false branch"
IF CHOICE(0, "", 2.25) <> 2.25 THEN ERROR "CHOICE float result"
quote$ = CHR$(34)
csv$ = " a ; " + quote$ + "b;c" + quote$ + " ;"
IF FIELD$(csv$, 1, ";", quote$) <> "a" THEN ERROR "FIELD trim"
IF FIELD$(csv$, 2, ";", quote$) <> quote$ + "b;c" + quote$ THEN ERROR "FIELD quote"
IF FIELD$("a,,b", 2) <> "" OR FIELD$("a", 2) <> "" THEN ERROR "FIELD empty"
IF FIELD$("a" + CHR$(0) + "b", 2, CHR$(0)) <> "b" THEN ERROR "FIELD raw bytes"

pattern$ = "value=%09.3f"
IF FORMAT$(24.1, pattern$) <> "value=00024.100" THEN ERROR "FORMAT width"
IF pattern$ <> "value=%09.3f" OR FORMAT$(45) <> "45" THEN ERROR "FORMAT input changed"
ON ERROR SKIP
bad$ = FORMAT$(1, "%f%n")
IF MM.ERRNO = 0 THEN ERROR "FORMAT bad conversion"
ON ERROR CLEAR
ON ERROR SKIP
bad$ = FORMAT$(1, "%.1000000f")
IF MM.ERRNO = 0 THEN ERROR "FORMAT precision limit"
ON ERROR CLEAR

IF EPOCH("1970-01-01 00:00:00") <> 0 THEN ERROR "epoch origin"
IF DATETIME$(-1) <> "31-12-1969 23:59:59" THEN ERROR "negative epoch"
IF DATETIME$(EPOCH("29/02/00 12:00:00")) <> "29-02-2000 12:00:00" THEN ERROR "leap date"
IF DAY$("2024-02-29") <> "Thursday" THEN ERROR "weekday"
IF DATETIME$(&H80000000) <> "13-12-1901 20:45:52" OR EPOCH("13-12-1901 20:45:52") <> &H80000000 THEN ERROR "first epoch"
IF DATETIME$(&H7FFFFFFF) <> "19-01-2038 03:14:07" OR EPOCH("19-01-2038 03:14:07") <> &H7FFFFFFF THEN ERROR "last epoch"
ON ERROR SKIP
stamp% = EPOCH("19-01-2038 03:14:08")
IF INSTR(MM.ERRMSG$, "outside INTEGER range") = 0 THEN ERROR "epoch overflow"
ON ERROR CLEAR
ON ERROR SKIP
stamp% = EPOCH("29-02-2100 00:00:00")
IF MM.ERRNO = 0 THEN ERROR "invalid leap date accepted"
ON ERROR CLEAR
DATE$ = "29-02-2028"
TIME$ = "12:34:56"
IF LEFT$(DATETIME$(NOW), 10) <> "29-02-2028" OR DAY$(NOW) <> "Tuesday" THEN ERROR "RTC NOW"
IF ABS(EPOCH(NOW) - EPOCH("2028-02-29 12:34:56")) > 10 THEN ERROR "epoch NOW"

IF MM.INFO$(DEVICE) <> MM.DEVICE$ OR MM.INFO(VERSION) <> MM.VER THEN ERROR "MM.INFO identity"
IF MM.INFO(HRES) <> MM.HRES OR MM.INFO(VRES) <> MM.VRES THEN ERROR "MM.INFO display"
IF MM.INFO(FONTWIDTH) <> 8 OR MM.INFO(FONTHEIGHT) <> 16 THEN ERROR "MM.INFO font"
IF MM.INFO(EXISTS DIR "FIXTURE") <> 1 OR MM.INFO(FILESIZE "FIXTURE") <> -2 THEN ERROR "MM.INFO directory"
IF MM.INFO(EXISTS DIR ".") <> 1 OR MM.INFO$(DIRECTORY) <> CWD$ THEN ERROR "MM.INFO current directory"
root$ = CWD$
CHDIR "FIXTURE"
IF MM.INFO$(DIRECTORY) <> CWD$ + "/" THEN ERROR "MM.INFO directory suffix"
IF MM.INFO(EXISTS DIR ".") <> 1 THEN ERROR "MM.INFO relative directory"
CHDIR root$
OPEN "OLD.TXT" FOR OUTPUT AS #1
PRINT #1, "abc";
CLOSE #1
RENAME "OLD.TXT" AS "NEW.TXT"
IF MM.INFO(EXISTS FILE "OLD.TXT") <> 0 OR MM.INFO(FILESIZE "OLD.TXT") <> -1 THEN ERROR "MM.INFO missing file"
IF MM.INFO(EXISTS FILE "NEW.TXT") <> 1 OR MM.INFO(FILESIZE "NEW.TXT") <> 3 THEN ERROR "RENAME or MM.INFO file size"
KILL "NEW.TXT"
ON ERROR SKIP
dummy% = MM.INFO(BOGUS)
IF MM.INFO$(ERRMSG) = "" THEN ERROR "MM.INFO unsupported option"
ON ERROR CLEAR
' Several names share the same first four bytes and are accessed in different scopes.
slot%=10
slotPeer%=20
slotName012345678901234567890123%=30
IF ScopeProbe(2)<>16 OR ScopeProbe(3)<>19 THEN ERROR "LOCAL shadow or reused slot"
IF SLOT%<>10 OR SlotPeer%<>20 OR slotName012345678901234567890123%<>30 THEN ERROR "Variable names or globals"
ERASE slotPeer%
DIM slotReuse%(2)
slotReuse%(2)=40
IF slotReuse%(2)<>40 OR slotName012345678901234567890123%<>30 THEN ERROR "ERASE reused slot"
aBc%=31:AbCd%=32:abcdX%=33:abcdXY%=34
IF ABC%<>31 OR abcd%<>32 OR abcdx%<>33 OR abcdxy%<>34 THEN ERROR "Variable prefix and exact name length"
ERASE abcdXY%
abcdY%=35
IF AbCdX%<>33 OR abcdY%<>35 OR AbCd%<>32 THEN ERROR "Variable prefix after slot reuse"
ERASE abcd%
ab%=36
IF AB%<>36 OR abc%<>31 OR abcdX%<>33 THEN ERROR "Short variable after slot reuse"
' Nested arguments must retain caller-owned strings across callee cleanup.
IF TempDepth$(4)<>"((((core]]]]" THEN ERROR "Nested temporary string result"
FOR recovery%=1 TO 40
  ON ERROR SKIP
  scratch$=TempWrap$(LEFT$("left",3),123)
  IF MM.ERRNO=0 THEN ERROR "Invalid temporary argument accepted"
  ON ERROR CLEAR
  IF TempDepth$(2)<>"((core]]" THEN ERROR "Temporary memory after skipped error"
NEXT recovery%
' Reenter the same blocks with different conditions and SELECT expressions.
flowSum%=0
FOR flowPass%=0 TO 3
  IF flowPass%=1 THEN
    IF 0 THEN
      ERROR "Nested IF branch"
    ELSE
      INC flowSum%
    END IF
  ELSE IF flowPass%=2 THEN
    INC flowSum%,10
  ELSE
    INC flowSum%,100
  ENDIF
  SELECT CASE flowPass%
    CASE 0
      SELECT CASE flowPass%
        CASE 0
          INC flowSum%,1000
        CASE ELSE
          ERROR "Nested SELECT branch"
      END SELECT
    CASE 1 TO 2
      INC flowSum%,2000
    CASE ELSE
      INC flowSum%,4000
  END SELECT
NEXT flowPass%
IF flowSum%<>9211 THEN ERROR "IF or SELECT target reused with a different condition"

flowSum%=0
FOR flowRow%=1 TO 3
  FOR flowCol%=1 TO 2
    INC flowSum%
    FOR flowBlocked%=2 TO 1
      ERROR "Zero-trip FOR"
    NEXT flowBlocked%
  NEXT flowCol%,flowRow%
IF flowSum%<>6 THEN ERROR "Named NEXT list"

flowSum%=0
FOR flowLimit%=0 TO 2
  flowCount%=0
  DO WHILE flowCount%<flowLimit%
    INC flowCount%
    IF flowCount%=1 THEN CONTINUE DO
    INC flowSum%,100
  LOOP
  WHILE flowCount%<3
    INC flowCount%
    INC flowSum%
  WEND
NEXT flowLimit%
IF flowSum%<>106 THEN ERROR "DO or WHILE target"
' Quotes, nested function and array arguments, and omitted routine parameters.
DIM parseGrid%(2,2)
parseGrid%(2,1)=7
parsed$=ParseArgs$(LEFT$("a,(;')z",6), ,ABS(-parseGrid%(MAX(1,2),1)))
IF parsed$<>"a,(;'):0:7" THEN ERROR "Nested or omitted arguments"
IF 1 THEN IF 0 THEN ERROR "Nested THEN branch" ELSE parsed$="THEN,ELSE:;()"
IF parsed$<>"THEN,ELSE:;()" THEN ERROR "Quoted or nested conditional arguments"
OPEN "ARGTEST.TXT" FOR OUTPUT AS #1
PRINT #1, "a,b";"c;d"
CLOSE #1
OPEN "ARGTEST.TXT" FOR INPUT AS #1
LINE INPUT #1, parsed$
CLOSE #1
KILL "ARGTEST.TXT"
IF parsed$<>"a,bc;d" THEN ERROR "Quoted PRINT separators"
PRINT "STEP 2 PASS"
END

inc:
inc% = inc% + 5
RETURN

FUNCTION ScopeProbe(delta%) AS INTEGER
  LOCAL slot%=10+delta%
  LOCAL slotPrivate%=99
  IF ScopeChild()<>10 THEN ERROR "Nested lookup uses global scope"
  ERASE slotPrivate%
  LOCAL slotPrivate%=delta%*2
  ScopeProbe=slot%+slotPrivate%
END FUNCTION

FUNCTION ScopeChild() AS INTEGER
  ScopeChild=slot%
END FUNCTION

FUNCTION TempDepth$(depth%)
  IF depth%=0 THEN TempDepth$="core": EXIT FUNCTION
  TempDepth$=TempWrap$(LEFT$("([",1),TempDepth$(depth%-1)+RIGHT$("!]",1))
END FUNCTION

FUNCTION TempWrap$(prefix$,suffix$)
  TempWrap$=prefix$+suffix$
END FUNCTION

FUNCTION ParseArgs$(text$,gap%,value%)
  ParseArgs$=text$+":"+STR$(gap%)+":"+STR$(value%)
END FUNCTION
