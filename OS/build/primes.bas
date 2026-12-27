10 REM Prime numbers, sieve of Eratosthenes
20 DIM S(2000)
30 INPUT "Primes up to (max 2000)";N
40 IF N<2 OR N>2000 THEN 30
50 FOR I=2 TO SQR(N)
60   IF S(I)=0 THEN
70     FOR J=I*I TO N STEP I: S(J)=1: NEXT J
80   END IF
90 NEXT I
100 FOR I=2 TO N
110   IF S(I)=0 THEN PRINT I;: C=C+1
120 NEXT I
130 PRINT: PRINT C;"primes found"
