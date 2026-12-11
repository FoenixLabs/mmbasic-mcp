OPTION EXPLICIT
OPTION DEFAULT NONE

' Definitions are processed before the program executes.
DIM a AS Point
TYPE Point
  x AS INTEGER
  y AS FLOAT
  name AS STRING LENGTH 8
END TYPE
TYPE Box
  origin AS Point
  corners(2) AS Point
  colours(1, 2) AS INTEGER
  colour AS INTEGER
  print AS INTEGER
  as AS INTEGER
END TYPE

DIM b AS Point, bounds AS Box
DIM points(2, 3) AS Point
DIM plain!(4)
DIM type%
type% = 2
GOSUB type
IF type% <> 3 THEN ERROR "TYPE keyword collision"

IF a.x <> 0 OR a.y <> 0 OR a.name <> "" THEN ERROR "TYPE default members"
a.x = 2
a.y = 2.25
a.name = "alpha"
b = a
INC b.x
INC b.name, "b"
IF a.x <> 2 OR b.x <> 3 OR a.name <> "alpha" OR b.name <> "alphab" THEN ERROR "TYPE copy"
bounds.origin = b
points(1, type%) = a
bounds.corners(b.x - 1) = points(1, type%)
bounds.colours(1, 2) = 42
bounds.colour = 3
bounds.print = 4
points(1, 1).name = "array"
points(1, 1).x = 1
DIM boxes(2) AS Box
boxes(1).as = 9
boxes(1).print = 8
IF boxes(1).as + boxes(1).print <> 17 THEN ERROR "TYPE member keyword after subscript"
IF bounds.print + bounds.colour <> 7 THEN ERROR "TYPE member command name"
IF bounds.corners(2).y <> 2.25 OR bounds.colours(1, 2) <> 42 THEN ERROR "TYPE nested arrays"
plain!(a.x) = 2.5
IF plain!(2) <> 2.5 OR points(1, points(1, 1).x).name <> "array" THEN ERROR "TYPE subscript expression"

READ a.x, a.name, bounds.colours(0, 1)
IF a.x <> 4 OR a.name <> "read" OR bounds.colours(0, 1) <> 7 THEN ERROR "TYPE READ"
DIM loops% = 0
FOR a.x = 1 TO 3
  INC loops%, a.x
NEXT a.x
IF loops% <> 6 THEN ERROR "TYPE FOR"
IF PEEK(VAR a.name, 0) <> 4 THEN ERROR "TYPE string PEEK"
IF PEEK(VARADDR a.y) - PEEK(VARADDR a.x) <> 4 THEN ERROR "TYPE numeric alignment"
IF PEEK(VARADDR a.name) - PEEK(VARADDR a.x) <> 8 THEN ERROR "TYPE string layout"
IF PEEK(VARADDR points(1, 0).x) - PEEK(VARADDR points(0, 0).x) <> 20 THEN ERROR "TYPE record stride"

DIM initial AS Point = (7, 8.5, "init")
DIM pair(1) AS Point = (1, 2, "one", 3, 4, "two")
IF initial.x <> 7 OR initial.y <> 8.5 OR initial.name <> "init" THEN ERROR "TYPE DIM initializer"
IF pair(0).name <> "one" OR pair(1).x <> 3 THEN ERROR "TYPE DIM array initializer"
IF LocalValue(6) <> 6 OR LocalValue(3) <> 3 THEN ERROR "TYPE LOCAL"
IF Counter() <> 1 OR Counter() <> 2 THEN ERROR "TYPE STATIC"
ShiftPoint bounds.origin, 10
IF bounds.origin.x <> 13 THEN ERROR "TYPE SUB parameter"
SetNumber a.x
IF a.x <> 9 THEN ERROR "TYPE primitive field parameter"
IF PointValue(bounds.origin) <> 15.25 THEN ERROR "TYPE FUNCTION parameter"
IF PairValue(pair()) <> 4 THEN ERROR "TYPE array parameter"
b = MakePoint(6, 2.25)
IF b.x <> 6 OR b.y <> 2.25 OR b.name <> "result" THEN ERROR "TYPE FUNCTION result"

ON ERROR SKIP
a = bounds
IF MM.ERRNO = 0 OR a.x <> 9 THEN ERROR "TYPE mismatch"
ON ERROR CLEAR
ON ERROR SKIP
a.name = "123456789"
IF MM.ERRNO = 0 OR a.name <> "read" THEN ERROR "TYPE string length"
ON ERROR CLEAR
ON ERROR SKIP
b.x = bounds.missing
IF MM.ERRNO = 0 OR b.x <> 6 THEN ERROR "TYPE missing member"
ON ERROR CLEAR
ON ERROR SKIP
points(3, 1).x = 9
IF MM.ERRNO = 0 THEN ERROR "TYPE record array bounds"
ON ERROR CLEAR
ON ERROR SKIP
bounds.colours(1, 3) = 9
IF MM.ERRNO = 0 THEN ERROR "TYPE member array bounds"
ON ERROR CLEAR
ON ERROR SKIP
DIM old.dotted AS INTEGER
IF MM.ERRNO = 0 THEN ERROR "TYPE dotted declaration"
ON ERROR CLEAR
ON ERROR SKIP
a.x% = 2
IF MM.ERRNO = 0 OR a.x <> 9 THEN ERROR "TYPE member suffix"
ON ERROR CLEAR
ON ERROR SKIP
loops% = PointValue(bounds)
IF MM.ERRNO = 0 OR loops% <> 6 THEN ERROR "TYPE argument mismatch"
ON ERROR CLEAR
ON ERROR SKIP
loops% = PairValue(pair(1))
IF MM.ERRNO = 0 OR loops% <> 6 THEN ERROR "TYPE argument dimensions"
ON ERROR CLEAR
ON ERROR SKIP
bounds = MakePoint(9, 12)
IF MM.ERRNO = 0 OR bounds.origin.x <> 13 THEN ERROR "TYPE result mismatch"
ON ERROR IGNORE
b.x = points(OutOfRange(), 1).x
ON ERROR ABORT
IF MM.ERRNO = 0 OR b.x <> 6 THEN ERROR "TYPE recovery after subscript function"
ON ERROR CLEAR
ON ERROR SKIP
DIM huge(32767, 32767) AS Point
IF MM.ERRNO = 0 THEN ERROR "TYPE allocation bounds"
ON ERROR CLEAR
DIM huge AS Point
ON ERROR SKIP
DIM failed AS Point = (5, 6, "123456789")
IF MM.ERRNO = 0 OR failed.x <> 0 THEN ERROR "TYPE failed initializer changed record"
ON ERROR CLEAR
IF PointValue(bounds.origin) <> 15.25 THEN ERROR "TYPE routine recovery"
ERASE b
DIM b AS Box
IF b.origin.x <> 0 THEN ERROR "TYPE ERASE"

CLEAR
OPTION BASE 1
DIM rows(2) AS Box
rows(1).colours(1, 1) = 7
rows(2).corners(2).x = 16
IF rows(1).colours(1, 1) <> 7 OR rows(2).corners(2).x <> 16 THEN ERROR "TYPE OPTION BASE 1"
ON ERROR SKIP
rows(1).corners(0).x = 9
IF MM.ERRNO = 0 THEN ERROR "TYPE rejected base-zero index"
ON ERROR CLEAR
PRINT "TYPE PASS"
END

type:
INC type%
RETURN
DATA 4, "read", 7

FUNCTION LocalValue(n AS INTEGER) AS INTEGER
  LOCAL value AS Point
  IF value.x <> 0 THEN ERROR "TYPE LOCAL reused memory"
  value.x = n
  LocalValue = value.x
END FUNCTION

FUNCTION Counter() AS INTEGER
  STATIC value AS Point
  INC value.x
  Counter = value.x
END FUNCTION

SUB ShiftPoint(value AS Point, amount AS INTEGER)
  INC value.x, amount
END SUB

SUB SetNumber(number AS INTEGER)
  number = 9
END SUB

FUNCTION PointValue(value AS Point) AS FLOAT
  PointValue = value.x + value.y
END FUNCTION

FUNCTION PairValue(rows() AS Point) AS INTEGER
  PairValue = rows(0).x + rows(1).x
END FUNCTION

FUNCTION MakePoint(px AS INTEGER, py AS FLOAT) AS Point
  MakePoint.x = px
  MakePoint.y = py
  MakePoint.name = "result"
END FUNCTION

FUNCTION OutOfRange() AS INTEGER
  OutOfRange = 9
END FUNCTION
