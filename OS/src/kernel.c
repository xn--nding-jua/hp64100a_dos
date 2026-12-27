// DOS/64 - Kernel fuer HP 64100A
include "keymap.c"
const VERSION = 1;
include "io.c"
include "hpib.c"
include "floppy.c"
include "fs.c"
include "shell.c"

export putc, puts, putn, puthex, getkey, kbhit, cls, gotoxy, readline, fopen, fgetc, fputc, fclose, fread,
       fwrite, perr, token, serget, serput, bank, getticks, beep, fdelete, dread, dwrite, sysinfo, put32, strcmp,
       wait, ddnext, dopen, setredir, dinval, serinit, serstat, dskind, fsize, yes, dsize, dnext, resolve, fltrack,
       syscmd, keydown, hbus, hsend, hrecv;

int kernel() {
    if (*(0x42+100) != 100 || *0xD2 != 0x8000 || *0xEC != 0x2020 || *0xDB != 0xFF) {
        int i; for (i = 0; i < 40; i++) *(SCR+i) = 0x3F3F;     // unbekanntes ROM: anhalten
        while (1) out(2,0,0);
    }
    irqinit(); cls(); serinit(0x4E);
    puts("DOS/64  Version 1.0 for HP 64100A\n");
    hpinit(); drvinit(); shell();
}
