// HWTEST   Hardwaretest fuer den HP 64100A. Nur Punkt 8 (Diskette schreiben) loescht Daten, und zwar nach Rueckfrage.
include "../sys.c"
const INV = 0x90, UND = 0xA0, NORM = 0x80, ROMSUM = 0x2D04, CPUREF = 303;     // Bezug = 100 %: echtes Geraet des Nutzers an 50 Hz (27.12.2026); MAME zeigt 112 %
int z[4096]; int an[16]; int bad, first, cnt, tot, seen[128]; int cpu, bauto;
int key3[] = { "CTLa  w  e  r  t  y  u  i                       ",
  "TABq              7  8  9  0  -  ^  \\  BS       ",
  "1  2  3  4  5  6                    RCLCLRCAPRST",
  "SK1SK2   SK3SK4      SK5SK6SK7   SK8            ",
  "SHF   s  d  f  g  h        o  p           INSDEL",
  "      z  x  c        j        @  [  _  RUPUP PDN",
  "               v  b     k  l  ;  :  ]  RETLF RT ",
  "                  SPCn  m  ,  .  /  SHFRDNDN    " };
int nl() { putc(10); }
int put(int x, int y, int c) { stb(SCR + (y<<5) + (y<<3), x, c); }
int text(int x, int y, int s) { int i, c; for (i = 0; c = ldb(s,i); i++) put(x+i, y, c); }
int res(int e) { puts(e ? "   *** ERROR ***\n" : "   OK\n"); if (e) tot++; return e; }
int head(int s) { putc(10); puts(s); nl(); }
int stop() { if (brk()) { puts("\nStopped\n"); return 1; } return 0; }

// ---- RAM
int fault(int a, int x) { if (cnt == 0) first = a; if (cnt != NONE) cnt++; bad = bad | x; }
int fill(int a, int n, int v, int d) { while (n) { *a = v; a++; v = v + d; n--; } }
int chk(int a, int n, int v, int d) { while (n) { if (*a != v) fault(a, *a ^ v); a++; v = v + d; n--; } }
int chips() {                                        // Zuordnung laut HP-Servicehandbuch, Tabelle 4-3
    int i; puts("   Bad data bits "); puthex(bad,4); puts(", "); putn(cnt,0); puts(" faults, first at "); puthex(first,4); puts("\n   Suspect RAM chips:");
    for (i = 0; i < 16; i++) if (bad & (0x8000 >> i)) { puts(" U"); putn(i < 8 ? 45-i : 38-i, 0); } nl();
}
int ramres(int s) { int e; puts(s); e = cnt != 0; res(e); if (e) chips(); bad = 0; cnt = 0; return e; }
int quiet(int a, int e) {                            // ohne Datenverlust: Wort umkehren, pruefen, zuruecklegen
    int s, x;
    while (a != e) { asm { DIR } s = *a; *a = ~s; x = *a ^ ~s; *a = s; x = x | (*a ^ s); asm { EIR } if (x) fault(a,x); a++; }
}
int ram() {
    int p, v, d, b, lo, e; head("RAM test, about 40 seconds"); bad = 0; cnt = 0; e = 0; lo = *0x800D;
    for (b = 0; b < 2; b++) { bank(b); *0x4000 = 0x1111 << b; *0x7FFF = 0x2222 << b; }
    bank(0); if (*0x4000 != 0x1111 || *0x7FFF != 0x2222) { puts("   Bank switching does not work or one 16 K bank is missing\n"); e = 1; }
    for (b = 0; b < 2; b++) {
        for (p = 0; p < 5; p++) {
            v = p == 0 ? 0x4000 : p == 1 ? 0xBFFF : p == 2 ? 0x5555 : p == 3 ? 0xAAAA : 0; d = p == 0 ? 1 : p == 1 ? NONE : 0;
            bank(b); fill(0x4000,0x4000,v,d); chk(0x4000,0x4000,v,d); if (stop()) { bank(0); return 1; }
        }
        e = e + ramres(b ? "   4000-7FFF bank 1" : "   4000-7FFF bank 0");
    }
    bank(0);
    for (p = 0; p < 4; p++) { v = p == 0 ? lo : p == 1 ? ~lo : p == 2 ? 0x5555 : 0xAAAA; d = p == 0 ? 1 : p == 1 ? NONE : 0; fill(lo,0xB800-lo,v,d); chk(lo,0xB800-lo,v,d); }
    putc(' '); puts("  "); puthex(lo,4); e = e + ramres("-B7FF program area");
    quiet(0xB800,0xFA18); quiet(0xFE00,0xFF60); quiet(0xFFF0,0); e = e + ramres("   B800-FFFF system area");
    quiet(0xFA18,0xFE00); e = e + ramres("   FA18-FDFF screen memory");
    puts("   (8010-"); puthex(lo-1,4); puts(" holds this program and is not tested)\n"); return e;
}
// ---- ROM, CPU, Uhr
int rom() {
    int a, s, t, n, e; head("ROM, CPU and clock"); s = 0; for (a = 0x20; a < 0x4000; a++) s = s + *a;          // 0-1F sind Register der CPU
    puts("   ROM checksum "); puthex(s,4); if (s == ROMSUM) puts(" = known HP boot ROM   OK\n"); else puts(" (not the known ROM version - or a defective ROM)\n");
    t = getticks(); while (getticks() == t && ++n) ; n = 0; t = getticks(); while (getticks() - t < 50) n++;
    if (n == 0) { puts("   Clock interrupt"); res(1); return 1; }
    n = (n + CPUREF / 2) / CPUREF; puts("   CPU speed "); putn(n,0); puts(" %"); e = n < 60 || n > 130; return res(e);
}
// ---- Tastatur
int keyb() {
    int k, r, i, a, n, l8, q; cls(); text(0,0,"KEYBOARD - press every key once.  Pressed = inverse, tested = underlined"); text(0,1,"Press SK8 twice to end. RESET is a normal key here.");
    fillw(seen,128,0); n = 0; q = 0; l8 = 0;
    for (k = 0; k < 128; k++) for (i = 0; i < 3; i++) put((k&15)*5+1+i, (k>>4)*2+4, ldb(key3[k>>4],(k&15)*3+i));
    while (q < 2) {
        while (kbhit()) getkey();
        for (k = 0; k < 128; k++) {
            r = key3[k>>4]; i = ldb(r,(k&15)*3) != ' '; a = keydown(k) ? INV : seen[k] ? UND : NORM; if (a == INV && !seen[k]) { seen[k] = 1; if (i) n++; else { text(0,22,"Unknown key code "); put(17,22,'0'+k/100); put(18,22,'0'+k/10%10); put(19,22,'0'+k%10); } }
            if (i) { put((k&15)*5, (k>>4)*2+4, a); put((k&15)*5+4, (k>>4)*2+4, NORM); }
        }
        put(0,21,'0'+n/10); put(1,21,'0'+n%10); text(3,21,"of 76 keys tested"); if (n >= 76) text(24,21,"ALL KEYS OK"); gotoxy(0,23);
        k = keydown(59) != 0; if (k && !l8) q++; l8 = k;
    }
    cls(); putn(n,0); puts(" of 76 keys tested"); if (n < 76) { puts(", missing:"); for (k = 0; k < 128; k++) if (ldb(key3[k>>4],(k&15)*3) != ' ' && !seen[k]) { putc(' '); for (i = 0; i < 3; i++) if (ldb(key3[k>>4],(k&15)*3+i) != ' ') putc(ldb(key3[k>>4],(k&15)*3+i)); } } nl();
    while (kbhit()) getkey();
}
// ---- Bildschirm
int screen() {
    int i, y, x; cls(); text(0,0,"SCREEN 1 of 4: characters and attributes. Any key continues.");
    for (i = 0; i < 128; i++) put((i&31)*2+4, (i>>5)*2+2, i);
    for (i = 0; i < 8; i++) { y = 11 + i; put(4,y, 0x80 | (i&1 ? 0x10 : 0) | (i&2 ? 0x20 : 0) | (i&4 ? 2 : 0)); text(5,y, "The quick brown fox jumps over the lazy dog 0123456789"); put(60,y,NORM); text(62,y,i&1 ? "inverse" : "normal"); text(70,y,i&2 ? "+line" : ""); text(75,y,i&4 ? "blink" : ""); }
    gotoxy(0,23); getkey(); cls();
    for (y = 0; y < 25; y++) for (x = 0; x < 80; x++) put(x,y, y == 0 || y == 24 ? '#' : x == 0 || x == 79 ? '#' : (x + y) & 7 ? ' ' : '+');
    text(12,12," SCREEN 2 of 4: frame must be complete and straight. "); gotoxy(40,14); getkey(); cls();
    for (y = 0; y < 25; y++) for (x = 0; x < 80; x++) put(x,y,'H'); text(12,12," SCREEN 3 of 4: sharpness at the corners. "); gotoxy(40,14); getkey(); cls();
    put(0,0,INV); text(12,12," SCREEN 4 of 4: all bright, look for flicker. "); gotoxy(40,14); getkey(); put(0,0,NORM); cls();
}
// ---- RS-232: Bit 11 des PHI-Adressregisters schliesst die eingebauten Relais (Senden auf Empfang, RTS auf CTS, DTR auf DSR)
int serial() {
    int i, c, t, e, n; head("RS-232 with the built-in loop-back relays (nothing is sent to the outside)");
    out(7,2,0x0800); wait(5); serinit(0x4E); wait(2); while (serget() != NONE) ; e = 0; n = 0; t = getticks();
    c = serstat(); puts("   Handshake lines DSR"); e = (c & 0x80) == 0; res(e);
    for (i = 0; i < 128; i++) {
        if (serput(i)) { puts("   Transmitter does not become ready (CTS)"); res(1); e = 1; break; }
        t = getticks(); while ((c = serget()) == NONE) if (getticks() - t > 25) break;
        if (c == NONE) { puts("   Character lost"); res(1); e = 1; break; }
        if ((c & 127) != i) { e = 1; n++; }
    }
    out(7,2,0); wait(5); serinit(0x4E); if (i == 128) { puts("   128 characters sent and compared"); if (res(n)) { putn(n,8); puts(" wrong characters\n"); } } return e;
}
// ---- HP-IB und Platten (nur lesen)
int phw(int r, int v) { out(7,2,r<<8); out(7,1,v); }
int phr(int r) { out(7,2,r<<8); return in(7,1); }
int hpib() {
    int i, e, k; head("HP-IB"); e = 0; for (i = 0; i < 256; i++) { phw(6,i); if ((phr(6) & 255) != i) e = 1; } phw(6,0); puts("   PHI chip registers"); res(e);
    k = in(7,2); puts("   Rear switches "); puthex(k & 255,2); puts(", start from "); k = (k >> 3) & 3; puts(k == 0 ? "HP-IB\n" : k == 3 ? "self test\n" : "internal drive\n");
    for (i = 0; i < 8; i++) { k = hbus(0,i); if (k != NONE) { puts("   Address "); putn(i,0); puts(": ID "); puthex(k,4); nl(); } if (stop()) return 1; } return e;
}
int kbs(int kb, int t) { puts("   "); putn(kb,0); puts(" KB in "); putn(t / 50,0); putc('.'); putn(t % 50 / 5,0); puts(" s = "); putn(t ? kb * 50 / t : 0,0); puts(" KB/s"); }
int disk() {
    int d, i, n, e, t, r; head("Disk read test (reads only)"); e = 0; r = getticks() | 1;
    for (d = 2; d < dskind(0,3); d++) {
        puts("Drive "); putc('A'+d); puts(":\n"); n = 0; t = getticks();
        for (i = 0; i < 64; i++) { if (dread(d,0,i<<4,16,z)) n++; if (n > 5 || stop()) break; }
        kbs(512, getticks() - t); res(n); e = e + n; if (brk() || n > 5) return 1;
        n = 0; t = getticks(); for (i = 0; i < 50; i++) { r = (r >> 1) ^ (r & 1 ? 0xB400 : 0); if (dread(d,0,r % (dskind(d,0) == 3 ? 2200 : 60000),1,z)) n++; }
        t = getticks() - t; puts("   50 random reads, average "); putn(t * 20 / 50,0); puts(" ms"); res(n); e = e + n;
    }
    if (d == 2) puts("   no disk on the HP-IB\n"); return e;
}
// ---- Interne Diskettenlaufwerke
int ask() { int k; puts("Drive A or B? "); k = getkey() & 0xDF; if (k != 'A' && k != 'B') { nl(); return NONE; } putc(k); nl(); return k - 'A'; }
int rpm(int d) {                                     // derselbe Sektor kommt genau einmal je Umdrehung vorbei
    int i, t; dread(d,0,0,1,z); t = getticks(); for (i = 0; i < 20; i++) if (dread(d,0,0,1,z)) return 1; t = getticks() - t;
    puts("   Speed "); putn(60000 / t,0); putc('.'); putn(60000 % t * 10 / t,0); puts(" rpm (300 expected)"); return res(t < 190 || t > 211);
}
int track(int t) { putc(13); puts("   Track "); putn(t,2); putc(' '); }
int rdall(int d, int pat) {                          // alle Spuren lesen; pat != NONE: Inhalt vergleichen
    int t, i, k, e; e = 0;
    for (t = 0; t < 35; t++) {
        track(t);
        for (k = 0; k < 2; k++) {
            i = dread(d,0,(t<<4) + (k<<3),8,z); if (!i && pat != NONE) { for (i = 0; i < 2048; i++) if (z[i] != pat + i + t) break; i = i < 2048; }
            if (i) { e++; puts(", side "); putn(k,0); puts(": bad\n"); track(t); }
        }
        if (stop()) return 1; if (e > 9) { puts("\n   Too many errors, giving up"); break; }
    }
    putc(13); puts("   35 tracks, "); putn(e,0); puts(" bad track sides"); return res(e);
}
int fread_() {
    int d, k; head("Floppy read test (reads only)"); d = ask(); if (d == NONE) return; dinval();
    if (dread(d,0,0,1,z)) { puts("   First sector: "); perr(); puts("   No disk, door open, not formatted, or a PC disk (512 byte sectors).\n"); tot++; return; }
    if (rpm(d)) return; k = getticks(); if (rdall(d,NONE)) return; kbs(280, getticks() - k); nl();
}
int fwrit() {
    int d, t, k, p; head("Floppy write test - ERASES THE DISK (it must be formatted)"); d = ask(); if (d == NONE) return;
    if (d == sysinfo(7)) { puts("This is the drive the system was started from\n"); return; }
    dinval(); if (dread(d,0,0,1,z)) { puts("   First sector: "); perr(); puts("   Use FORMAT first.\n"); return; }
    puts("ALL DATA ON DRIVE "); putc('A'+d); puts(": WILL BE LOST. Type YES to continue: "); readline(an,8); if (an[0] != 0x5945 || an[1] != 0x5300) { puts("Cancelled\n"); return; }
    for (p = 0x5A5A; p; p = p == 0x5A5A ? 0xE00F : 0) {
        puts("   Pattern "); puthex(p,4); puts(", writing\n");
        for (t = 0; t < 35; t++) { track(t); for (k = 0; k < 2048; k++) z[k] = p + k + t; for (k = 0; k < 2; k++) if (dwrite(d,0,(t<<4) + (k<<3),8,z)) { puts(": "); perr(); tot++; dinval(); return; } if (stop()) { dinval(); return; } }
        if (rdall(d,p)) break;
    }
    dinval(); puts("Use FORMAT before storing files on this disk again.\n");
}
int all() { tot = 0; rom(); if (brk()) return; ram(); if (brk()) return; serial(); if (brk()) return; hpib(); if (brk()) return; disk(); if (brk()) return;
    nl(); if (tot) { puts("RESULT: "); putn(tot,0); puts(" test(s) failed\n"); } else puts("RESULT: all automatic tests passed\n"); }
int menu() {
    puts("\nHWTEST - hardware test for the HP 64100A\n\n  0  all automatic tests (1 2 5 6 9)     5  RS-232 loop-back\n  1  RAM                                  6  HP-IB\n  2  ROM, CPU, clock                      7  floppy read test\n");
    puts("  3  keyboard                             8  floppy write test (erases the disk)\n  4  screen                               9  disk read test\n  B  beeper                               Q  quit\n");
}
int main() {
    int k; menu();
    while (1) {
        puts("Test? "); k = getkey(); if (k == 3) return; if (k > 32 && k < 127) putc(k); nl();
        switch (k) {
          case '0': all(); break; case '1': ram(); break; case '2': rom(); break; case '3': keyb(); break; case '4': screen(); break;
          case '5': serial(); break; case '6': hpib(); break; case '7': fread_(); break; case '8': fwrit(); break; case '9': disk(); break;
          case 'b': beep(); wait(20); beep(); break; case 'B': beep(); wait(20); beep(); break; case 'q': return; case 'Q': return;
          default: menu();
        }
    }
}
