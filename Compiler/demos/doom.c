/* DOOM/64 - "Can it run DOOM?" proof of concept for the HP 64100A under DOS/64
 *
 * Own engine and own level, no data of the original game. Like DOOM it has sectors with different floor and
 * ceiling heights, doors, a lift, windows, sky, light levels, a damaging nukage pool, sprites with depth
 * clipping, two weapons, monsters, a key, barrels, status bar, automap.
 *
 * Picture: 80 x 25 text. "Inverse" is a half-bright solid area on this machine, that makes the walls.
 * An attribute character occupies a cell, therefore it is placed exactly on the edges (black outline).
 * The CPU has no multiplication: everything in the inner loops comes from tables. The program runs with 64 KB RAM,
 * the banks 4000-7FFF are not used. Therefore logarithms in the projection, and memory is used twice:
 * the title page becomes the table of reciprocals, the text of the level becomes the table of squares.
 */
#include <dos64.h>
#include <string.h>

#define SCR   0xFA18u
#define ROWS  22                        /* rows of the 3D view, the status bar has 3 */

typedef unsigned int u16;

/* ---- tables */
#define YN 289                          /* 96 for the height + 192 for the distance + 1 */
u16 yup[YN], ydn[YN], lg[256];          /* screen row above and below the horizon for log(distance) - log(height), 24 steps per factor 2 */
u16 map[1024];                          /* 32 x 32 sector numbers */
u16 flt[3 * 44];                        /* floor patterns: 3 masks x 4 textures x 11 rows below the horizon */
extern char page[16][50], level[32][32];
#define recip ((u16 *)page)             /* 384: 65536 / i */
#define sq    ((u16 *)level)            /* 512: n * n / 4, products without multiplying */

/* ---- sectors: character in the map, floor, ceiling (1 = 8 DOOM units), wall texture, floor, ceiling pattern, light */
enum { S_WALL, S_BRICK, S_TECH, S_EXIT, NSOLID, S_ROOM = NSOLID, S_HALL, S_YARD, S_NUKE, S_TUNNEL, S_ST1, S_ST2, S_PLAT,
       S_WIN1, S_WIN2, S_DARK, S_LIFT, S_CLOSET, S_DA, S_DB, S_DC, S_DD, S_DE, S_DG, NSEC };
const char schar[NSEC + 1] = "#%HX.,ont12pwvkLqabcdeg";
int sfl[NSEC] = { 0,0,0,0, 2, 2, 2, 0, 2, 4, 6, 8, 5,10, 8, 2, 8,  2, 8, 2, 2, 2, 2 };
int scl[NSEC] = { 0,0,0,0,11,16,17,16, 9,16,16,16, 9,14,15,16,15,  2, 8, 2, 2, 2, 2 };
const int stx[NSEC] = { 0,1,2,5, 0, 0, 1, 1, 0, 4, 4, 4, 1, 1, 2, 4, 2,  3, 3, 3, 3, 3, 3 };
const int sfp[NSEC] = { 0,0,0,0, 0, 0, 1, 2, 0, 3, 3, 0, 3, 3, 0, 3, 0,  3, 3, 3, 3, 3, 3 };
int slt[NSEC]       = { 0,0,0,0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 2, 0, 0,  0, 0, 0, 0, 0, 0 };
#define DOORS 6
int dst[DOORS], dtm[DOORS];             /* 0 closed, 1 opening, 2 open, 3 closing */

char level[32][32] = {              /* overwritten by the table sq */
"################################",
"#######HHHHHHHHHHHHHH###########",
"######H,,,,,,,,,,,,,,H##########",
"#HHHHHH,,,,,,,,,,,,,,HHHHHHHHH##",
"#H....e,,,H,,,,,,H,,,H,,,,,,,H##",
"#H....H,,,,,,,,,,,,,,H,,,,,,,H##",
"#H....H,,,,,,nnnn,,,,g,,,,,,,X##",
"#HHHHHH,,,,,,nnnn,,,,H,,,,,,,H##",
"######H,,,H,,,,,,H,,,H,,,,,,,H##",
"######H,,,,,,,,,,,,,,HHHHHHHHH##",
"######H,,,,,,,,,,,,,,H##########",
"%%%%%%%%d%%%%%%%%%%%%%%%%%%HHHH#",
"%oooooooooooo%%%%%%%%%%%%%%HkkkH",
"%oooooooooooo%%#pppppppppp#HkkkH",
"%oo%%oooooooovvpppppppppppp#kkkH",
"%oo%%ooooooooovpppppppppppppbkkH",
"%oooooooooooovvpppppppppppp#kkkH",
"%oooooooo%ooo%%#pppppppppp##kkkH",
"%oooooooooooo%%####ppp#####HHHHH",
"%oooooooooooo%%####222##########",
"%ooooooooooooo%####111##########",
"%%%%wwww%%%%c%%%%%,,,,,,,,,%%%##",
"####wwww###,t##,,,,,,,,,,,,,,###",
"##........##t##,,H,,,,,,,,H,,###",
"##........##t##,,,nnnnnnnn,,,###",
"##..#..#..##t##,,,nnnnnnnn,,qq##",
"##........##ttt,,,,,,,,,,,,,Lq##",
"##........atttt,,,,,,,,,,,,,,###",
"##..#..#..##ttt,,,nnnnnnnn,,,###",
"##........####,,,,nnnnnnnn,,,###",
"##........####,,,H,,,,,,,,H,,###",
"################################" };

/* ---- things */
enum { T_NONE, T_ZOMBIE, T_IMP, T_BARREL, T_BALL, T_BOOM, T_MEDKIT, T_AMMO, T_KEY, T_SHOTGUN, T_ARMOR, T_LAMP, T_CORPSE };
#define MAXT 44
int tx[MAXT], ty[MAXT], tt[MAXT], tst[MAXT], ttm[MAXT], thp[MAXT], tvx[MAXT], tvy[MAXT]; int nt;
/* states of monsters */
enum { IDLE, WALK, AIM, PAIN, DYING };
const char things[] = {                 /* type, x, y */
    T_AMMO,3,29, T_BARREL,8,24, T_LAMP,2,23, T_LAMP,9,30, T_MEDKIT,8,29,
    T_ZOMBIE,16,27, T_ZOMBIE,27,22, T_IMP,22,27, T_BARREL,16,22, T_BARREL,27,29, T_AMMO,28,30, T_MEDKIT,15,30, T_LAMP,18,21, T_LAMP,26,21,
    T_SHOTGUN,29,25, T_ARMOR,28,25,
    T_ZOMBIE,18,15, T_IMP,24,14, T_AMMO,17,13, T_LAMP,25,13, T_KEY,29,13, T_IMP,29,17, T_MEDKIT,30,12,
    T_IMP,3,18, T_IMP,7,13, T_ZOMBIE,10,15, T_BARREL,9,18, T_BARREL,8,17, T_AMMO,1,12, T_MEDKIT,1,20,
    T_IMP,9,3, T_IMP,18,3, T_ZOMBIE,14,9, T_ZOMBIE,8,7, T_IMP,19,9, T_BARREL,12,5, T_LAMP,7,2, T_LAMP,20,2, T_AMMO,3,4, T_MEDKIT,4,6, T_NONE };

/* ---- sprites, 12 x 10. Blank = transparent, ` = black, ~ = half-bright area */
enum { F_ZOMB, F_ZOMB2, F_ZSHOT, F_IMP, F_IMP2, F_ISHOT, F_DEAD, F_BARREL, F_BALL, F_BOOM, F_BOOM2, F_MEDKIT, F_AMMO, F_KEY, F_SGUN, F_ARMOR, F_LAMP, NFRAME };
char art[NFRAME][120] = {              /* 10 rows of text -> tables() turns them into 12 columns of 5 words */
"    `##`    " "    `oo`    " "   `-MM-`   " "  `@%##%@`  " "  @`@##@`@  " "  @=====[]  " "   `%##%`   " "   `#``#`   " "   `#``#`   " "   =#``#=   ",
"    `##`    " "    `oo`    " "   `-MM-`   " "  `@%##%@`  " "  @`@##@`@  " "  @=====[]  " "   `%##%`   " "   `#`##`   " "  `#``=#    " "  =#`       ",
"    `##`    " "    `oo`    " "   `-MM-`   " "  `@%##%@`  " "  `@@`**`@  " "  `=`*WW*`  " "   `%`**`   " "   `#``#`   " "   `#``#`   " "   =#``#=   ",
"   ^`MM`^   " "   `WooW`   " " `^`WvvW`^` " " `M#WMMW#M` " " `@`#WW#`@` " " `@`WMMW`@` " " `w`@WW@`w` " "   `M``M`   " "   `M``M`   " "  `mW``Wm`  ",
"   ^`MM`^   " "   `WooW`   " " `^`WvvW`^` " " `M#WMMW#M` " " `@`#WW#`@` " " `w`WMMW`@` " "   `@WW@`w` " "   `M`MM`   " "  `M``mW`   " "  mW`       ",
" *  `MM`^   " "*@*`WooW`   " " @``W^^W`^` " " `M#WMMW#M` " "  ``#WW#`@` " "   `WMMW`@` " "   `@WW@`w` " "   `M``M`   " "   `M``M`   " "  `mW``Wm`  ",
"            " "            " "            " "            " "            " "            " "            " "    `,,`    " " `.xW%m,~.` " "`,=mMW#&%=,`",
"            " "  .======.  " "  |%%%%%%|  " "  |======|  " "  |%%%%%%|  " "  |%%%%%%|  " "  |======|  " "  |%%%%%%|  " "  |%%%%%%|  " "  `======`  ",
"            " "   `..`     " "  `*@@*`    " " `*@WW@*`   " " `@WMMW@`   " " `@WMMW@`   " " `*@WW@*`   " "  `*@@*`    " "   `''`     " "            ",
"            " "     *      " "  * `*` *   " "   `*@*`    " "  *@WWW@*   " " **WMMMW**  " "  *@WWW@*   " "   `*@*` *  " "  * `*`     " "     *      ",
" *    *   * " "   *`  *`   " " `.  `*  .` " "*  *  ` *   " "  ` *@*  ` *" " *  @`@  *  " "`   *@* `   " "  *`   *  * " " .  *`   .  " "   *    *   ",
"            " "            " "            " "            " "  .=====.   " " |#######|  " " |##`+`##|  " " |#`+++`#|  " " |##`+`##|  " " `=======`  ",
"            " "            " "            " "            " "            " "  .-----.   " "  |AMMO##|  " "  |######|  " "  |######|  " "  `======`  ",
"            " "            " "   `====`   " "   |@@@@|   " "   |=KEY|   " "   |@@@@|   " "   |####|   " "   |@@@@|   " "   `====`   " "            ",
"            " "            " "            " "            " "            " "            " "         .. " " ______/#/  " "=MMMMM##/`  " "`````````   ",
"            " "            " "            " " `##`  `##` " " `MW#``#WM` " " `WM#@@#MW` " "  `M#@@#M`  " "  `W#@@#W`  " "  `M####M`  " "   `====`   ",
"    `**`    " "    *@@*    " "    `**`    " "     ||     " "     ||     " "     ||     " "     ||     " "     ||     " "    `||`    " "   `====`   " };
const char tspr[] = { 0, F_ZOMB, F_IMP, F_BARREL, F_BALL, F_BOOM, F_MEDKIT, F_AMMO, F_KEY, F_SGUN, F_ARMOR, F_LAMP, F_DEAD };
const char tsh[]  = { 0, 7, 7, 4, 3, 6, 3, 2, 3, 3, 3, 7, 6 };         /* height (8 units) */
const char tsw[]  = { 0, 7, 7, 4, 3, 7, 4, 3, 3, 5, 4, 4, 7 };         /* width (1/8 cell) */
const char tsz[]  = { 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0 };         /* height above the floor */

/* ---- weapon in the hand, 15 x 7, pistol / pistol firing / shotgun / shotgun firing / pumping */
#define WX 33
const char *const wart[5] = {
"               " "      `_`      " "     `|#|`     " "     `|#|`     " "    `/###\\`    " "   `(@@@@@)`   " "  `/@@@@@@@\\`  ",
"     \\`*`/     " "    -*@W@*-    " "     `|*|`     " "     `|#|`     " "    `/###\\`    " "   `(@@@@@)`   " "  `/@@@@@@@\\`  ",
"      ```      " "     `|H|`     " "     `|H|`     " "    `_|H|_`    " "   `(=====)`   " "   `|MMMMM|`   " "  `/@@###@@\\`  ",
"   *\\`*@*`/*   " "  --*@WMW@*--  " "    `*@W@*`    " "    `_|H|_`    " "   `(=====)`   " "   `|MMMMM|`   " "  `/@@###@@\\`  ",
"               " "        `/H/`  " "       `/H/`   " "     `_/H/_`   " "   `(=====)`   " "  `/@@MMM|`    " " `/@@@@##@@`   " };

/* ---- wall patterns: 8 textures x 8 brightness levels. Bit 7 = inverse */
#define I(c) ((c) | 0x80)
#define W4(a, b, c, d) (a) * 257, (b) * 257, (c) * 257, (d) * 257       /* both bytes the same */
const u16 wtab[64] = {
    W4(I(' '), I(' '), I(':'), I('%')), W4('#', '+', ':', '.'),/* 0 metal */
    W4(I('.'), I('='), I('#'), I('%')), W4('%', '=', '-', '.'),/* 1 rock, brick */
    W4(I(' '), I('|'), I('H'), I('H')), W4('H', '|', ':', '.'),/* 2 computer */
    W4(I('-'), I('-'), I('='), I('=')), W4('=', '-', ':', '.'),/* 3 door */
    W4('#', '=', '=', '-'), W4('-', '-', '.', '.'),/* 4 step */
    W4('X', 'X', 'X', 'X'), W4('x', 'x', ':', '.'),/* 5 exit switch */
    W4(I('B'), I('B'), I('B'), 'B'), W4('b', 'b', ':', '.'),/* 6 blue door */
    W4(I('|'), I('|'), I('|'), I('|')), W4('|', '|', ':', '.') /* 7 joints */ };              /* 7 joints */
const int shade[16] = { 0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,6 };

/* ---- state of the game */
int px, py, pa, pz, health, armor, ammo, shells, weapon, bluekey, kills, total, over, detail, stage;
int wtime, wframe, bobx, boby, bob, hurt, fired, shotpend; unsigned now, last, dt, start; int msgtime; char msg[40]; unsigned frames, ft; int fps, showfps;
unsigned seed = 0xACE1;

/* ---- variables of the renderer. All global: the compiler puts the busiest ones into the base page */
u16 L[ROWS], R[ROWS], pf[ROWS];         /* two columns that share the words, attribute state of the rows */
u16 colp, mask, fofs; int X;
u16 rdx, rdy, ddx, ddy, sx, sy, d, pos, idx, ld, side, s, t, p, w, f; int stepx, stepy; u16 yt, yb, y1;
u16 lpos, lside;
u16 cbase[NSEC], fbase[NSEC], fpt[NSEC], mapb;
u16 zb, cd, ct, cb, zmid, zmax;         /* of the current column: distance of the wall; distance, top and bottom of the last step */ int busycol[80];      /* busycol: bit 0 = sprites, bit 1 = weapon in this column */
int sint[256];                          /* sine, 256 = 1; 256 steps per turn */
#define COS(a) sint[((a) + 64) & 255]
#define SIN(a) sint[(a) & 255]
#define MAXV 10
int vz[MAXV], vx0[MAXV], vx1[MAXV], vtop[MAXV], vbot[MAXV], vus[MAXV], vvs[MAXV], vth[MAXV]; u16 vu[MAXV], vv[MAXV], vsp[MAXV]; int vord[MAXV], nv;
int skyl[64];

int rnd(void) { seed = seed * 25173u + 13849u; return seed >> 8; }

/* v * f / 256 for v < 32768, f <= 256: a * b = (a+b)^2/4 - (a-b)^2/4 */
u16 mq(u16 v, u16 f)
{
    static u16 r; static int k;
    k = (v >> 8) - f; if (k < 0) k = -k;
    r = sq[(v >> 8) + f] - sq[k];
    v &= 255; k = v - f; if (k < 0) k = -k;
    return r + ((sq[v + f] - sq[k]) >> 8);
}
int smq(int v, int f)                   /* the same with sign */
{
    static int neg; neg = 0;
    if (v < 0) { v = -v; neg = 1; }
    if (f < 0) { f = -f; neg ^= 1; }
    v = mq(v, f); return neg ? -v : v;
}

/* ------------------------------------------------------------------ tables */
void text(int x, int y, const char *z) { vputs(x, y, z); }
void number(int x, int y, unsigned n, int w) { int c = '0'; while (w--) { vputc(x + w, y, n || c ? '0' + n % 10 : ' '); n /= 10; c = 0; } }

void tables(void)
{
    static const char q[65] = { 0,6,13,19,25,31,38,44,50,56,62,68,74,80,86,92,98,104,109,115,121,126,132,137,142,147,152,157,162,167,172,177,181,185,190,194,198,202,206,209,213,216,220,223,226,229,231,234,237,239,241,243,245,247,248,250,251,252,253,254,255,255,255,255,255 };
    static const char fp[4][11] = { "  ...::::++", ",.,;,;;%;;;", "~-~-~-~-~-~", " ..--======" };       /* from the horizon to the player */
    static const u16 oct[24] = { 49152,47753,46393,45072,43789,42542,41331,40154,39011,37900,36821,35773,34755,33765,32804,31870,30962,30081,29224,28392,27584,26799,26036,25294 };
    static char t[120]; u16 i, j, k, a, b, c;
    for (i = 0; i <= 64; i++) { k = q[i]; if (i > 60) k = 256; sint[i] = k; sint[128 - i] = k; sint[128 + i] = -k; sint[256 - i & 255] = -k; }
    sint[0] = sint[128] = 0;
    for (i = 0; i < 1024; i++) { k = 0; while (schar[k] != level[i >> 5][i & 31]) k++; map[i] = k; } mapb = wordaddr(map);
    for (i = 0, a = 0; i < 512; i++) { sq[i] = a; a += (i + 1) >> 1; }                              /* n^2/4 rounded down */
    for (i = 0; i < 384; i++) recip[i] = i < 3 ? 0x7FFF : 65535u / i;
    /* rows = 768 * 2^(-t/24), in 1/64 */
    for (i = 0; i < YN; i++) { a = oct[i % 24] >> i / 24; yup[i] = a >= 736 ? 0 : (736 - a) >> 6; ydn[i] = a >= 736 ? ROWS : (736 + a) >> 6; }
    for (i = 1, j = 0; i < 256; i++) { a = 49152u / i; while (oct[j % 24] >> j / 24 > a) j++; lg[i] = j; }
    for (k = 0; k < 3; k++) for (i = 0; i < 4; i++) for (j = 0; j < 11; j++) { b = fp[i][j]; flt[k * 44 + i * 11 + j] = k == 0 ? b << 8 : k == 1 ? b : b << 8 | b; }
    for (k = 0; k < NFRAME; k++) {
        for (i = 0; i < 120; i++) t[i] = art[k][i];
        for (i = 0; i < 12; i++) for (j = 0; j < 10; j++) { c = t[j * 12 + i]; art[k][i * 10 + j] = c == ' ' ? 0 : c == '`' ? ' ' : c == '~' ? I(' ') : c; }
    }
    for (i = 0, a = 6; i < 64; i++) { skyl[i] = a; j = rnd(); if (j & 64) { if (j & 1) { if (a < 9) a++; } else if (a > 4) a--; } }
}

/* ------------------------------------------------------------------ 3D view */
#define FILL(from, to, v) __wfill(colp + (from), (to) - (from), v);              /* the loops of the C library */
#define PATT(from, to, a) __wcopy(colp + (from), (a) + (from), (to) - (from));

/* pattern of a wall for texture tx: distance, side and light decide the brightness */
u16 wall(u16 tx, u16 sec)
{
    static u16 k;
    k = shade[idx >> 4] + side + slt[sec]; if (k > 7) k = 7;
    if (idx < 72 && (pos != lpos || side != lside) && tx < 3) tx = 7;
    return wtab[(tx << 3) + k] & mask;
}

/* one ray = one column: walks through the map from the player and fills the column from both ends */
void ray(void)
{
    static u16 g; static int k, neg;
    /* first intersections with the grid, distances perpendicular to the screen, 256 = one cell */
    neg = rdx; if (neg < 0) { ddx = recip[(u16)-neg >> 6]; stepx = -1; sx = mq(ddx, px & 255); }
    else { ddx = recip[rdx >> 6]; stepx = 1; sx = mq(ddx, 256 - (px & 255)); }
    neg = rdy; if (neg < 0) { ddy = recip[(u16)-neg >> 6]; stepy = -32; sy = mq(ddy, py & 255); }
    else { ddy = recip[rdy >> 6]; stepy = 32; sy = mq(ddy, 256 - (py & 255)); }
    pos = mapb + ((u16)py >> 8) * 32 + ((u16)px >> 8); s = peek(pos);
    yt = msgtime ? 1 : 0; yb = ROWS; cd = 0xFFFF;
    while (1) {
        while (1) {                     /* from cell to cell until the sector changes */
            if (sx < sy) { sx += ddx; if ((t = peek(pos += stepx)) != s) { d = sx - ddx; side = 0; break; } }
            else { sy += ddy; if ((t = peek(pos += stepy)) != s) { d = sy - ddy; side = 1; break; } }
        }
        idx = d >> 4; if (idx > 255) idx = 255; ld = lg[idx];
        /* ceiling and floor of the sector the ray leaves */
        y1 = peek(cbase[s] + ld);
        if (y1 > yt) {
            if (y1 > yb) y1 = yb;
            if (s == S_YARD) {          /* sky with mountains, they turn with the player */
                g = skyl[(pa + (X >> 1) + 128) >> 1 & 63]; if (g < yt) g = yt; if (g > y1) g = y1;
                FILL(yt, g, 0x2020 & mask)
                if (g < y1) { FILL(g, y1, 0x3A3A & mask) poke(colp + g, 0x5E5E & mask); }
            } else FILL(yt, y1, 0x2020 & mask)
            yt = y1;
        }
        y1 = peek(fbase[s] + ld);
        if (y1 < yb) { if (y1 < yt) y1 = yt; PATT(y1, yb, fpt[s] + fofs) yb = y1; }
        if (yt >= yb) break;
        if (t < NSOLID) { g = wall(t == S_EXIT ? 5 : stx[t], s); FILL(yt, yb, g) break; }
        /* parts of the wall above and below the opening */
        k = 0;
        y1 = peek(cbase[t] + ld);
        if (y1 > yt) { if (y1 > yb) y1 = yb; g = t == S_DD ? 6 : stx[t]; if (t != S_YARD) { g = wall(g, s); FILL(yt, y1, g) } else { FILL(yt, y1, 0x2020 & mask) } yt = y1; k = 1; }
        y1 = peek(fbase[t] + ld);
        if (y1 < yb) { if (y1 < yt) y1 = yt; g = wall(stx[t], s); FILL(y1, yb, g) yb = y1; k = 1; }
        lpos = pos;
        if (yt >= yb) break;
        if (k) { cd = d; ct = yt; cb = yb; }
        s = t;
    }
    lpos = pos; lside = side; zb = d; if (d > zmax) zmax = d; if (X == 40) zmid = d;
}

/* sprites in this column, far ones first */
void sprites(void)
{
    static u16 i, n, y, b, v, q, c, vs, z;
    for (n = 0; n != nv; n++) {
        i = vord[n];
        if (X < vx0[i] || X >= vx1[i]) continue;
        q = vu[i] >> 8; q = vsp[i] + (q << 2) + q; vu[i] += vus[i];
        z = vz[i]; if (z >= zb) continue;
        y = vtop[i]; b = vbot[i]; v = vv[i]; vs = vvs[i]; c = msgtime ? 1 : 0;
        if (z > cd) { if (b > cb) b = cb; c = ct; }
        while (y < c) { y++; v += vs; }
        for (; y < b; y++) { c = peek(q + (v >> 9)); if (v & 256) c &= 255; else c >>= 8; if (c) poke(colp + y, (c << 8 | c) & mask); v += vs; }
    }
}
void hand(void)                         /* weapon */
{
    static int y, k, m; static const char *q; static u16 c;
    k = X - WX - bobx; if (k < 0 || k >= 15) return;
    q = wart[wframe] + k; y = ROWS - 7 + boby;
    for (m = 0; m < 7 && y < ROWS; m++) { c = *q; q += 15; if (c != ' ') { if (c == '`') c = ' '; poke(colp + y, (c << 8 | c) & mask); } y++; }
}

/* the pair has a change of the attribute: the attribute character takes the place of the cell */
void edge(int y)
{
    static u16 st, h, l;
    st = pf[y]; h = w & 0x7F00; l = w & 0x7F;
    if (f & 0x8000) { if (!st) h = 0x9000; if (!(f & 0x80)) l = 0x80; }
    else { if (st) h = 0x8000; if (f & 0x80) l = 0x90; }
    pf[y] = f & 0x80 ? 0x8080 : 0; poke(p + y * 40, h | l);
}
#define ROW(n) w = L[n] | R[n]; f = w & 0x8080; if (f == pf[n]) poke(p + n * 40, w & 0x7F7F); else edge(n);
void first(void)                        /* the leftmost pair: every row starts with its attribute */
{
    static u16 n; for (n = msgtime ? 1 : 0; n < ROWS; n++) { w = L[n] | R[n]; pf[n] = w & 0x80 ? 0x8080 : 0; poke(p + n * 40, w & 0x7F | (w & 0x80 ? 0x9000 : 0x8000)); }
}

/* where the rows of a surface h above the eye start: index = log(distance) + 96 - log(h) */
u16 level_of(int h)
{
    if (!h) h = 1;
    if (h > 16) h = 16; if (h < -16) h = -16;
    return h > 0 ? wordaddr(yup) + 96 - lg[h] : wordaddr(ydn) + 96 - lg[-h];
}
void view(void)
{
    static int c, sn, k; static u16 ax, ay, dx, dy;
    c = COS(pa); sn = SIN(pa); k = pz + 5;
    for (p = 0; p < NSEC; p++) {
        cbase[p] = level_of(scl[p] - k); fbase[p] = level_of(sfl[p] - k); fpt[p] = wordaddr(flt) + sfp[p] * 11 - 11;
    }
    /* direction of the leftmost ray and step from column to column, 16384 = 1 */
    ax = c * 64 + sn * 64; ay = sn * 64 - c * 64; dx = -(sn * 8 / 5); dy = c * 8 / 5;
    if (detail) { dx += dx; dy += dy; mask = 0xFFFF; fofs = 88; colp = wordaddr(L); for (k = 0; k < ROWS; k++) R[k] = 0; }
    lpos = 0; zmax = 0;
    for (X = 0; X < 80; X++) {
        if (!detail) { colp = wordaddr(L); mask = 0xFF00; fofs = 0; }
        rdx = ax; rdy = ay; ray(); if (busycol[X]) { if (busycol[X] & 1) sprites(); if (busycol[X] & 2) hand(); }
        ax += dx; ay += dy;
        if (!detail) { X++; colp = wordaddr(R); mask = 0xFF; fofs = 44; rdx = ax; rdy = ay; ray(); if (busycol[X]) { if (busycol[X] & 1) sprites(); if (busycol[X] & 2) hand(); } ax += dx; ay += dy; }
        else { for (k = 0; k < nv; k++) if (X + 1 >= vx0[k] && X + 1 < vx1[k]) vu[k] += vus[k]; X++; }
        p = SCR + ((u16)X >> 1);
        if (X == 1) {
            first();
        } else {
            if (!msgtime) { ROW(0) }
            ROW(1) ROW(2) ROW(3) ROW(4) ROW(5) ROW(6) ROW(7) ROW(8) ROW(9) ROW(10) ROW(11)
            ROW(12) ROW(13) ROW(14) ROW(15) ROW(16) ROW(17) ROW(18) ROW(19) ROW(20) ROW(21)
        }
    }
}

/* things -> sprites on the screen */
void project(void)
{
    static int i, j, k, z, x, c, sn, h, wd, bot, fr, ty_, a;
    nv = 0; c = COS(pa); sn = SIN(pa); for (i = 0; i < 80; i++) busycol[i] = i >= WX - 1 && i < WX + 16 ? 2 : 0;
    for (i = 0; i < nt; i++) {
        ty_ = tt[i]; if (!ty_) continue;
        x = tx[i] - px; k = ty[i] - py;
        z = smq(x, c) + smq(k, sn);
        if (z < 90 || (u16)z > zmax + 256 || z > 4000) continue;
        x = smq(k, c) - smq(x, sn); a = x < 0 ? -x : x;
        if (a > z + 128 || nv == MAXV) continue;
        /* column = 40 + 40 * side / depth */
        h = (u16)((u16)(a >> 1) * 20) / ((u16)z >> 2);
        x = smq(ty[i] - py, c) < smq(tx[i] - px, sn) ? 40 - h : 40 + h;
        fr = tspr[ty_];
        if (ty_ == T_ZOMBIE || ty_ == T_IMP) { if (tst[i] == AIM) fr += 2; else if (tst[i] == WALK && ttm[i] & 8) fr++; }
        if (ty_ == T_BOOM && ttm[i] < 12) fr++;
        j = peek(mapb + ((u16)ty[i] >> 8) * 32 + ((u16)tx[i] >> 8));
        k = pz + 5 - sfl[j] - tsz[ty_];                         /* eye above the feet */
        h = (u16)(tsh[ty_] * 768) / (u16)z; wd = (u16)(tsw[ty_] * 1280u) / (u16)z; if (h < 1) h = 1; if (wd < 1) wd = 1;
        bot = k >= 0 ? 11 + (int)((u16)(k * 768 + (z >> 1)) / (u16)z) : 11 - (int)((u16)(-k * 768) / (u16)z);
        if (tst[i] == PAIN) x++;
        vz[nv] = z; vth[nv] = i; vx0[nv] = x - (wd >> 1); vx1[nv] = vx0[nv] + wd; vbot[nv] = bot; vtop[nv] = bot - h;
        if (vx1[nv] <= 0 || vx0[nv] >= 80) continue;
        vus[nv] = 3071u / (u16)wd; vvs[nv] = 2559u / (u16)h; vsp[nv] = wordaddr(art) + fr * 60; vu[nv] = 0;
        if (vx0[nv] < 0) vu[nv] = -vx0[nv] * vus[nv];
        for (j = vx0[nv] < 0 ? 0 : vx0[nv]; j < 80 && j < vx1[nv]; j++) busycol[j] |= 1;
        vv[nv] = 0; if (vtop[nv] < 0) { vv[nv] = -vtop[nv] * vvs[nv]; vtop[nv] = 0; }
        if (vbot[nv] <= 0) continue; if (vbot[nv] > ROWS) vbot[nv] = ROWS;
        for (j = nv; j > 0 && vz[vord[j - 1]] < z; j--) vord[j] = vord[j - 1];
        vord[j] = nv++;
    }
}

/* ------------------------------------------------------------------ status bar */
int hh = -1, ha, hm, hw, hk, hf, hx;
void bar(void)
{
    static const char *const eyes[] = { "( o o )", "(o o  )", "(  o o)", "( > < )", "( x x )" }, *const mouth[] = { "`\\_=_/'", "`\\_-_/'", "`\\_~_/'", "`\\_O_/'" };
    int a = weapon ? shells : ammo, fc, m;
    if (hh < 0) {
        fillwords(SCR + 22 * 40, 120, 0x2020);
        vputc(0, 22, 0x90); vputc(0, 23, 0x90); vputc(0, 24, 0x90); vputc(79, 24, 0x80);
        text(3, 24, "AMMO"); text(13, 24, "HEALTH"); text(26, 24, "ARMS"); text(49, 24, "ARMOR"); text(60, 24, "KEYS"); text(69, 24, "KILLS");
        for (m = 22; m < 25; m++) { vputc(36, m, 0x80); vputc(46, m, 0x90); vputc(10, m, '|'); vputc(23, m, '|'); vputc(33, m, '|'); vputc(57, m, '|'); vputc(66, m, '|'); }
        text(38, 22, ".-###-."); hf = -1; ha = hm = hw = hk = hx = -1; hh = 0; m = -1;
    } else m = hh;
    if (a != hm) { number(4, 23, hm = a, 3); }
    if (health != m) { number(14, 23, hh = health, 3); vputc(17, 23, '%'); }
    if (armor != ha) { number(49, 23, ha = armor, 3); vputc(52, 23, '%'); }
    m = weapon + (shells || weapon ? 2 : 0); if (m != hw) { hw = m; text(26, 23, m & 2 ? "2  3" : "2   "); text(26, 22, m & 1 ? "   v" : "v   "); }
    if (bluekey != hk) { hk = bluekey; text(60, 23, hk ? "BLUE" : " -- "); }
    if (kills != hx) { number(68, 23, hx = kills, 2); vputc(70, 23, '/'); number(71, 23, total, 2); }
    fc = health <= 0 ? 4 : hurt ? 3 : (now >> 6 & 7) == 3 ? 1 : (now >> 6 & 7) == 6 ? 2 : 0;
    m = fc * 4 + (health <= 0 || hurt ? 3 : health < 35 ? 2 : health < 70 ? 1 : 0);
    if (m != hf) { hf = m; text(38, 23, eyes[fc]); text(38, 24, mouth[m & 3]); }
}
void say(const char *z) { int i; for (i = 0; i < 40; i++) poke(SCR + i, 0x2020); vputc(0, 0, 0x80); strcpy(msg, z); text(2, 0, msg); msgtime = 100; }

/* ------------------------------------------------------------------ game */
int sector(int x, int y) { return peek(mapb + ((u16)y >> 8) * 32 + ((u16)x >> 8)); }
/* can someone who stands at height z enter this place? */
int walkable(int x, int y, int z)
{
    int k = sector(x, y), h; if (k < NSOLID) return 0;
    h = sfl[k]; if (h - z > 3) return 0; if (h < z) h = z;
    return scl[k] - h >= 6;
}
int blocked(int x, int y, int self)     /* solid things */
{
    int i, a;
    for (i = 0; i < nt; i++) if (i != self && tt[i] >= T_ZOMBIE && tt[i] <= T_BARREL) {
        a = tx[i] - x; if (a < 0) a = -a; if (a > 110) continue;
        a = ty[i] - y; if (a < 0) a = -a; if (a > 110) continue; return 1;
    }
    return 0;
}
int room(int x, int y, int z) { return walkable(x - 60, y - 60, z) && walkable(x + 60, y - 60, z) && walkable(x - 60, y + 60, z) && walkable(x + 60, y + 60, z); }
void go(int dx, int dy)                 /* slides along walls */
{
    if (room(px + dx, py, pz) && !blocked(px + dx, py, -1)) px += dx;
    if (room(px, py + dy, pz) && !blocked(px, py + dy, -1)) py += dy;
}
/* free line between two places? Also delivers the direction in vx, vy */
int vx, vy;
int sees(int x, int y)
{
    int dx = px - x, dy = py - y, n = 1, k;
    while (dx > 100 || dx < -100 || dy > 100 || dy < -100) { dx /= 2; dy /= 2; n += n; }
    vx = dx; vy = dy;
    while (--n > 0) { x += dx; y += dy; k = sector(x, y); if (k < NSOLID || scl[k] - sfl[k] < 4) return 0; }
    return 1;
}
int thing(int type, int x, int y)
{
    int i; for (i = 0; i < nt; i++) if (!tt[i]) break;
    if (i == nt) { if (nt == MAXT) return -1; nt++; }
    tt[i] = type; tx[i] = x; ty[i] = y; tst[i] = 0; ttm[i] = 0; thp[i] = type == T_IMP ? 60 : type == T_ZOMBIE ? 20 : type == T_BARREL ? 15 : 0; return i;
}
void damage(int n)
{
    int k; if (health <= 0) return;
    if (armor) { k = n / 3; if (k > armor) k = armor; armor -= k; n -= k; }
    health -= n; hurt = 20; if (health < 0) health = 0; beep();
}
int dist(int i) { int a = tx[i] - px, b = ty[i] - py; if (a < 0) a = -a; if (b < 0) b = -b; return a > b ? a + (b >> 1) : b + (a >> 1); }
void hit(int i, int n)
{
    int k, a, b;
    if (tt[i] < T_ZOMBIE || tt[i] > T_BARREL) return;
    thp[i] -= n;
    if (thp[i] > 0) { if (tt[i] != T_BARREL && rnd() < 170) { tst[i] = PAIN; ttm[i] = 15; } else if (tst[i] == IDLE) tst[i] = WALK; return; }
    if (tt[i] == T_BARREL) {
        tt[i] = T_BOOM; ttm[i] = 25; beep();
        for (k = 0; k < nt; k++) if (k != i && tt[k] >= T_ZOMBIE && tt[k] <= T_BARREL) {
            a = tx[k] - tx[i]; if (a < 0) a = -a; b = ty[k] - ty[i]; if (b < 0) b = -b;
            if (a < 450 && b < 450 && stage < 6) { stage++; hit(k, 70); stage--; }
        }
        k = dist(i); if (k < 500) damage((500 - k) >> 3);
    } else {
        kills++; if (tt[i] == T_ZOMBIE && rnd() < 160) { k = thing(T_AMMO, tx[i], ty[i]); }
        tt[i] = T_CORPSE; tst[i] = DYING;
    }
}
void shoot(void)
{
    int n, i, h = 0;
    if (wtime) return;
    if (weapon ? !shells : !ammo) { if (!weapon && shells) weapon = 1; else if (weapon && ammo) weapon = 0; else say("No ammo!"); wtime = 10; return; }
    if (weapon) { shells--; wtime = 45; } else { ammo--; wtime = 18; }
    wframe = weapon ? 3 : 1; beep(); fired = 1;
    for (n = nv - 1; n >= 0; n--) {     /* nearest first */
        i = vord[n]; if (tt[vth[i]] < T_ZOMBIE || tt[vth[i]] > T_BARREL) continue;
        if (vx0[i] <= 41 && vx1[i] >= 39 && (u16)vz[i] < zmid) { h = weapon ? (vz[i] < 900 ? 50 : 25) + (rnd() & 31) : 8 + (rnd() & 7); hit(vth[i], h); break; }
    }
}
void use(void)
{
    int k, x = px, y = py, n;
    for (n = 0; n < 3; n++) {
        x += COS(pa) >> 1; y += SIN(pa) >> 1; k = sector(x, y);
        if (k == S_EXIT) { over = 2; return; }
        if (k >= S_DA) {
            if (k == S_DD && !bluekey) { say("You need a blue key to open this door"); beep(); return; }
            k -= S_DA; if (dst[k] == 0 || dst[k] == 3) { dst[k] = 1; beep(); } return;
        }
        if (k < NSOLID) return;
    }
}
int busy(int k)                         /* someone in the doorway? */
{
    int i; if (sector(px + 60, py) == k || sector(px - 60, py) == k || sector(px, py + 60) == k || sector(px, py - 60) == k) return 1;
    for (i = 0; i < nt; i++) if (tt[i] && sector(tx[i], ty[i]) == k) return 1; return 0;
}
int lift = 1, lifttm;
void world(void)                        /* doors, lift, light */
{
    int i, k, n = (dt + 3) >> 2; if (n > 3) n = 3; if (n < 1) n = 1;
    for (i = 0; i < DOORS; i++) {
        k = S_DA + i;
        if (dst[i] == 1) { scl[k] += n; if (scl[k] >= sfl[k] + 8) { scl[k] = sfl[k] + 8; dst[i] = 2; dtm[i] = 200; } }
        else if (dst[i] == 2) { dtm[i] -= dt; if (dtm[i] < 0) { if (busy(k)) dtm[i] = 50; else dst[i] = 3; } }
        else if (dst[i] == 3) { if (busy(k)) dst[i] = 1; else { scl[k] -= n; if (scl[k] <= sfl[k]) { scl[k] = sfl[k]; dst[i] = 0; } } }
    }
    lifttm -= dt;
    if (lifttm < 0) { sfl[S_LIFT] += lift; if (sfl[S_LIFT] >= 8) { lift = -1; lifttm = 150; } else if (sfl[S_LIFT] <= 2) { lift = 1; lifttm = 150; } }
    slt[S_DARK] = rnd() < 50 ? 0 : 2;
}
void monsters(void)
{
    static int turn; int i, k, x, y, m, z;
    turn++;
    for (i = 0; i < nt; i++) switch (tt[i]) {
    case T_BOOM: ttm[i] -= dt; if (ttm[i] <= 0) tt[i] = T_NONE; break;
    case T_BALL:
        for (k = dt; k > 0 && tt[i] == T_BALL; k -= 5) {
            tx[i] += tvx[i]; ty[i] += tvy[i]; m = sector(tx[i], ty[i]);
            if (m < NSOLID || scl[m] - sfl[m] < 4) { tt[i] = T_BOOM; ttm[i] = 12; }
            else if (dist(i) < 110) { tt[i] = T_NONE; damage(6 + (rnd() & 7)); }
        }
        break;
    case T_ZOMBIE: case T_IMP:
        if (tst[i] == IDLE) { if ((fired && dist(i) < 2000 || ((i + turn) & 7) == 0 && dist(i) < 3000) && sees(tx[i], ty[i])) { tst[i] = WALK; ttm[i] = 60; } break; }
        ttm[i] -= dt;
        if (tst[i] == PAIN) { if (ttm[i] <= 0) { tst[i] = WALK; ttm[i] = 40; } break; }
        if (tst[i] == AIM) {
            if (ttm[i] > 0) break;
            tst[i] = WALK; ttm[i] = 50 + (rnd() & 127); if (!sees(tx[i], ty[i])) break;
            if (tt[i] == T_ZOMBIE) { if (rnd() < 150) damage(3 + (rnd() & 7)); else beep(); }
            else if (dist(i) < 320) damage(8 + (rnd() & 7));
            else { k = thing(T_BALL, tx[i] + vx, ty[i] + vy); if (k >= 0) { tvx[k] = vx * 3 / 4; tvy[k] = vy * 3 / 4; } beep(); }
            break;
        }
        k = dist(i);
        if (ttm[i] <= 0) { if (k < 2600 && sees(tx[i], ty[i])) { tst[i] = AIM; ttm[i] = 22; break; } ttm[i] = 40 + (rnd() & 63); tvx[i] = rnd() & 3; }
        if (k < 300) break;
        m = dt * 5; if (m > 80) m = 80; z = sfl[sector(tx[i], ty[i])];
        x = tx[i]; y = ty[i];                                    /* towards the player, sometimes sideways */
        if (px - x > 40) x += m; else if (x - px > 40) x -= m; if (tvx[i] == 1) x = tx[i] * 2 - x;
        if (room(x, y, z) && !blocked(x, y, i)) tx[i] = x; else tvx[i] = 2;
        if (py - y > 40) y += m; else if (y - py > 40) y -= m; if (tvx[i] == 2) y = ty[i] * 2 - y;
        if (room(tx[i], y, z) && !blocked(tx[i], y, i)) ty[i] = y; else tvx[i] = rnd() & 3;
        break;
    case T_MEDKIT: case T_AMMO: case T_KEY: case T_SHOTGUN: case T_ARMOR:
        k = dist(i); if (k > 130 || sfl[sector(tx[i], ty[i])] > pz + 2) break;
        switch (tt[i]) {
        case T_MEDKIT: if (health >= 100) continue; health += 25; if (health > 100) health = 100; say("Picked up a medikit"); break;
        case T_AMMO: ammo += 12; if (shells || weapon) shells += 4; say("Picked up some ammo"); break;
        case T_KEY: bluekey = 1; say("Picked up a blue keycard"); break;
        case T_SHOTGUN: shells += 8; weapon = 1; say("You got the shotgun!"); break;
        case T_ARMOR: armor = 100; say("Picked up the armor"); break;
        }
        tt[i] = T_NONE; beep(); break;
    }
    fired = 0;
}
void newgame(void)
{
    int i;
    nt = 0; total = 0; kills = 0;
    for (i = 0; things[i]; i += 3) { thing(things[i], things[i + 1] * 256 + 128, things[i + 2] * 256 + 128); if (things[i] <= T_IMP) total++; }
    for (i = 0; i < DOORS; i++) { dst[i] = 0; scl[S_DA + i] = sfl[S_DA + i]; }
    px = 3 * 256; py = 26 * 256 + 128; pa = 0; pz = 2; health = 100; armor = 0; ammo = 50; shells = 0; weapon = 0; bluekey = 0; over = 0; hurt = 0; wtime = 0; wframe = 0; stage = 0;
    msgtime = 0; hh = -1; last = start = ticks(); cls(); gotoxy(120, 24);
    say("E1M1: HANGAR 64    find the blue key"); zmax = 4000;
}
void automap(void)
{
    int x, y, k, c, oy = ((u16)py >> 8) - 12; if (oy < 0) oy = 0; if (oy > 7) oy = 7;
    cls(); text(68, 1, "AUTOMAP"); text(67, 3, "@ you"); text(67, 4, "= door"); text(67, 5, "B blue door"); text(67, 6, "X exit"); text(67, 7, "~ nukage"); text(67, 23, "Any key");
    for (y = 0; y < 25; y++) for (x = 0; x < 32; x++) {
        k = sector(x * 256, (y + oy) * 256); c = k == S_EXIT ? 'X' : k == S_DD ? 'B' : k < NSOLID ? '#' : k >= S_DA ? '=' : k == S_NUKE ? '~' : k == S_WIN1 || k == S_WIN2 ? ':' : ' ';
        if (k == S_WALL || k == S_BRICK || k == S_TECH) c = 0x7F;
        vputc(x * 2, y, c); vputc(x * 2 + 1, y, c);
    }
    x = (u16)px >> 7; y = ((u16)py >> 8) - oy; vputc(x, y, '@');
    k = (pa + 32) >> 6 & 3; vputc(x + (k == 0) - (k == 2), y + (k == 1) - (k == 3), ">v<^"[k]);
    while (!kbhit()) if (brk()) break; getch(); hh = -1; cls(); gotoxy(120, 24); last = ticks();
}

/* ------------------------------------------------------------------ title */
char page[16][50] = {                   /* overwritten by the table recip */
"     ######      ####      ####    ##      ##     ",
"     ##   ##   ##    ##  ##    ##  ###    ###     ",
"     ##    ##  ##    ##  ##    ##  ####  ####     ",
"     ##    ##  ##    ##  ##    ##  ## #### ##     ",
"     ##    ##  ##    ##  ##    ##  ##  ##  ##     ",
"     ##    ##  ##    ##  ##    ##  ##  ##  ##     ",
"     ##   ##    ##  ##    ##  ##   ##      ##     ",
"     ######       ##        ##     #        #     ",
"                                                  ",
"  HP 64100A edition    6.25 MHz, 64 KB, no MUL    ",
"                                                  ",
"Arrows move, turn   SPACE fire      E  open, use  ",
"Z X    sideways     1 2   weapon    M  map        ",
"SHIFT  run          D     detail    Q  quit       ",
"                                                  ",
"              Press any key to start              " };
void solid(int x, int y, int n) { vputc(x, y, INVERSE); while (--n > 0) vputc(++x, y, ' '); vputc(++x, y, NORMAL); }
void title(void)
{
    static int x, y, n;
    cls(); gotoxy(120, 24);
    for (y = 0; y < 16; y++) for (x = 0; x < 50; x++) {
        if (page[y][x] != '#') { if (page[y][x] != ' ') vputc(15 + x, 3 + y, page[y][x]); continue; }
        n = 0; while (x < 50 && page[y][x] == '#') { n++; x++; } solid(15 + x - n, 3 + y, n); x--;
    }
}
int main(void)
{
    int k, v, c, sn, m, h, moved, oldk = 0;
    title(); tables();
    while (kbhit()) getch();
    k = getch(); seed ^= ticks(); if (k == 'q' || k == 'Q' || k == 3) { cls(); return 0; }
    newgame();
    while (1) {
        now = ticks(); dt = now - last; last = now; if (dt > 30) dt = 30; if (!dt) dt = 1;
        while (kbhit()) {
            k = getch() | 32;
            if (k == 'q' || k == 35) { cls(); return 0; }
            if (k == 'd') { detail = !detail; say(detail ? "Low detail" : "High detail"); }
            if (k == 'm') automap();
            if (k == 'f') { showfps = !showfps; text(74, 24, "    "); }
            if (k == '1') weapon = 0; if (k == '2' && shells) weapon = 1;
            if (health <= 0 && (k == ' ' || k == 'e')) newgame();
            if (k == 'e' || k == 45) use(); if (k == ' ' && health > 0) shoot();
        }
        gotoxy(120, 24);
        if (health > 0) {
            c = COS(pa); sn = SIN(pa); m = dt * (keydown(64) || keydown(124) ? 20 : 12); if (m > 250) m = 250; moved = 0;
            v = (keydown(KD_UP) ? 1 : 0) - (keydown(KD_DOWN) ? 1 : 0); h = (keydown(107 - 24) ? 1 : 0) - (keydown(82) ? 1 : 0);
            k = 1; if (m > 120) { k = 2; m >>= 1; }             /* two short steps, so that nothing is skipped */
            while (k--) { if (v) go(smq(m, v > 0 ? c : -c), smq(m, v > 0 ? sn : -sn)); if (h) go(smq(m, h > 0 ? -sn : sn), smq(m, h > 0 ? c : -c)); }
            moved = v || h;
            v = (keydown(KD_RIGHT) ? 1 : 0) - (keydown(KD_LEFT) ? 1 : 0);
            if (v) { k = oldk ? dt + (dt >> 1) : 5; if (k > 20) k = 20; pa = (pa + (v > 0 ? k : -k)) & 255; } oldk = v;
            if (keydown(KD_SPACE)) shoot();
            if (moved) { bob++; bobx = (bob & 3) == 1 ? 1 : (bob & 3) == 3 ? -1 : 0; boby = bob & 1; } else { bobx = boby = 0; }
            k = sfl[sector(px, py)]; if (pz < k) pz++; else if (pz > k) { pz -= 2; if (pz < k) pz = k; }
            if (sector(px, py) == S_NUKE && pz == 0 && (now & 0x30) == 0x30 && !hurt) damage(5);
        } else { if (pz > sfl[sector(px, py)] - 3) pz--; if (!msgtime) say("You died. Press SPACE to try again"); boby = 5; }
        world(); monsters(); project(); view(); bar();
        frames++; if (now - ft >= 100) { fps = frames * 500 / (now - ft); ft = now; frames = 0; if (showfps) { number(74, 24, fps / 10, 2); vputc(76, 24, '.'); vputc(77, 24, '0' + fps % 10); } }
        if (hurt) { hurt -= dt; if (hurt < 0) hurt = 0; }
        if (wtime) { wtime -= dt; if (wtime <= 0) { wtime = 0; } wframe = weapon ? (wtime > 12 && wtime < 34 ? 4 : 2) : 0; } else wframe = weapon ? 2 : 0;
        if (msgtime) { msgtime -= dt; if (msgtime < 0) msgtime = 0; }
        if (over == 2) {
            cls(); solid(18, 5, 43);
            text(30, 3, "HANGAR 64  finished"); sn = (now - start) / 50;
            text(27, 8, "Kills"); number(45, 8, kills, 2); text(47, 8, " of"); number(51, 8, total, 2);
            text(27, 10, "Time"); number(45, 10, sn / 60, 2); vputc(47, 10, ':'); vputc(48, 10, '0' + sn % 60 / 10); vputc(49, 10, '0' + sn % 10);
            text(27, 12, "Health"); number(44, 12, health, 3); vputc(47, 12, '%');
            text(23, 16, "Yes. The HP 64100A can run DOOM."); text(24, 20, "SPACE = play again    Q = quit");
            while (kbhit()) getch(); do k = getch() | 32; while (k != ' ' && k != 'q' && k != 35); if (k != ' ') { cls(); return 0; } newgame();
        }
    }
}
