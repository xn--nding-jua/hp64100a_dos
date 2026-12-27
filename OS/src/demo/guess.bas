REM Number guessing game
RANDOMIZE
100 Z=RND(100)+1: T=0
PRINT "I think of a number from 1 to 100."
200 INPUT "Your guess";G: T=T+1
IF G<Z THEN PRINT "Too small": GOTO 200
IF G>Z THEN PRINT "Too big": GOTO 200
BEEP: PRINT "Correct after";T;"guesses!"
INPUT "Again (Y/N)";A$
IF UCASE$(LEFT$(A$,1))="Y" THEN 100
