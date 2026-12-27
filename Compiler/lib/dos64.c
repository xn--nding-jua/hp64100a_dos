#include <dos64.h>
#include <string.h>
int __ws(const char *s, int k) {             // Zeichenkette fuer das Betriebssystem: Wortadresse, noetigenfalls umkopiert
    static char b[2][82]; if (!((unsigned)s & 1)) return wordaddr(s); strncpy(b[k], s, 80); b[k][80] = 0; return wordaddr(b[k]);
}
void cls(void) { __syscall(6); }
void gotoxy(int x, int y) { __syscall(7, x, y); }
void putch(int c) { __syscall(0, c); }
#define CELL(x, y) (0xFA18 + (y) * 40 + ((x) >> 1))
void vputc(int x, int y, int c) { unsigned p; if ((unsigned)x > 79 || (unsigned)y > 24) return; p = CELL(x, y); __poke(p, x & 1 ? __peek(p) & 0xFF00 | c & 255 : __peek(p) & 255 | c << 8); }
int vgetc(int x, int y) { unsigned w = __peek(CELL(x, y)); return x & 1 ? w & 255 : w >> 8; }
void vputs(int x, int y, const char *s) { while (*s) vputc(x++, y, *s++); }
int kbhit(void) { return __syscall(5); }
int getch(void) { return __syscall(4); }
int keydown(int k) { return __syscall(43, k) != 0; }
int brk(void) { return __syscall(25, 4) != 0; }
unsigned ticks(void) { return __syscall(20); }
void delay(unsigned n) { unsigned t = ticks(); while (ticks() - t < n) if (brk()) return; }
void beep(void) { __syscall(21); }
void ser_init(int m) { __syscall(33, m); }
int ser_get(void) { return __syscall(17); }
int ser_put(int c) { return __syscall(18, c); }
static int isdisk(int a) {                   // Laufwerke am Bus sind tabu, diese Sperre nie abschwaechen
    static char known[31]; int i, n = __syscall(35, 0, 3);
    if ((unsigned)a > 30) return 1; if (known[a]) return known[a] == 2;
    for (i = 2; i < n; i++) if (__syscall(35, i, 1) == a) { known[a] = 2; return 1; }
    if (a < 8 && __syscall(44, 0, a) != 0xFFFF) { known[a] = 2; return 1; }
    known[a] = 1; return 0;
}
int hpib_write(int a, const char *s, int n) {
    char b[256]; int k;
    if (isdisk(a)) return -2;
    if (n <= 256 || !((unsigned)s & 1)) { if ((unsigned)s & 1) { memcpy(b, s, n); s = b; } return __syscall(45, a, 0xFFFF, wordaddr(s), n) ? -1 : 0; }
    return -3;                               // mehr als 256 Bytes nur ab gerader Adresse
}
int hpib_read(int a, char *buf, int max, int q) { static char b[260]; int n; if (isdisk(a)) return -2; n = __syscall(46, a, 0xFFFF, wordaddr(b), q); if (n < 0) return -1; if (n > max) n = max; memcpy(buf, b, n); if (n < max) buf[n] = 0; return n; }
int hpib_poll(int a) { return isdisk(a) ? -2 : (int)__syscall(44, 1, a); }
int hpib_clear(int a) { return isdisk(a) ? -2 : (int)__syscall(44, 2, a) == -1 ? -1 : 0; }
int hpib_trigger(int a) { return isdisk(a) ? -2 : (int)__syscall(44, 3, a) == -1 ? -1 : 0; }
int hpib_srq(void) { return __syscall(44, 4, 0) == 1; }
int mkdir(const char *p) { return __syscall(42, 0, __ws(p, 0)) ? -1 : 0; }
int copyfile(const char *a, const char *b) { char t[80]; if (strlen(a) + strlen(b) > 77) return -1; strcpy(t, a); strcat(t, " "); strcat(t, b); return __syscall(42, 1, wordaddr(t)) ? -1 : 0; }
int option(int c) { return __syscall(25, 14) >> (c & 15) & 1; }
void bank(int n) { __syscall(19, n); }
void copywords(unsigned d, unsigned s, unsigned n) { __wcopy(d, s, n); }
void fillwords(unsigned p, unsigned n, unsigned v) { __wfill(p, n, v); }
