#!/bin/bash
# Der Compiler uebersetzt sich im Simulator selbst (Stufe 2), das Ergebnis noch einmal (Stufe 3): beide muessen gleich sein.
export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")/.." || exit 1; D=${1:-disk}; O=${2:-disk2}
rm -rf $D/S; mkdir -p $D/S $O/BIN; cp -r $D/CC $O/; for f in src/*.c src/*.h; do n=$(basename $f); sed 's/\r$//;s/$/\r/' $f > $D/S/${n^^}; done
for p in "CC CIO" "CC1 CIO" "CC2 TYPES CIO" "CC3 TYPES CIO" "CC4 CIO" "CC5 CIO" "CCA CIO"; do set -- $p; tools/sim.exe -t -limit 4000 -root $D -cd S CC $p | grep -v '\.C\r*$'; [ $1 = CC ] && T=BIN || T=CC; cp $D/S/$1.PRG $O/$T/ || exit 1; done
