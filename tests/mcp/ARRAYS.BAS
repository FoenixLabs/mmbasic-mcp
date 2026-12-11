OPTION BASE 0
TYPE Cell
  label AS STRING LENGTH 5
  value AS INTEGER
END TYPE

DIM item%(0) = (42)
DIM real!(0, 1, 0) = (1.5, 2.5)
DIM word$(0) LENGTH 4 = ("one")
DIM record(0) AS Cell
record(0).value = 11
record(0).label = "start"
IF item%(0) <> 42 OR real!(0, 1, 0) <> 2.5 OR word$(0) <> "one" THEN ERROR "single-element dimensions"
IF BOUND(item%()) <> 0 OR BOUND(real!(), 2) <> 1 OR BOUND(real!(), 3) <> 0 THEN ERROR "BOUND zero dimensions"
IF BOUND(word$(), 0) <> 0 OR BOUND(record()) <> 0 THEN ERROR "BOUND zero base and record"
ON ERROR SKIP
x% = BOUND(item%(), 2)
IF MM.ERRNO = 0 THEN ERROR "BOUND accepted a missing dimension"
ON ERROR CLEAR
ON ERROR SKIP
item%(1) = 300
IF MM.ERRNO = 0 OR item%(0) <> 42 THEN ERROR "singleton accepted out-of-bounds index"
ON ERROR CLEAR
ON ERROR SKIP
DIM invalid%(-1)
IF MM.ERRNO = 0 THEN ERROR "DIM accepted a negative bound"
ON ERROR CLEAR
ON ERROR SKIP
DIM tooBig%(32767, 32767, 32767)
IF MM.ERRNO = 0 THEN ERROR "array allocation size wrapped"
ON ERROR CLEAR
DIM tooBig%(0)
DIM map%(0)
SORT item%(), map%()
IF item%(0) <> 42 OR map%(0) <> 0 THEN ERROR "SORT of singleton"
LONGSTRING CLEAR map%()
IF LLEN(map%()) <> 0 THEN ERROR "singleton long string length header"
ON ERROR SKIP
LONGSTRING SETBYTE map%(), 0, 77
IF MM.ERRNO = 0 THEN ERROR "singleton long string had payload"
ON ERROR CLEAR

DIM matrix%(1, 0, 1) = (3, 7, 11, 17)
DIM vector%(3)
vector%( ) = matrix%( )
matrix%(0, 0, 1) = 99
IF vector%(0) <> 3 OR vector%(2) <> 11 OR vector%(3) <> 17 THEN ERROR "whole array storage order"
LET vector%() = vector%()
DIM words$(0, 0) LENGTH 4
word$(0) = "A" + CHR$(0) + "B"
words$() = word$()
IF LEN(words$(0, 0)) <> 3 OR RIGHT$(words$(0, 0), 1) <> "B" THEN ERROR "whole string array binary copy"
DIM cloned(0, 0) AS Cell
cloned() = record()
IF cloned(0, 0).value <> 11 OR cloned(0, 0).label <> "start" THEN ERROR "whole record array"
DIM unequal$(0) LENGTH 5 = ("stay")
ON ERROR SKIP
unequal$() = word$()
IF MM.ERRNO = 0 OR unequal$(0) <> "stay" THEN ERROR "assignment accepted different string lengths"
ON ERROR CLEAR
ON ERROR SKIP
item%() = vector%()
IF MM.ERRNO = 0 OR item%(0) <> 42 THEN ERROR "assignment accepted different element counts"
ON ERROR CLEAR
DIM singleFloat!(0)
ON ERROR SKIP
item%() = singleFloat!()
IF MM.ERRNO = 0 OR item%(0) <> 42 THEN ERROR "assignment accepted different element types"
ON ERROR CLEAR
ON ERROR SKIP
item%() = vector%() + 1
IF MM.ERRNO = 0 OR item%(0) <> 42 THEN ERROR "assignment accepted a trailing expression"
ON ERROR CLEAR

MoveOne item%(), map%()
IF map%(0) <> 42 OR item%(0) <> 43 THEN ERROR "whole array alias or parameter"
IF StaticOne() <> 1 OR StaticOne() <> 2 THEN ERROR "STATIC singleton"
TryResizeAlias item%()
IF BOUND(item%()) <> 0 THEN ERROR "borrowed array changed rank"
UseElement item%(0)
IF BOUND(item%()) <> 0 OR item%(0) <> 44 THEN ERROR "aliased element storage"

REDIM PRESERVE item%(BOUND(item%()) + 2), word$(1)
IF BOUND(item%()) <> 2 OR item%(0) <> 44 OR item%(2) <> 0 THEN ERROR "REDIM growth"
IF LEN(word$(0)) <> 3 OR word$(1) <> "" THEN ERROR "REDIM string growth"
ON ERROR SKIP
word$(1) = "12345"
IF MM.ERRNO = 0 OR word$(1) <> "" THEN ERROR "REDIM changed LENGTH"
ON ERROR CLEAR
item%(2) = 300
REDIM PRESERVE item%(0)
REDIM PRESERVE item%(1)
IF item%(0) <> 44 OR item%(1) <> 0 THEN ERROR "REDIM retained truncated elements"
REDIM PRESERVE matrix%(1, 0, 2)
IF matrix%(0, 0, 1) <> 99 OR matrix%(1, 0, 2) <> 0 THEN ERROR "REDIM final dimension"
ON ERROR SKIP
REDIM PRESERVE item%(2), matrix%(0, 0, 2)
IF MM.ERRNO = 0 OR BOUND(item%()) <> 1 OR BOUND(matrix%()) <> 1 THEN ERROR "REDIM invalid batch changed arrays"
ON ERROR CLEAR
ON ERROR SKIP
REDIM PRESERVE matrix%(1, 2)
IF MM.ERRNO = 0 OR BOUND(matrix%(), 3) <> 2 THEN ERROR "REDIM PRESERVE accepted changed rank"
ON ERROR CLEAR
REDIM matrix%(0, 0)
IF matrix%(0, 0) <> 0 OR BOUND(matrix%(), 2) <> 0 THEN ERROR "REDIM fresh shape"
REDIM PRESERVE record(1)
IF record(0).value <> 11 OR record(1).label <> "" THEN ERROR "REDIM record array"
REDIM PRESERVE record(0)
IF record(0).label <> "start" THEN ERROR "REDIM singleton record"
DIM guarded%(0)
ON ERROR IGNORE
guarded%(0) = GrowFromCaller()
ON ERROR ABORT
IF MM.ERRNO = 0 OR BOUND(guarded%()) <> 0 OR guarded%(0) <> 5 THEN ERROR "REDIM changed storage while caller used it"
ON ERROR CLEAR
FOR guarded%(0) = 1 TO 1
  ON ERROR SKIP
  REDIM guarded%(1)
  IF MM.ERRNO = 0 THEN ERROR "REDIM released FOR storage"
  ON ERROR CLEAR
NEXT guarded%(0)
DIM calls%
REDIM PRESERVE item%(NewBound(BOUND(item%())))
IF calls% <> 1 OR BOUND(item%()) <> 2 OR item%(0) <> 44 THEN ERROR "REDIM evaluated bound more than once"
redim% = 1
GOSUB redim
IF redim% <> 2 THEN ERROR "REDIM keyword collision"

CLEAR
OPTION BASE 1
DIM second!(1) = (8.25)
DIM box%(1, 1) = (5)
DIM result%(1)
result%() = box%()
IF BOUND(second!()) <> 1 OR BOUND(second!(), 0) <> 1 OR result%(1) <> 5 THEN ERROR "base one singleton"
REDIM PRESERVE result%(3)
IF result%(1) <> 5 OR result%(3) <> 0 THEN ERROR "base one REDIM growth"
REDIM PRESERVE result%(1)
IF result%(1) <> 5 OR BOUND(result%()) <> 1 THEN ERROR "base one REDIM shrink"
ON ERROR SKIP
REDIM result%(0)
IF MM.ERRNO = 0 OR result%(1) <> 5 THEN ERROR "base one REDIM accepted zero"
ON ERROR CLEAR

CLEAR
DIM keep%(0), big%(29999), reserved%(29999)
DIM heapPad%(29999, 1)
keep%(0) = 41
big%(0) = 22
big%(29999) = 33
reserved%(0) = 99
FOR retry% = 1 TO 24
  ON ERROR SKIP
  REDIM PRESERVE keep%(1023), big%(32767)
  IF MM.ERRNO = 0 THEN ERROR "REDIM should have run out of memory"
  ON ERROR CLEAR
  IF keep%(0) <> 41 OR BOUND(keep%()) <> 0 THEN ERROR "out of memory changed first array"
  IF big%(0) <> 22 OR big%(29999) <> 33 OR BOUND(big%()) <> 29999 THEN ERROR "out of memory changed second array"
NEXT
REDIM PRESERVE keep%(1023)
IF keep%(0) <> 41 OR keep%(1023) <> 0 OR reserved%(0) <> 99 THEN ERROR "REDIM rollback leaked storage"
PRINT "ARRAYS PASS"
END

redim:
INC redim%
RETURN

SUB MoveOne(src%(), dest%())
  dest%() = src%()
  INC src%(0)
END SUB

FUNCTION StaticOne() AS INTEGER
  STATIC one%(0)
  LOCAL scratch%(0)
  IF scratch%(0) <> 0 THEN ERROR "LOCAL singleton reused data"
  REDIM PRESERVE scratch%(1)
  scratch%(1) = 1
  INC one%(0), scratch%(1)
  StaticOne = one%(0)
END FUNCTION

SUB TryResizeAlias(borrowed%())
  ON ERROR SKIP
  REDIM PRESERVE borrowed%(2)
  IF MM.ERRNO = 0 THEN ERROR "REDIM accepted borrowed array"
  ON ERROR CLEAR
END SUB

SUB UseElement(element%)
  ON ERROR SKIP
  REDIM PRESERVE item%(2)
  IF MM.ERRNO = 0 THEN ERROR "REDIM freed referenced element"
  ON ERROR CLEAR
  INC element%
END SUB

FUNCTION GrowFromCaller() AS INTEGER
  REDIM PRESERVE guarded%(2)
  GrowFromCaller = 5
END FUNCTION

FUNCTION NewBound(existing AS INTEGER) AS INTEGER
  INC calls%
  NewBound = existing + 1
END FUNCTION
