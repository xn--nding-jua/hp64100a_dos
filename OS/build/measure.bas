REM Log values of an HP-IB instrument to a file
INPUT "Instrument address (0-29)";A
INPUT "Number of values";N
INPUT "Seconds between values";S
INPUT "Decimal places";D
INPUT "File name";F$
TIMEOUT 5
ON ERROR RESUME NEXT
OPEN F$ FOR OUTPUT AS #1
IF ERR THEN PRINT "Cannot open file": END
FOR I=1 TO N
  ENTER A;R$
  E=ERR
  IF E THEN
    PRINT I;"no answer"
    PRINT #1,STR$(I)+";"
  ELSE
    V=SCALE(R$,D): E=ERR
    IF E THEN PRINT "Too large, use fewer decimal places": GOTO 900
    PRINT I;DEC$(V,D)
    PRINT #1,STR$(I)+";"+DEC$(V,D)
  END IF
  SLEEP S*50
NEXT
900 CLOSE: PRINT "Saved to ";F$
