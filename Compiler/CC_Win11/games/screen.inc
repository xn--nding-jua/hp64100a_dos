/* Shared by MOTHRAID and QUARRY: the picture is built in a buffer, then the changed rows are copied to the screen,
 * so nothing flickers. Attribute characters occupy a cell and are valid up to the next one. */
#include <dos64.h>
typedef unsigned int u16;
#define SCR 0xFA18u

u16 buf[1000], back[1000];              /* picture under construction, fixed background */
u16 bufw, backw;                        /* their word addresses */
u16 target;                             /* where cell() draws: bufw or backw */
u16 rowof[25];                          /* row * 40, the CPU cannot multiply */
int touched[25];                        /* 2 = drawn in this picture, 1 = in the one before: only these rows are copied */
u16 seed = 0xACE1; int mute;

int rnd(void) { seed = seed * 25173u + 13849u; return seed >> 8; }     /* 0-255 */
void sound(void) { if (!mute) beep(); }

void cell(int x, int y, int c)
{
    static u16 p;
    if ((u16)x > 79 || (u16)y > 24) return;
    touched[y] = 2; p = target + rowof[y] + ((u16)x >> 1);
    if (x & 1) poke(p, peek(p) & 0xFF00 | c); else poke(p, peek(p) & 255 | c << 8);
}
int cellat(int x, int y)
{
    static u16 w; w = peek(target + rowof[y] + ((u16)x >> 1)); return x & 1 ? w & 255 : w >> 8;
}
/* moving things: blanks are transparent and attributes stay intact */
void spot(int x, int y, int c)
{
    if (c == ' ' || (u16)x > 79 || (u16)y > 24) return;
    if (cellat(x, y) < 0x80) cell(x, y, c);
}
void sprite(int x, int y, const char *s) { while (*s) spot(x++, y, *s++); }
void text(int x, int y, const char *s) { while (*s) cell(x++, y, *s++); }
void number(int x, int y, u16 n, int w) { static u16 q; while (w--) { q = n / 10; cell(x + w, y, '0' + n - (q << 3) - q - q); n = q; } }
void clear(void) { int i; fillwords(target, 1000, 0x2020); for (i = 0; i < 25; i++) touched[i] = 2; }
void show(void)
{
    static int i; static u16 r;
    for (i = 0; i < 25; i++) if (touched[i]) { r = rowof[i]; __wcopy(SCR + r, bufw + r, 40); if (touched[i] == 1) touched[i] = 0; }
}
void restore(void)                      /* removes the moving things of the last picture */
{
    static int i; static u16 r;
    for (i = 0; i < 25; i++) if (touched[i]) { r = rowof[i]; __wcopy(bufw + r, backw + r, 40); touched[i] = 1; }
}

/* inverse bar from x0 to x1, the ends are the attribute cells */
void solid(int x0, int x1, int y)
{
    cell(x0, y, INVERSE); while (++x0 < x1) cell(x0, y, ' '); cell(x1, y, NORMAL);
}
/* large letters made of solid areas, 5 x 5 points, a point is 2 cells wide */
const char fletter[] = "ADHIMOQRTUY";
const char fbits[11][5] = { {14,17,31,17,17}, {30,17,17,17,30}, {17,17,31,17,17}, {14,4,4,4,14}, {17,27,21,17,17}, {14,17,17,17,14},
    {14,17,21,18,13}, {30,17,30,18,17}, {31,4,4,4,4}, {17,17,17,17,14}, {17,10,4,4,4} };
void big(int x, int y, const char *s)
{
    int i, k, n, r;
    for (; *s; s++, x += 12) {
        for (i = 0; fletter[i] != *s; i++) ;
        for (r = 0; r < 5; r++) for (k = 0; k < 5; k++) if (fbits[i][r] >> (4 - k) & 1) {
            n = k; while (k < 5 && fbits[i][r] >> (4 - k) & 1) k++;
            solid(x + n + n, x + k + k, y + r);
        }
    }
}
void screen_init(void)
{
    int i; for (i = 0; i < 25; i++) rowof[i] = i * 40;
    bufw = target = wordaddr(buf); backw = wordaddr(back);
    cls(); gotoxy(120, 24); clear();
}
void flushkeys(void) { while (kbhit()) getch(); }
#define KEY_ESC 27
int isquit(int k) { return k == 3 || k == KEY_ESC || k == 'q' || k == 'Q'; }
/* waits for a key and keeps the random generator running */
int waitkey(void) { flushkeys(); while (!kbhit()) rnd(); return getch(); }
/* message in the middle of row y, over the running picture */
void message(int y, const char *s)
{
    int n = 0, x; while (s[n]) n++; x = 40 - ((n + 6) >> 1); solid(x, x + n + 5, y); text(x + 3, y, s);
}
