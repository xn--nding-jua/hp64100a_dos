// Gemeinsames fuer die Spiele: Zufall, Bildschirm direkt, Attribute (belegen selbst eine Zelle)
include "sys.c"
const INV = 0x90, NORM = 0x80;
int rs, pts;
int rnd(int n) { int i; for (i = 0; i < 13; i++) rs = (rs >> 1) ^ (rs & 1 ? 0xB400 : 0); return rs % n; }
int seed() { rs = getticks() | 1; }
int row(int y) { return SCR + (y << 5) + (y << 3); }
int put(int x, int y, int c) { stb(row(y), x, c); }
int get(int x, int y) { return ldb(row(y), x); }
int hide() { gotoxy(120, 24); }                          // Cursor ausserhalb des Bildes
int text(int x, int y, int s) { int i, c; for (i = 0; c = ldb(s,i); i++) put(x+i, y, c); }
int num(int x, int y, int n, int w) { while (w) { w--; put(x+w, y, '0' + n % 10); n = n / 10; } }
int bar(int y, int x0, int x1) { int x; put(x0, y, INV); for (x = x0+1; x < x1; x++) put(x, y, ' '); put(x1, y, NORM); }
int again(int y) {                                       // 1 = noch ein Spiel
    int k; text(24, y, "  GAME OVER - play again (Y/N)?  "); hide(); wait(25); while (kbhit()) getkey();
    while (1) { k = getkey() | 32; if (k == 'y') return 1; if (k == 'n' || k == 35 || k == 'q' || k == 59) return 0; }
}
int done() { cls(); puts("Score "); putn(pts,0); putc(10); }
