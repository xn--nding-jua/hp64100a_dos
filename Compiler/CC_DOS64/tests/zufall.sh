#!/bin/bash
# Zufallstests im Simulator, 6 gleichzeitig: zufall.sh ERSTER LETZTER int|float   (DISK=Verzeichnis, sonst disk)
export MSYS_NO_PATHCONV=1; H=$(cd "$(dirname "$0")/.." && pwd); D=$H/${DISK:-disk}; exec 2>&1
if [ "$4" ]; then                                   # ein Arbeiter: jeder sechste Startwert in eigenem Verzeichnis
    W=W$3$4; mkdir -p $D/$W; cd $D || exit; ok=0
    for i in $(seq $(($1 + $4)) 6 $2); do python ../tests/zufall.py $W/Z.C $i $3; rm -f $W/Z.PRG; a=$($H/tools/sim.exe -cd $W CC Z.C 2>&1 | tail -1); r=$($H/tools/sim.exe -limit 1000 -cd $W Z 2>&1 | tail -4); case "$r" in *" 0 errors"*) ok=$((ok+1));; *) echo "seed $i: $a | $r";; esac; done
    rm -rf $D/$W; echo "$ok ok"; exit
fi
for j in 0 1 2 3 4 5; do bash "$0" $1 $2 $3 $j & done; wait
