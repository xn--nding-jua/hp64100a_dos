// Systemaufrufe fuer Programme (Reihenfolge = export in kernel.c)
const NONE = 0xFFFF, SCR = 0xFA18;
const K_UP=0x80, K_DOWN=0x81, K_LEFT=0x82, K_RIGHT=0x83, K_PGUP=0x84, K_PGDN=0x85, K_RUP=0x86, K_RDN=0x87,
      K_INS=0x88, K_DEL=0x89, K_F1=0x8A, K_RECALL=0x92, K_CLRL=0x93, K_SUP=0x94, K_SDOWN=0x95, K_SLEFT=0x96, K_SRIGHT=0x97;
import 0 putc(1);
import 1 puts(1);
import 2 putn(2);
import 3 puthex(2);
import 4 getkey(0);
import 5 kbhit(0);
import 6 cls(0);
import 7 gotoxy(2);
import 8 readline(2);
import 9 fopen(2);
import 10 fgetc(1);
import 11 fputc(2);
import 12 fclose(1);
import 13 fread(3);
import 14 fwrite(3);
import 15 perr(0);
import 16 token(1);
import 17 serget(0);
import 18 serput(1);
import 19 bank(1);
import 20 getticks(0);
import 21 beep(0);
import 22 fdelete(1);
import 23 dread(5);
import 24 dwrite(5);
import 25 sysinfo(1);
import 26 put32(3);
import 27 strcmp(2);
import 28 wait(1);
import 29 ddnext(0);
import 30 dopen(2);
import 31 setredir(1);
import 32 dinval(0);
import 33 serinit(1);
import 34 serstat(0);
import 35 dskind(2);
import 36 fsize(2);
import 37 yes(0);
import 38 dsize(2);
import 39 dnext(0);
import 40 resolve(1);
import 41 fltrack(5);
import 42 syscmd(2);            // (0, "pfad") = MD, (1, "von nach") = COPY; 0 = ok, Fehler ist schon gemeldet
import 43 keydown(1);           // Taste (Tastencode KD_...) gerade gedrueckt?
import 44 hbus(2);              // HP-IB (was, adr): 0 Identify, 1 Serial Poll, 2 Device Clear, 3 Trigger, 4 SRQ-Leitung (1 = aktiv); NONE = keine Antwort
import 45 hsend(4);             // (adr, sekundaer oder NONE, puffer, bytes) mit EOI; 0 = ok
import 46 hrecv(4);             // (adr, sekundaer oder NONE, puffer, Limit in 0,25 s) bis EOI/LF, max. 256; Bytezahl oder NONE
const KD_UP=94, KD_DOWN=126, KD_LEFT=110, KD_RIGHT=111, KD_SPACE=118;
int brk() { return sysinfo(4); }
int err() { return sysinfo(3); }
int fillw(int p, int n, int v) { while (n) { *p = v; p++; n--; } }
