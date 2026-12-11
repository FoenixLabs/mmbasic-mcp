' Leave an interior hole spanning two allocation-bitmap words.
DIM upper$(13) LENGTH 255
DIM gap$(15) LENGTH 255
DIM lower$(15) LENGTH 255
gapAddress%=PEEK(VARADDR gap$(0))
upper$(0)="upper"
lower$(15)="lower"

ERASE gap$
DIM highPart$(7) LENGTH 255
IF PEEK(VARADDR highPart$(0))<>gapAddress%+8*256 THEN ERROR "Heap failed to reuse upper half of hole"
DIM lowPart$(7) LENGTH 255
IF PEEK(VARADDR lowPart$(0))<>gapAddress% THEN ERROR "Heap failed to reuse lower half of hole"
IF highPart$(0)<>"" OR lowPart$(7)<>"" THEN ERROR "Heap allocation was not zeroed"
highPart$(0)="new high"
lowPart$(7)="new low"

ON ERROR SKIP
DIM tooLarge$(2047) LENGTH 255
IF INSTR(MM.ERRMSG$,"Not enough memory")=0 THEN ERROR "Heap accepted oversized allocation"
ON ERROR CLEAR
IF upper$(0)<>"upper" OR lower$(15)<>"lower" THEN ERROR "Heap damaged neighboring arrays"
IF highPart$(0)<>"new high" OR lowPart$(7)<>"new low" THEN ERROR "Failed allocation damaged live arrays"
PRINT "HEAP PASS"
