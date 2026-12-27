/* MEGADEMO/64 - demo scene effects for the HP 64100A under DOS/64
 *
 *   MEGADEMO        all parts          MEGADEMO n    only part n (1-9)
 *   SPACE = next part   S = sound on/off   Q = quit
 *
 * Tricks: screen words (2 cells) instead of cells, all functions as tables in the RAM banks, unrolled loops,
 * positions as 16 bit fractions that wrap around by themselves. An attribute is valid up to the next one, so
 * a single byte in the top left corner inverts the whole screen: that is the flash on the beat.
 */
#include <dos64.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u16;
#define SCR 0xFA18u
/* bank 0 */
#define RAMP  0x4000u                   /* 1024: brightness -> character pair */
#define RTEX  0x4400u                   /* 256: texture of the rotozoomer */
#define DIST  0x4500u                   /* 80 x 50 words: ring number modulo 2 around the centre */
#define HMAP  0x6000u                   /* 64 x 64 landscape, height */
#define CMAP  0x7000u                   /* the same, characters */
/* bank 1 */
#define TUN   0x4000u                   /* 40 x 25 addresses in TTEX */
#define TTEX  0x5000u                   /* 4 brightness levels x 2048 */

#include "quad.inc"

int sint[320];                          /* 256 steps per turn, 256 = 1 */
#define SIN(a) sint[(a) & 255]
#define COS(a) sint[((a) & 255) + 64]
u16 sq[512];                            /* n * n / 4 */
u16 now, t0, limit, frames, last; int quit, mute, step, beat; unsigned seed = 0xACE1;
int col[40];                            /* one value per screen word of a row */
int fps[10];
u16 p, q, r, o;

/* 5 x 7 font, columns, bit 0 = top. Space to Z */
const char font[59][5] = {
{0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},{36,42,127,42,18},{35,19,8,100,98},{54,73,85,34,80},{0,5,3,0,0},{0,28,34,65,0},{0,65,34,28,0},
{20,8,62,8,20},{8,8,62,8,8},{0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},{32,16,8,4,2},{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},{8,20,34,65,0},{20,20,20,20,20},
{0,65,34,20,8},{2,1,81,9,6},{50,73,121,65,62},{126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},
{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},
{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67} };

int rnd(void) { seed = seed * 25173u + 13849u; return seed >> 8; }
u16 mq(u16 v, u16 f)                    /* v * f / 256, f <= 256, v < 32768 */
{
    static u16 z; static int k;
    k = (v >> 8) - f; if (k < 0) k = -k; z = sq[(v >> 8) + f] - sq[k];
    v &= 255; k = v - f; if (k < 0) k = -k; return z + ((sq[v + f] - sq[k]) >> 8);
}
int smq(int v, int f) { static int n; n = 0; if (v < 0) { v = -v; n = 1; } if (f < 0) { f = -f; n ^= 1; } v = mq(v, f); return n ? -v : v; }

/* ------------------------------------------------------------------ time, rhythm, keys */
const char drum[32] = { 1,0,0,1,0,0,1,0, 1,0,0,1,0,1,1,0, 1,0,0,1,0,0,1,0, 1,0,1,1,0,1,1,1 };
int more(void)                          /* once per picture: 0 = part is over */
{
    int k;
    frames++; now = ticks(); k = (now - t0) >> 3;
    if (k != step) { step = k; if (drum[k & 31] && !mute) beep(); }
    beat = (now - t0 & 127) < 10;       /* flash every 2.5 s, never faster */
    if (kbhit()) { k = getch(); if (k == 's' || k == 'S') mute = !mute; else { if (k == 'q' || k == 'Q' || k == 3) quit = 1; return 0; } }
    return now - t0 < limit;
}
void begin(const char *name)
{
    int i; cls(); for (i = 0; name[i]; i++) vputc(i + 2, 0, name[i]); vputc(0, 0, NORMAL); gotoxy(120, 24);
    frames = 0; step = -1; t0 = now = ticks();
}
#define FLASH vputc(0, 0, beat ? INVERSE : NORMAL);

/* ------------------------------------------------------------------ tables */
#define X4(m, n) m(n) m(n + 1) m(n + 2) m(n + 3)
#define X40(m) X4(m, 0) X4(m, 4) X4(m, 8) X4(m, 12) X4(m, 16) X4(m, 20) X4(m, 24) X4(m, 28) X4(m, 32) X4(m, 36)

void tables(void)
{
    static const char s90[65] = { 0,6,13,19,25,31,38,44,50,56,62,68,74,80,86,92,98,104,109,115,121,126,132,137,142,147,152,157,162,167,172,177,181,185,190,194,198,202,206,209,213,216,220,223,226,229,231,234,237,239,241,243,245,247,248,250,251,252,253,254,255,255,255,255,255 };
    static const char ramp[17] = "  .,:;+=*x%#&@MM", land[17] = ".,:;-+=*x%#&@@MM";
    static const char *const tile[16] = {   /* 16 x 16 */
        "@@@@@@@@........", "@      @........", "@ #  # @..####..", "@ #  # @..#..#..", "@ #### @..####..", "@ #  # @..#.....", "@ #  # @..#.....", "@@@@@@@@........",
        "::::::::%%%%%%%%", "::::::::%      %", ":: *  *:% #  # %", ":::    :% #  # %", ":: *  *:% #### %", ":: ****:%    # %", "::::::::%    # %", "::::::::%%%%%%%%" };
    int i, j, k, x, y; u16 a, b, c;
    for (i = 0; i <= 64; i++) { k = s90[i]; if (i > 60) k = 256; sint[i] = sint[128 - i] = k; sint[128 + i] = sint[256 - i] = -k; }
    sint[0] = sint[128] = sint[256] = 0; for (i = 0; i < 64; i++) sint[256 + i] = sint[i];
    for (i = 0, a = 0; i < 512; i++) { sq[i] = a; a += (i + 1) >> 1; }
    bank(0);
    for (i = 0; i < 1024; i++) { k = (i >> 3) & 31; if (k > 15) k = 31 - k; a = ramp[k]; k = ((i + 4) >> 3) & 31; if (k > 15) k = 31 - k; poke(RAMP + i, a << 8 | ramp[k]); }     /* second cell half a step further */
    for (i = 0; i < 256; i++) { a = tile[i >> 4][i & 15]; poke(RTEX + i, a << 8 | a); }
    /* distance: the squares grow by additions, the root follows */
    for (y = 0; y < 25; y++) {
        a = (u16)(y * y) * 7 / 10; for (x = 0, k = 0, b = 0; x < 40; x++) {
            c = a + x * x; while ((u16)k * k + k < c) k++;
            for (i = 0; i < 4; i++) poke(DIST + (i & 1 ? 25 + y : 24 - y) * 80 + (i & 2 ? 40 + x : 39 - x), k / 3 & 1);
        }
    }
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {
        poke(CMAP + y * 64 + x, (SIN(x * 4) + SIN(y * 8 + 40) + SIN((x + y) * 4 + 90) + (SIN(x * 12 + y * 4) >> 1) + (SIN(y * 16 - x * 8) >> 1)) / 5 + 120);
    }
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {                                         /* light from the side */
        i = peek(CMAP + y * 64 + x); k = i < 48 ? 6 : i >> 3; if (k > 31) k = 31; poke(HMAP + y * 64 + x, k);
        if (x < 63) j = 8 + (i - (int)peek(CMAP + y * 64 + x + 1)) / 2; if (j < 0) j = 0; if (j > 15) j = 15; a = k == 6 ? '~' : land[j]; poke(CMAP + y * 64 + x, a << 8 | a);
    }
    bank(1);
    for (y = 0; y < 25; y++) for (x = 0; x < 40; x++) {
        i = y < 12 ? 12 - y : y - 12; j = x < 20 ? 19 - x : x - 20; a = quad[i * 20 + j]; k = a & 31; a >>= 5;
        if (x < 20) k = 32 - k; if (y < 12) k = 64 - k;                                         /* angle 0-63 */
        i = a < 8 ? 0 : a < 13 ? 1 : a < 24 ? 2 : 3;
        poke(TUN + y * 40 + x, TTEX + i * 2048 + (a & 31) * 32 + (k & 31));
    }
    for (i = 0; i < 4; i++) for (y = 0; y < 64; y++) for (x = 0; x < 32; x++) {
        k = (y & 7) == 0 || ((x + ((y & 8) >> 1)) & 7) == 0 ? 1 : (y >> 3 & 1) ^ (x >> 3 & 1) ? 2 : 0;
        a = "@#+.%=:.  ' "[(k == 2 ? 0 : k == 0 ? 4 : 8) + i]; poke(TTEX + i * 2048 + y * 32 + x, a << 8 | a);
    }
    bank(0);
}

int fl[40 * 26 + 2];                    /* fire; stars: 1 = covered by a letter */
/* solid half-bright letters */
void big(int x, int y, const char *s)
{
    int i, k, n; const char *f;
    for (; *s; s++) {
        f = font[*s - 32];
        for (k = 0; k < 7; k++) for (i = 0; i < 5; i++) if (f[i] >> k & 1) {
            n = 0; while (i < 5 && f[i] >> k & 1) { i++; n++; }
            p = x + (i - n) * 2; vputc(p, y + k, INVERSE); n = n * 2 - 1; while (n--) { fl[(y + k) * 40 + (p >> 1)] = 1; vputc(++p, y + k, ' '); } fl[(y + k) * 40 + (p + 1 >> 1)] = 1; vputc(++p, y + k, NORMAL);
        }
        x += 12;
    }
}

/* ------------------------------------------------------------------ 1 stars */
#define STARS 70
int stx[STARS], sty[STARS], stz[STARS]; u16 sto[STARS];
void stars(void)
{
    static int i, z, x, y; static u16 c; int logo = 0; static int per[128];
    for (i = 1; i < 128; i++) { z = 2048 / i; per[i] = z > 256 ? 256 : z; } per[0] = 256;
    for (i = 0; i < STARS; i++) { stx[i] = (rnd() - 128) * 2; sty[i] = rnd() - 128; stz[i] = rnd() & 127; sto[i] = 0; }
    for (i = 0; i < 1000; i++) fl[i] = 0;
    begin("");
    while (more()) {
        if (!logo && now - t0 > 100) { logo = 1; cls(); gotoxy(120, 24); for (i = 0; i < STARS; i++) sto[i] = 0; big(29, 3, "HP"); big(5, 12, "64100A"); }
        if (logo == 1 && now - t0 > 250) { logo = 2; for (i = 0; "D O S / 6 4   M E G A D E M O"[i]; i++) vputc(25 + i, 21, "D O S / 6 4   M E G A D E M O"[i]); }
        for (i = 0; i < STARS; i++) {
            c = sto[i]; if (c) { if (c & 0x8000) { c = SCR + (c & 0x7FFF); poke(c, peek(c) & 0xFF00 | 32); } else { c += SCR - 1; poke(c, peek(c) & 255 | 0x2000); } }
            stz[i] -= 2; if (stz[i] < 9) { stz[i] = 127; stx[i] = (rnd() - 128) * 2; sty[i] = rnd() - 128; }
            z = per[stz[i]]; x = 40 + smq(stx[i], z); y = 12 + (smq(sty[i], z) >> 1); sto[i] = 0;
            if ((u16)x > 79 || (u16)y > 24) { stz[i] = 0; continue; }
            c = y * 40 + (x >> 1); if (fl[c]) continue; z = stz[i] < 30 ? '@' : stz[i] < 55 ? '*' : stz[i] < 85 ? '+' : '.';
            x &= 1; y = peek(SCR + c);
            if (x) { if ((y & 255) == ' ') { poke(SCR + c, y & 0xFF00 | z); sto[i] = c | 0x8000; } }
            else if ((y & 0xFF00) == 0x2000) { poke(SCR + c, y & 255 | z << 8); sto[i] = c + 1; }
        }
    }
}

/* ------------------------------------------------------------------ 2 plasma: column value + row value -> character */
#define PL(n) poke(p + n, peek(r + col[n]));
void plasma(void)
{
    static int i, y, a, b, c, d;
    begin("PLASMA   1920 cells per picture"); a = b = c = d = 0;
    while (more()) {
        a += 3; b -= 2; c += 5; d++;
        for (i = 0; i < 40; i++) col[i] = (SIN(i * 5 + a) >> 1) + (SIN(i * 3 + b) >> 2) + 192;
        p = SCR + 40;
        for (y = 1; y < 25; y++) { r = RAMP + 192 + (SIN(y * 7 + c) >> 1) + (SIN(y * 4 - a + d) >> 2); X40(PL) p += 40; }
        FLASH
    }
}

/* ------------------------------------------------------------------ 3 solid cube: attribute characters are the black edges */
const char face[6][4] = { {0,1,3,2}, {5,4,6,7}, {4,0,2,6}, {1,5,7,3}, {4,5,1,0}, {2,3,7,6} };
const char fchr[6] = { ' ', '.', ':', '=', '#', '%' };
int vx[8], vy[8]; int xl[3][25], xr[3][25], fc[3]; int nf, ymin, ymax;
u16 lbuf[40];
void cell(int x, int c) { static u16 k; k = x >> 1; if (x & 1) lbuf[k] = lbuf[k] & 0xFF00 | c; else lbuf[k] = lbuf[k] & 255 | c << 8; }
void edge(int f, int a, int b)
{
    static int x, y, y2, s;
    if (vy[a] > vy[b]) { x = a; a = b; b = x; }
    y = vy[a]; y2 = vy[b]; s = vx[b] - vx[a]; x = vx[a] * 64; if (y2 > y) s = s * 64 / (y2 - y);
    for (; y <= y2; y++) { if ((u16)y < 25) { a = x >> 6; if (a < xl[f][y]) xl[f][y] = a; if (a > xr[f][y]) xr[f][y] = a; } x += s; }
}
void cube(void)
{
    static int a, b, c, i, k, y, n, ca, sa, cb, sb, cc, sc, m[9], z, pmin, pmax, x0, x1, lo, hi, plo[25], phi[25]; static const char *f;
    begin("SOLID CUBE   flicker free polygons"); a = 20; b = 40; c = 0;
    for (i = 0; i < 25; i++) { plo[i] = 39; phi[i] = 0; }
    while (more()) {
        a += 3; b += 4; c += 2; ca = COS(a); sa = SIN(a); cb = COS(b); sb = SIN(b); cc = COS(c); sc = SIN(c);
        /* half edges after rotation; x is stretched, a cell is 9 x 15 points */
        m[0] = smq(cb, cc); m[1] = smq(cb, sc); m[2] = -sb;
        k = smq(sa, sb); m[3] = smq(k, cc) - smq(ca, sc); m[4] = smq(k, sc) + smq(ca, cc); m[5] = smq(sa, cb);
        k = smq(ca, sb); m[6] = smq(k, cc) + smq(sa, sc); m[7] = smq(k, sc) - smq(sa, cc); m[8] = smq(ca, cb);
        for (i = 0; i < 8; i++) {
            x0 = (i & 1 ? m[0] : -m[0]) + (i & 2 ? m[3] : -m[3]) + (i & 4 ? m[6] : -m[6]);
            x1 = (i & 1 ? m[1] : -m[1]) + (i & 2 ? m[4] : -m[4]) + (i & 4 ? m[7] : -m[7]);
            z  = (i & 1 ? m[2] : -m[2]) + (i & 2 ? m[5] : -m[5]) + (i & 4 ? m[8] : -m[8]);
            z = 29000 / (z + 1100);                                                             /* perspective */
            vx[i] = 40 + (smq(x0, z * 5) >> 4) ; vy[i] = 12 + (smq(x1, z * 3) >> 4);
        }
        nf = 0;
        for (i = 0; i < 6 && nf < 3; i++) {
            f = face[i];
            if ((vx[f[1]] - vx[f[0]]) * (vy[f[2]] - vy[f[0]]) - (vy[f[1]] - vy[f[0]]) * (vx[f[2]] - vx[f[0]]) >= 0) continue;
            for (y = 1; y < 25; y++) { xl[nf][y] = 99; xr[nf][y] = -1; }
            for (k = 0; k < 4; k++) edge(nf, f[k], f[(k + 1) & 3]);
            fc[nf++] = fchr[i];
        }
        for (y = 1; y < 25; y++) {
            lo = 99; hi = 0;
            for (i = 0; i < 40; i++) lbuf[i] = 0x2020;
            for (n = 0; n < nf; n++) {                                                          /* spans of the row from left to right */
                k = -1; for (i = 0; i < nf; i++) if (xl[i][y] != 99 && (k < 0 || xl[i][y] < xl[k][y])) k = i;
                if (k < 0) break; x0 = xl[k][y]; x1 = xr[k][y]; xl[k][y] = 99; if (x0 < hi) x0 = hi; if (x1 > 79) x1 = 79; if (x1 <= x0) continue;
                if (x0 < lo) lo = x0; cell(x0, INVERSE); z = fc[k]; for (i = x0 + 1; i < x1; i++) { if (!(i & 1) && i + 1 < x1) { lbuf[i >> 1] = z << 8 | z; i++; } else cell(i, z); }
                cell(x1, NORMAL); hi = x1;
            }
            if (lo > 79) { lo = 39; hi = 0; } else { lo >>= 1; hi >>= 1; }
            i = lo < plo[y] ? lo : plo[y]; k = hi > phi[y] ? hi : phi[y]; plo[y] = lo; phi[y] = hi;
            if (k >= i) __wcopy(SCR + y * 40 + i, wordaddr(lbuf) + i, k - i + 1);
        }
    }
}

/* ------------------------------------------------------------------ 4 tunnel: table of addresses + offset */
#define TU(n) poke(p + n, peek(peek(q + n) + o));
void tunnel(void)
{
    static int y, a, d;
    begin("TUNNEL"); a = d = 0;
    while (more()) {
        d -= 2; a = (SIN(now >> 1) >> 3) + 32;
        bank(1); o = (d & 15) * 32 + (a & 31); p = SCR + 40; q = TUN + 40;
        for (y = 1; y < 25; y++) { X40(TU) p += 40; q += 40; }
        bank(0); FLASH
    }
}

/* ------------------------------------------------------------------ 5 rotozoomer: texture 16 x 16, u and v as 16 bit fractions */
#define RZ(n) poke(p + n, peek(RTEX + ((r + col[n]) >> 12) + (o + cv[n] >> 8 & 0xF0)));
int cv[40];
void rotozoom(void)
{
    static int i, y, a, z, du, dv; static u16 u, v;
    begin("ROTOZOOMER"); a = 0;
    while (more()) {
        a += 3; z = SIN(a + (a >> 1)) + 330;                                /* 74 .. 586 */
        du = smq(COS(a) * 8, z >> 2) ; dv = smq(SIN(a) * 8, z >> 2); du = du * 3; dv = dv * 3;
        u = -20 * du; v = -20 * dv; for (i = 0; i < 40; i++) { col[i] = u; cv[i] = v; u += du; v += dv; }
        du = du / 6 * 5; dv = dv / 6 * 5; r = 12 * dv + 0x8000; o = 0x8000 - 12 * du; p = SCR + 40;
        for (y = 1; y < 25; y++) { r -= dv; o += du; X40(RZ) p += 40; }
        FLASH
    }
}

/* ------------------------------------------------------------------ 6 fire */
void fire(void)
{
    static int i, y, c, b; static u16 g[64], g2; g2 = rnd() + 1;
    b = wordaddr(fl); for (i = 0; i < 40 * 26; i++) fl[i] = 0;
    for (i = 0; i < 64; i++) { c = "    ..,::;;++==**xx%%%##&&&@@@MMMWWWWWMMMWWWWWMMMWWWWWMMMWWWWWMM"[i]; g[i] = c << 8 | c; }
    begin(""); big(11, 1, "BURN!");
    o = wordaddr(g);
    while (more()) {
        for (i = 0; i < 40; i++) { if (g2 & 1) g2 = g2 >> 1 ^ 0xB400; else g2 >>= 1; fl[24 * 40 + i] = (g2 & 7) < 3 ? 63 : 8; }     /* cheap random bits */
        i = rnd() % 36; for (y = 0; y < 4; y++) fl[24 * 40 + i + y] = 63;
        q = b + 9 * 40; p = SCR + 9 * 40;
        for (y = 9; y < 24; y++) {
            for (i = 40; i; i--) {
                c = (peek(q + 39) + peek(q + 40) + peek(q + 41) + peek(q + 80 - (y == 23 ? 40 : 0))) >> 2; c -= y < 17 ? 3 : 2; if (c < 0) c = 0;
                poke(q, c); poke(p, peek(o + c)); q++; p++;
            }
        }
    }
}

/* ------------------------------------------------------------------ 7 rings: two moving ring tables */
#define RI(n) poke(p + n, peek(r + peek(q + n) + peek(o + n)));
void rings(void)
{
    static int y; static u16 k; static const u16 pat[3] = { 0x2020, 0x4040, 0x2E2E };        /* 0+0, 0+1, 1+1: exclusive or without XOR, the CPU has none */
    begin("INTERFERENCE");
    r = wordaddr(pat);
    while (more()) {
        k = now >> 1; p = SCR + 40;
        q = DIST + (12 + (SIN(k) * 3 >> 6)) * 80 + 20 + (COS(k + (k >> 1)) * 5 >> 6);
        o = DIST + (12 + (COS(k + 70) * 3 >> 6)) * 80 + 20 + (SIN(k * 2) * 5 >> 6);
        for (y = 1; y < 25; y++) { X40(RI) p += 40; q += 80; o += 80; }
        FLASH
    }
}

/* ------------------------------------------------------------------ 8 landscape, front to back */
#define ZN 20
int yt[ZN][32];
void voxel(void)
{
    static int i, z, a, c, s, h, tz, y; static u16 x0, y0, x, yy, dx, dy, m, g, top; static u16 st[ZN];
    for (z = 0; z < ZN; z++) { st[z] = z < 6 ? 1 : z < 13 ? 2 : 4; }
    for (z = 0, a = 2; z < ZN; z++) { a += st[z]; for (i = 0; i < 32; i++) { y = 4 + (36 - i) * 18 / (a + 1); yt[z][i] = y > 25 ? 25 : y < 1 ? 1 : y; } }
    begin("VOXEL LANDSCAPE   4096 points, 40 rays"); x0 = 0; y0 = 0;
    while (more()) {
        a = SIN(now >> 2) >> 2; c = COS(a); s = SIN(a); x0 += c * 4; y0 += s * 4;
        for (i = 0; i < 40; i++) {
            dx = c * 4 - smq(s * 8, (i - 20) * 6); dy = s * 4 + smq(c * 8, (i - 20) * 6);
            x = x0 + dx + dx; yy = y0 + dy + dy; top = 25; p = SCR + 960 + i; m = wordaddr(yt);
            for (z = 0; z < ZN; z++) {
                if (z == 6 || z == 13) { dx += dx; dy += dy; }              /* longer steps far away */
                x += dx; yy += dy;
                g = (yy >> 4 & 0xFC0) + (x >> 10);
                h = peek(m + peek(HMAP + g)); m += 32;
                if ((u16)h < top) { g = peek(CMAP + g); do { poke(p, g); p -= 40; } while (--top != h); if (top == 1) break; }
            }
            while (top > 1) { poke(p, 0x2020); p -= 40; top--; }
        }
    }
}

/* ------------------------------------------------------------------ 9 sine scroller */
const char msg[] = "      THE HP 64100A SAYS HELLO!   A LOGIC DEVELOPMENT SYSTEM WITH 16 BITS, 6.25 MHZ, NO GRAPHICS, NO MULTIPLICATION ... AND A LOT OF FUN.   "
    "ALL PARTS ARE WRITTEN IN C FOR DOS/64.   GREETINGS TO EVERYONE WHO KEEPS OLD MACHINES RUNNING!        ";
void scroller(void)
{
    static int i, k, y, oy[40], f, c, w, n, pos, base; static u16 b, old[40];
    begin(""); pos = 0; for (i = 0; i < 40; i++) { oy[i] = 5; old[i] = 0; }
    for (i = 0; i < 40; i++) { poke(SCR + i, 0x3D3D); poke(SCR + 960 + i, 0x3D3D); }
    base = 0; n = sizeof msg - 1;
    while (more()) {
        base++; k = base / 6 % n; f = base % 6; w = now;
        for (i = 0; i < 40; i++) {                                          /* every pixel is 2 cells wide and 2 rows high */
            b = f < 5 ? font[msg[k] - 32][f] : 0; if (++f == 6) { f = 0; if (++k == n) k = 0; }
            y = 6 + (SIN(i * 5 + w) >> 6);
            if (old[i] || b) {
                p = SCR + oy[i] * 40 + i;
                if (y > oy[i]) { poke(p, 0x2020); if (y > oy[i] + 1) poke(p + 40, 0x2020); } else if (y < oy[i]) { poke(p + 520, 0x2020); if (y < oy[i] - 1) poke(p + 480, 0x2020); }
                p = SCR + y * 40 + i;
                for (c = 7; c; c--) { if (b & 1) { poke(p, 0x4040); poke(p + 40, 0x2323); } else { poke(p, 0x2020); poke(p + 40, 0x2020); } p += 80; b >>= 1; }
                b = 1;
            }
            old[i] = b; oy[i] = y;
        }
    }
}

/* ------------------------------------------------------------------ */
void (*const part[9])(void) = { stars, plasma, cube, tunnel, rotozoom, fire, rings, voxel, scroller };
const char *const pname[9] = { "Stars", "Plasma", "Solid cube", "Tunnel", "Rotozoomer", "Fire", "Interference", "Voxel landscape", "Sine scroller" };
void put(int x, int y, const char *s) { vputs(x, y, s); }
int main(int argc, char **argv)
{
    int i, one = 0, k; char b[8];
    if (argc > 1) one = atoi(argv[1]);
    cls(); gotoxy(120, 24); put(26, 11, "MEGADEMO/64  calculating ..."); put(22, 14, "SPACE = next   S = sound   Q = quit"); tables();
    while (kbhit()) getch();
    for (i = 0; i < 9 && !quit; i++) {
        if (one >= 1 && one <= 9) i = one - 1;
        limit = i == 8 ? 2400 : 600; if (one) limit = 60000; part[i]();
        k = now - t0; if (k < 0) k = 32767; if (k < 1) k = 1; if (frames > 1300) { frames >>= 3; k >>= 3; } last = frames * 50; fps[i] = k ? last / k : 0;
        if (one) break;
    }
    cls();
    if (!quit || one) {
        put(20, 3, "HP 64100A, 6.25 MHz    pictures per second");
        for (i = 0; i < 9; i++) if (!one || i == one - 1) { put(24, 6 + i, pname[i]); itoa(fps[i], b, 10); put(50, 6 + i, b); for (k = 0; k < fps[i] && k < 24; k++) vputc(54 + k, 6 + i, '#'); }
        put(20, 18, "Press any key"); while (kbhit()) getch(); getch(); cls();
    }
    return 0;
}
