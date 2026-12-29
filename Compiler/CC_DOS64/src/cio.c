/* Ein-/Ausgabe, Fehler, Phasenwechsel: in jeder Phase enthalten */
#include "cc.h"
int __ws(const char *s, int k);
unsigned get1(unsigned a) { unsigned v; BANK1; v = peek(a); BANK0; return v; }
void put1(unsigned a, unsigned v) { BANK1; poke(a, v); BANK0; }
int upc(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
/* Zeichenketten in Bank 0 */
void bputs(unsigned a, const char *s) { int c, d; do { c = *s++; d = c ? *s++ : 0; poke(a++, c << 8 | d); } while (d); }
void bgets(char *d, unsigned a, int max) { unsigned w; while (max > 1) { w = peek(a++); *d++ = w >> 8; if (!(w >> 8)) return; *d++ = w; if (!(w & 255)) return; max -= 2; } *d = 0; }
void print(const char *s) { __syscall(1, __ws(s, 0)); }
void bprint(unsigned a) { __syscall(1, a); }
void num(unsigned n) { __syscall(2, n, 0); }
void nl(void) { __syscall(0, 10); }
void tmp(int ph) { static char n[] = "CC1.TMP"; n[2] = ph; if (!(peek(C_OPT) & O_KEEP)) __syscall(22, wordaddr(n)); }
/* ---- lesen und schreiben in Woertern */
#define RB 512
#define WB 512
int rh = -1, wh = -1; static unsigned wn, rp, re;
void cleanup(int last) {                 /* Objektdateien der bisherigen Quellen loeschen, last = nur die der laufenden */
    char n[80]; int i, e = peek(C_SRC); if (peek(C_OPT) & O_KEEP) return;
    for (i = last ? e : 0; i <= e; i++) if (arg(i, n) && n[0] != '-' && (extis(n, 'C') || extis(n, 'S'))) { ext(n, "O"); __syscall(22, wordaddr(n)); }
}
void quit(void) { if (rh != -1) __syscall(12, rh); if (wh != -1) __syscall(12, wh); tmp('1'); tmp('2'); tmp('3'); tmp('5'); cleanup(peek(C_OPT) & O_COMP); __exit(); }
void fatal(const char *s) { print("CC: "); print(s); nl(); quit(); }
static void ioerr(const char *n) { print("CC: "); print(n); print(": "); __syscall(15); quit(); }
void ropen(const char *n) { rh = __syscall(9, __ws(n, 0), 0); if (rh == -1) ioerr(n); rp = re = 0; }
int rend(void) {                        /* 1 = Dateiende */
    unsigned n; if (rp != re) return 0;
    if (__syscall(25, 4)) { print("^C\n"); quit(); }
    n = __syscall(13, rh, RBUF, RB / 256); rp = RBUF; re = RBUF + (n >> 1); return n == 0;
}
unsigned rw(void) { if (rp == re && rend()) fatal("intermediate file damaged"); return peek(rp++); }
void rskip(unsigned n) { unsigned k; while (n) { if (rp == re && rend()) fatal("intermediate file damaged"); k = re - rp; if (k > n) k = n; rp += k; n -= k; } }
void rclose(void) { __syscall(12, rh); rh = -1; }
void wopen(const char *n, int mode) { wh = __syscall(9, __ws(n, 0), mode); if (wh == -1) ioerr(n); wn = 0; }
static void wflush(void) { if (wn && __syscall(14, wh, WBUF, wn << 1)) ioerr("output"); wn = 0; }
void ww(unsigned w) { poke(WBUF + wn++, w); if (wn == WB) wflush(); }
void wclose(void) { wflush(); if (__syscall(12, wh)) { wh = -1; ioerr("output"); } wh = -1; }
/* ---- Argumente */
int arg(int n, char *d) {               /* n-tes Argument nach d, 0 = gibt es nicht */
    unsigned p = C_ARGS << 1; int c; char *e = d; *d = 0;
    #define BYTE(p) ((p) & 1 ? peek((p) >> 1 & 0x7FFF) & 255 : peek((p) >> 1 & 0x7FFF) >> 8)
    for (;;) { c = BYTE(p); if (!c) return 0; do { c = BYTE(p); p++; if (!n) *d++ = c; } while (c); if (!n) return d - e > 1; n--; }
}
void ext(char *n, const char *e) {      /* Dateiendung ersetzen */
    char *p = n, *q = 0; while (*p) { if (*p == '.') q = p; if (*p == '\\' || *p == '/') q = 0; p++; } if (!q) q = p; *q++ = '.'; while (*q++ = *e++) ;
}
int extis(const char *n, int c) { int l = slen(n); return l > 2 && n[l-2] == '.' && upc(n[l-1]) == c; }
/* ---- naechste Phase laden: kleines Maschinenprogramm in Bank 0, das ueber dieses Programm laedt */
void chain(int ph) {
    char n[16]; int i; void (*go)(void);
    n[0] = peek(C_HOME); n[1] = ':'; n[2] = '\\'; n[3] = 'C'; n[4] = 'C'; n[5] = '\\'; n[6] = 'C'; n[7] = 'C'; n[8] = ph; n[9] = '.'; n[10] = 'P'; n[11] = 'R'; n[12] = 'G'; n[13] = 0;
    bputs(C_PHASE, n); if ((i = __syscall(9, wordaddr(n), 0)) == -1) ioerr(n); __syscall(12, i);
    #define REL(at, to) ((to) - (at) & 0x3FF | 0x400)
    /* LDA SR ; STA R ; LDA =Pfad ; CLB ; JSM fopen ; STA h ; CPA =-1 ; RET 1 ; LDA =64 ; STA FE40 ; LDA h ; LDB =8008 ; JSM fread ; LDA h ; JSM fclose ; LDA =800B ; LDA A,I ; JMP A,I */
    poke(STUB + 0, LDA << 11 | SR & 0x3FF); poke(STUB + 1, STA << 11 | 3);
    poke(STUB + 2, LDA << 11 | REL(2, 20)); poke(STUB + 3, 0xF94F); poke(STUB + 4, 0x8000 | JSM << 11 | 0x209);
    poke(STUB + 5, STA << 11 | REL(5, 21)); poke(STUB + 6, CPA << 11 | 0x41); poke(STUB + 7, 0xF081);
    poke(STUB + 8, LDA << 11 | 0x82); poke(STUB + 9, STA << 11 | 0x240);
    poke(STUB + 10, LDA << 11 | REL(10, 21)); poke(STUB + 11, LDB << 11 | REL(11, 22)); poke(STUB + 12, 0x8000 | JSM << 11 | 0x20D);
    poke(STUB + 13, LDA << 11 | REL(13, 21)); poke(STUB + 14, 0x8000 | JSM << 11 | 0x20C);
    poke(STUB + 15, LDA << 11 | REL(15, 23)); poke(STUB + 16, 0x8000); poke(STUB + 17, 0x8000 | JMP << 11);
    poke(STUB + 20, C_PHASE); poke(STUB + 22, 0x8008); poke(STUB + 23, 0x800B);
    go = (void (*)(void))STUB; go();
}
/* naechste Quelldatei suchen und ihre erste Phase starten; danach Binder oder Ende */
void nextsrc(void) {
    char n[80]; int i = peek(C_SRC);
    while (arg(++i, n)) if (n[0] != '-') { if (extis(n, 'C')) { poke(C_SRC, i); bputs(C_FILE, n); chain('1'); } if (extis(n, 'S')) { poke(C_SRC, i); bputs(C_FILE, n); chain('A'); } }
    if (peek(C_OPT) & O_COMP) __exit(); chain('5');
}
void objname(char *d, unsigned s, unsigned num) {       /* Name in der Objektdatei; Punkt am Anfang = nur in dieser Datei bekannt */
    char b[6]; int n = 0; num &= 0x3FFF; if (num) *d++ = '.'; if (s) bgets(d, s + N_STR, 64); else *d = 0;
    if (num < 2) return; while (*d) d++; *d++ = '.'; do { b[n++] = 'a' + num % 26; num /= 26; } while (num); while (n) *d++ = b[--n]; *d = 0;
}
