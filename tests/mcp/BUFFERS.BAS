' SORT by value with a stable map back to the original subscripts.
DIM values%(5) = (8, -3, 4, -3, 0, 5)
DIM indices%(5)
SORT values%(), indices%()
IF values%(0) <> -3 OR values%(5) <> 8 THEN ERROR "SORT integer order"
IF indices%(0) <> 1 OR indices%(1) <> 3 OR indices%(5) <> 0 THEN ERROR "SORT stable index"
DIM weights!(4) = (12, 2.5, 8.25, -3.5, 10)
DIM original%(4)
SORT weights!(), original%(), 1, 1, 3
IF weights!(0) <> 12 OR weights!(4) <> 10 THEN ERROR "SORT changed outside window"
IF weights!(1) <> 8.25 OR weights!(2) <> 2.5 OR weights!(3) <> -3.5 THEN ERROR "SORT float window"
IF original%(0) <> 0 OR original%(1) <> 2 OR original%(2) <> 1 OR original%(4) <> 4 THEN ERROR "SORT window map"

DIM names$(5) LENGTH 8
names$(0) = "a"
names$(1) = ""
names$(2) = "Z"
names$(3) = "A"
names$(4) = "aa"
names$(5) = ""
SORT names$(), indices%(), 7
IF names$(0) <> "Z" OR names$(1) <> "aa" OR names$(2) <> "a" OR names$(3) <> "A" THEN ERROR "SORT string flags"
IF names$(4) <> "" OR names$(5) <> "" OR indices%(4) <> 1 OR indices%(5) <> 5 THEN ERROR "SORT empty string stability"
names$(0) = "a" + CHR$(0) + "c"
names$(1) = "a" + CHR$(0) + "b"
SORT names$(),,,0,2
IF RIGHT$(names$(0), 1) <> "b" THEN ERROR "SORT counted binary strings"
ON ERROR SKIP
SORT values%(), values%()
IF MM.ERRNO = 0 OR values%(0) <> -3 THEN ERROR "SORT alias"
ON ERROR CLEAR
ON ERROR SKIP
SORT weights!(), original%(), 0, 3, 3
IF MM.ERRNO = 0 OR weights!(3) <> -3.5 OR original%(1) <> 2 THEN ERROR "SORT rejected range changed arrays"
ON ERROR CLEAR
ON ERROR SKIP
SORT values%(0)
IF MM.ERRNO = 0 THEN ERROR "SORT accepted element reference"
ON ERROR CLEAR
ON ERROR SKIP
SORT values%(), original%()
IF MM.ERRNO = 0 THEN ERROR "SORT accepted different index size"
ON ERROR CLEAR

sort% = 3
longstring% = 9
GOSUB sort
IF sort% <> 4 OR longstring% <> 9 THEN ERROR "SORT or LONGSTRING keyword collision"
DIM lmid%(2, 2)
lmid%(1, 2) = 71
IF lmid%(1, 2) <> 71 THEN ERROR "LMID keyword collision"

DIM buf%(130), other%(130), shortbuf%(2), text64%(200)
IF LLEN(buf%()) <> 0 THEN ERROR "LONGSTRING initial length"
LONGSTRING LOAD buf%(), 1000, "aBc"
LONGSTRING APPEND buf%(), CHR$(0) + CHR$(255)
IF LLEN(buf%()) <> 5 OR LGETBYTE(buf%(), 4) <> 255 THEN ERROR "LONGSTRING load and append"
IF LEN(LGETSTR$(buf%(), 4, 5)) <> 2 THEN ERROR "LONGSTRING slice length"
IF LINSTR(buf%(), CHR$(0) + CHR$(255), 2) <> 4 THEN ERROR "LONGSTRING binary search"
IF LINSTR(buf%(), "a", -1) <> 0 OR LGETSTR$(buf%(), 6, 2) <> "" THEN ERROR "LONGSTRING range"
LONGSTRING COPY other%(), buf%()
LONGSTRING CONCAT other%(), other%()
IF LLEN(other%()) <> 10 OR LINSTR(other%(), "aBc", 2) <> 6 THEN ERROR "LONGSTRING self concat"
LONGSTRING COPY buf%(), buf%()
IF LLEN(buf%()) <> 5 THEN ERROR "LONGSTRING self copy"
LONGSTRING MID other%(), other%(), 6, 3
IF LGETSTR$(other%(), 1, 5) <> "aBc" THEN ERROR "LONGSTRING self slice"
LONGSTRING LEFT other%(), buf%(), 2
LONGSTRING RIGHT buf%(), buf%(), 2
IF LGETSTR$(other%(), 1, 5) <> "aB" OR LGETBYTE(buf%(), 1) <> 255 THEN ERROR "LONGSTRING left and right"
LONGSTRING UCASE other%()
LONGSTRING REPLACE other%(), "z", 2
LONGSTRING LCASE other%()
IF LGETSTR$(other%(), 1, 5) <> "az" THEN ERROR "LONGSTRING case and replace"
LMID(other%(), 2, 0) = "middle"
LMID(other%(), 2, 6) = "x"
LMID(other%(), 3) = "Z"
LONGSTRING TRIM other%(), 1
IF LGETSTR$(other%(), 1, 5) <> "xZ" THEN ERROR "LONGSTRING LMID and trim"
LONGSTRING APPEND other%(), CHR$(255)
LONGSTRING BASE64 ENCODE other%(), text64%()
IF LGETSTR$(text64%(), 1, 5) <> "eFr/" THEN ERROR "LONGSTRING Base64 encoding"
LONGSTRING BASE64 DECODE text64%(), text64%()
IF LCOMPARE(text64%(), other%()) <> 0 THEN ERROR "LONGSTRING Base64 alias"
LONGSTRING LOAD buf%(), 5, "f"
LONGSTRING BASE64 ENCODE buf%(), buf%()
IF LGETSTR$(buf%(), 1, 8) <> "Zg==" THEN ERROR "LONGSTRING Base64 padding"
LONGSTRING BASE64 DECODE buf%(), buf%()
IF LLEN(buf%()) <> 1 OR LGETBYTE(buf%(), 0) <> 102 THEN ERROR "LONGSTRING Base64 padded decode"
LONGSTRING LOAD buf%(), 4, "a!=="
ON ERROR SKIP
LONGSTRING BASE64 DECODE buf%(), other%()
IF MM.ERRNO = 0 OR LLEN(other%()) <> 3 THEN ERROR "LONGSTRING invalid Base64 modified destination"
ON ERROR CLEAR

LONGSTRING SETBYTE shortbuf%(), 7, 255
LONGSTRING RESIZE shortbuf%(), 8
IF LGETBYTE(shortbuf%(), 7) <> 255 THEN ERROR "LONGSTRING last byte base zero"
ON ERROR SKIP
LONGSTRING APPEND shortbuf%(), "a"
IF MM.ERRNO = 0 OR LLEN(shortbuf%()) <> 8 THEN ERROR "LONGSTRING append changed full buffer"
ON ERROR CLEAR
ON ERROR SKIP
LONGSTRING LOAD shortbuf%(), 9, "123456789"
IF MM.ERRNO = 0 OR LLEN(shortbuf%()) <> 8 THEN ERROR "LONGSTRING invalid load changed buffer"
ON ERROR CLEAR
shortbuf%(0) = 32767
ON ERROR SKIP
n% = LLEN(shortbuf%())
IF MM.ERRNO = 0 THEN ERROR "LONGSTRING accepted invalid length header"
ON ERROR CLEAR
LONGSTRING CLEAR shortbuf%()
IF LLEN(shortbuf%()) <> 0 THEN ERROR "LONGSTRING clear corrupt length"

LONGSTRING CLEAR buf%()
DIM diskData%(1280), diskRead%(1280)
FOR i% = 0 TO 255
  LONGSTRING APPEND buf%(), CHR$(i%)
NEXT
FOR i% = 1 TO 19
  LONGSTRING CONCAT diskData%(), buf%()
NEXT
OPEN "LONGDATA.BIN" FOR OUTPUT AS #1
LONGSTRING PRINT #1, diskData%();
LONGSTRING LOAD other%(), 3, "END"
LONGSTRING PRINT #1, other%()
ON ERROR SKIP
n% = LINPUT(other%(), #1, 1)
IF MM.ERRNO = 0 OR LLEN(other%()) <> 3 THEN ERROR "LINPUT from output handle"
ON ERROR CLEAR
CLOSE #1
OPEN "LONGDATA.BIN" FOR INPUT AS #1
n% = LINPUT(diskRead%(), #1, 4864)
IF n% <> 4864 OR LCOMPARE(diskData%(), diskRead%()) <> 0 THEN ERROR "LONGSTRING disk binary round trip"
n% = LINPUT(other%(), #1, 32)
IF n% <> 5 OR LGETSTR$(other%(), 1, 8) <> "END" + CHR$(13) + CHR$(10) THEN ERROR "LINPUT short read or CRLF"
n% = LINPUT(other%(), #1, 16)
IF n% <> 0 OR LLEN(other%()) <> 0 OR NOT EOF(#1) THEN ERROR "LINPUT end of file"
SEEK #1, 256
n% = LINPUT(other%(), #1, 2)
IF n% <> 2 OR LGETBYTE(other%(), 0) <> 255 OR LGETBYTE(other%(), 1) <> 0 THEN ERROR "LINPUT file position"
CLOSE #1
ON ERROR SKIP
n% = LINPUT(other%(), #1, 2)
IF MM.ERRNO = 0 OR LLEN(other%()) <> 2 THEN ERROR "LINPUT closed handle"
ON ERROR CLEAR

CLEAR
OPTION BASE 1
DIM nums%(4) = (7, 2, 1, 9)
DIM positions%(4)
SORT nums%(), positions%(),,2
IF nums%(1) <> 7 OR nums%(2) <> 1 OR nums%(3) <> 2 OR nums%(4) <> 9 THEN ERROR "SORT OPTION BASE 1"
IF positions%(1) <> 1 OR positions%(2) <> 3 OR positions%(4) <> 4 THEN ERROR "SORT OPTION BASE 1 map"
DIM tiny%(3)
LONGSTRING SETBYTE tiny%(), 8, 254
LONGSTRING RESIZE tiny%(), 8
IF LGETBYTE(tiny%(), 8) <> 254 OR LLEN(tiny%()) <> 8 THEN ERROR "LONGSTRING last byte base one"
LONGSTRING REPLACE tiny%(), "a", 1
IF LINSTR(tiny%(), "a") <> 1 OR LGETBYTE(tiny%(), 1) <> 97 THEN ERROR "LONGSTRING positions base one"
ON ERROR SKIP
LONGSTRING SETBYTE tiny%(), 9, 1
IF MM.ERRNO = 0 THEN ERROR "LONGSTRING accepted out-of-bounds byte"
ON ERROR CLEAR

CLEAR
DIM large%(30000), largeMap%(30000)
DIM filler%(30000, 1)
large%(0) = 4
large%(30000) = -4
largeMap%(0) = 88
largeMap%(30000) = 99
ON ERROR SKIP
SORT large%(), largeMap%()
IF MM.ERRNO = 0 THEN ERROR "SORT scratch memory limit"
IF large%(0) <> 4 OR large%(30000) <> -4 THEN ERROR "SORT allocation failure changed data"
IF largeMap%(0) <> 88 OR largeMap%(30000) <> 99 THEN ERROR "SORT allocation failure changed indices"
ON ERROR CLEAR
PRINT "SORT AND LONGSTRING PASS"
END

sort:
INC sort%
RETURN
