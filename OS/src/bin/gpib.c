// GPIB   einfacher HP-IB-Betrachter: Bus absuchen, Geraete lesen, abfragen, steuern
// Der HP 64100A ist dabei selbst Controller. Platten werden nie beschrieben oder angesprochen, nur erkannt.
include "../sys.c"
int ln[42]; int buf[130]; int typ[32]; int hex, lp, eol = 1;      // typ: 0 unbekannt, sonst Kennung (FFFF: antwortet auf Serial Poll)
int up(int c) { if (c >= 'a' && c <= 'z') return c - 32; return c; }
int skip() { while (ldb(ln,lp) == ' ') lp++; return ldb(ln,lp); }
int addr() {                                         // Adresse 0..30 aus der Zeile, NONE = Fehler
    int c, n; c = skip(); if (c < '0' || c > '9') { puts("Address 0 to 29 expected\n"); return NONE; }
    n = 0; while ((c = ldb(ln,lp)) >= '0' && c <= '9') { n = n*10 + c - '0'; lp++; if (n > 99) n = 99; }
    if (n > 29) { puts("Address 0 to 29 expected\n"); return NONE; }
    if (skip() == ',') lp++; return n;
}
int disk(int a) {                                    // Laufwerke des Systems und alles mit HP-Kennung sind tabu
    int i, d; d = typ[a] && typ[a] != NONE;
    for (i = 2; i < dskind(0,3); i++) if (dskind(i,1) == a) d = 1;
    if (!d && a < 8) { i = hbus(0,a); if (i != NONE) { typ[a] = i; d = 1; } }
    if (d) { puts("Address "); putn(a,0); puts(" is a disk drive - not touched\n"); } return d;
}
int ident(int id) {
    if (id >> 8 == 2) puts("CS/80 disk or tape (HP 79xx, 9122, 9133 ...)"); else if (id == 0x0081) puts("HP 9895A floppy (AMIGO)");
    else if (id >> 8 == 1 || id >> 8 == 0) puts("AMIGO disk (HP 9121, 82901 ...)"); else puts("HP device");
}
int stat(int s) { int i; puts("status "); puthex(s,2); puts(" = "); for (i = 0; i < 8; i++) putc(s & (0x80 >> i) ? '1' : '0'); if (s & 64) puts("  SRQ, requests service"); putc(10); }
int scan() {
    int a, r, n; n = 0; puts("Scanning, takes up to 20 seconds. CTRL-C stops.\n");
    for (a = 0; a < 30; a++) {
        putc(13); puts("Address "); putn(a,0); puts(" ..."); if (brk()) break;
        typ[a] = 0; r = a < 8 ? hbus(0,a) : NONE;
        if (r != NONE) { typ[a] = r; putc(13); puts("Address "); putn(a,2); puts(": ID "); puthex(r,4); puts("   "); ident(r); putc(10); n++; continue; }
        r = hbus(1,a); if (r != NONE) { typ[a] = NONE; putc(13); puts("Address "); putn(a,2); puts(": instrument, "); stat(r); n++; }
    }
    putc(13); putn(n,0); puts(" device(s) found. Some devices do not answer a scan.\n");
}
int show(int n) {                                    // n Bytes aus buf anzeigen
    int i, k, c;
    if (!hex) { for (i = 0; i < n; i++) { c = ldb(buf,i); if (c >= 32 && c < 127) putc(c); else if (c == 10) putc(10); else if (c != 13) { putc('<'); puthex(c,2); putc('>'); } } if (n && c != 10) putc(10); return; }
    for (i = 0; i < n; i = i + 16) {
        puthex(i,4); puts("  "); for (k = 0; k < 16; k++) { if (i+k < n) puthex(ldb(buf,i+k),2); else puts("  "); putc(' '); }
        putc(' '); for (k = 0; k < 16 && i+k < n; k++) { c = ldb(buf,i+k); putc(c >= 32 && c < 127 ? c : '.'); } putc(10);
    }
}
int rd(int a, int tm) { int n; n = hrecv(a,NONE,buf,tm); if (n == NONE) { puts("No data from address "); putn(a,0); putc(10); return 1; } show(n); return 0; }
int send(int a) {
    int n, c; n = 0; skip(); while (c = ldb(ln,lp)) { stb(buf,n++,c); lp++; }
    if (eol) { stb(buf,n++,13); stb(buf,n++,10); } if (n == 0) { puts("Nothing to send\n"); return 1; }
    if (hsend(a,NONE,buf,n)) { puts("No listener at address "); putn(a,0); putc(10); return 1; } return 0;
}
int help() {
    puts("SCAN             find devices on the bus      READ n           read one message\nWATCH n          show data until a key        POLL n           serial poll\n");
    puts("WRITE n text     send a command               QUERY n text     send, then read\nCLEAR n          device clear        TRIG n           trigger\n");
    puts("HEX              hex view on or off           EOL              CR LF on or off\nHELP             this list                    QUIT             back to DOS/64\n");
}
int main() {
    int i, c, a, w, t; w = 0;
    puts("GPIB - HP-IB viewer. The HP 64100A is the controller of the bus.\n"); help();
    while (1) {
        puts("GPIB>"); if (readline(ln,74) == 0) { if (brk()) return; continue; }
        lp = 0; c = up(skip()); i = up(ldb(ln,lp+1)); if (c == 0) continue;
        while (ldb(ln,lp) > ' ') lp++;                    // Befehlswort: der erste Buchstabe reicht, HELP und HEX brauchen drei
        if (c == 'X' || c == 'E' && i == 'X' || c == 'Q' && (i == 0 || up(ldb(ln,2)) == 'I')) return;
        if (c == 'S') { scan(); continue; }
        if (c == 'H' || c == '?') { if (up(ldb(ln,2)) == 'X') { hex = !hex; puts(hex ? "Hex view on\n" : "Hex view off\n"); } else help(); continue; }
        if (c == 'E') { eol = !eol; puts(eol ? "Sending CR LF at the end\n" : "Sending no CR LF\n"); continue; }
        if (c != 'R' && c != 'W' && c != 'P' && c != 'Q' && c != 'C' && c != 'T') { puts("Unknown command, try HELP\n"); continue; }
        a = addr(); if (a == NONE) continue; if (disk(a)) continue;
        if (c == 'R') rd(a,12);
        else if (c == 'W' && i == 'A') { puts("Any key stops\n"); t = 0; while (!kbhit()) if (rd(a,4)) { if (++t == 3) break; } else t = 0; if (kbhit()) getkey(); }
        else if (c == 'W') send(a);
        else if (c == 'Q') { if (send(a) == 0) rd(a,12); }
        else if (c == 'P') { i = hbus(1,a); if (i == NONE) puts("No answer\n"); else stat(i); }
        else if (hbus(c == 'C' ? 2 : 3, a)) puts("No answer\n"); else puts("Sent\n");
    }
}
