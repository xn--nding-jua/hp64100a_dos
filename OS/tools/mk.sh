# Baut Kernel, Programme, Testplatte (build/hd.img) und die fertigen Abbilder (images/)
cd "$(dirname "$0")/.."; mkdir -p build images; python tools/mkimg.py kernel || exit 1
P="build/basic.rtl=BIN/BASIC.RTL"
for p in src/demo/*.bas; do n=$(basename $p); sed "s/\r*$/\r/" $p > build/$n; P="$P build/$n=DEMO/$n"; done
python tools/mkrt.py || exit 1
for p in src/bin/*.c; do n=$(basename $p .c); python tools/hpc.py $p build/$n.prg || exit 1; P="$P build/$n.prg=BIN/$n.prg"; done
m="python tools/mkimg.py"
$m hd build/hd.img tests/data/lang.txt tests/data/gross.txt tests/data/autoexec.bat tests/data/hallo.txt $P && $m check build/hd.img || exit 1
sed 's/\r*$/\r/' src/readme.txt > build/readme.txt
$m hd images/dos64-hd.hpi build/readme.txt $P && $m check images/dos64-hd.hpi || exit 1
$m fd images/dos64-floppy.img build/readme.txt $P && $m check images/dos64-floppy.img || exit 1
$m imd images/dos64-floppy.img images/dos64-floppy.imd; $m d88 images/dos64-floppy.img images/dos64-floppy.d88
$m fd8 images/dos64-8zoll.hpi build/readme.txt && $m check images/dos64-8zoll.hpi
# HPDISK.COM (Plattenemulator fuer den 486er). Ohne NASM bleibt die vorhandene Datei.
N=$(command -v nasm || ls -d /c/Programme2/nasm-*/nasm.exe 2>/dev/null | tail -1)
if [ -n "$N" ]; then "$N" -f bin -i hpdisk/ -o hpdisk/HPDISK.COM hpdisk/hpdisk.asm || exit 1; else echo "NASM fehlt: hpdisk/HPDISK.COM nicht neu gebaut"; fi
cp hpdisk/HPDISK.COM images/HPDISK.COM
# HCC, der C-Compiler fuer Windows (C#-Compiler von Windows)
cmd.exe //c "$(cygpath -w "$PWD/../CC/src/build.cmd")" || exit 1
