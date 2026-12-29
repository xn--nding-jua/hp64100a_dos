/* QUARRY - break the rock with a blasting ball and a mine cart. HP 64100A, DOS/64, 80 x 25 text
 *
 *   hcc quarry.c          LEFT RIGHT (or Z X) move   SPACE launch   P pause   S sound   Q quit
 *
 * Every rock is 6 cells = 3 screen words wide. Solid rocks are inverse areas, their attribute cells are the joints.
 * The picture without the moving things is kept in back[] and changes only when a rock is hit.
 */
#include "screen.inc"

#define COLS 10
#define ROWS 12                         /* rows of rock, the first one is screen row TOP */
#define TOP 3
#define X0 2                            /* the shaft: columns 2 to 61, rows 1 to 24 */
#define X1 61
#define CARTY 22
#define BALLS 3
#define ITEMS 4

/* kinds of rock */
enum { NONE, SOIL, STONE, ORE, CRYSTAL, TNT, BEDROCK };
const char code[] = " :#%*!X";
const char *const face[7] = { "      ", " .::. ", "      ", "%%%%%%", "/\\/\\/\\", " !TNT!", "XXXXXX" };
const int worth[7] = { 0, 10, 20, 40, 50, 30, 0 };

/* . = nothing  : = soil  # = stone (2 hits)  % = ore (3 hits)  * = crystal, drops something  ! = TNT  X = bedrock */
#define LEVELS 8
const char *const plan[LEVELS][9] = {
  { "Topsoil",      "::::::::::", "::*::::*::", "::::!!::::", "##########", "....::....", 0, 0, 0 },
  { "Geode",        "...####...", ".##::::##.", "##:****:##", "#::*!!*::#", "##:****:##", ".##::::##.", "...####...", 0 },
  { "Stalactites",  "##########", "#:#::#:#:#", "#.#:*#.#.#", "#.#.:#.*.#", "*.:..#...:", ".....*....", ".....:....", 0 },
  { "Coal seam",    "%%:::::...", ":%%%::::..", ":::%%%!:::", "..:::%%%::", "...:*::%%%", "X........X", 0, 0 },
  { "Old shaft",    "#::X..X::#", "#*:X..X:*#", "#::X!!X::#", "#::X..X::#", "#!:#..#:!#", "#::#**#::#", 0, 0 },
  { "Fossil",       "...:##:...", "#..#%%#..:", "##:%*%%#.#", ":##%%%%%##", "##:%%%%#.#", "#..#%%#..:", "...:!!:...", 0 },
  { "Powder store", "X!X!XX!X!X", ".:.:..:.:.", "*#!#**#!#*", "##########", "::!::::!::", "..X....X..", 0, 0 },
  { "Mother lode",  "%%%%%%%%%%", "%*:*!!*:*%", "%:##**##:%", "%:#*!!*#:%", "%:##**##:%", "%*:*!!*:*%", "%%%%..%%%%", "....XX...." } };

/* directions after the cart: distance from its middle -> speed in 1/256 cells per tick. Cells are higher than wide */
const int dvx[5] = { 20, 45, 72, 95, 112 }, dvy[5] = { 74, 69, 61, 52, 42 };
const char names[] = "WSDMN+";          /* wide, slow, drill, more balls, net, cart */
const char *const about[6] = { "WIDE CART", "SLOW     ", "DRILL    ", "3 BALLS  ", "NET      ", "1 CART   " };

int rock[ROWS][COLS], hits[ROWS][COLS];
int bx[BALLS], by[BALLS], vx[BALLS], vy[BALLS], on[BALLS];      /* 1/256 cells; on: 0 no, 1 flying, 2 on the cart */
int ix[ITEMS], iy[ITEMS], ik[ITEMS];    /* falling, iy in 1/16 rows, 0 = free */
int cart, len, carts, level, left, fast, widet, drillt, slowt, net, quit, dt, showfps, fps, stuck; u16 score, best, now, last, frames, fpst, speedt;
int fuse[ROWS][COLS], burning;          /* TNT neighbours explode a little later: chain reaction */

int dice(int n) { return rnd() % n; }
void points(int n) { if (score < 65000u) score += n; if (score > best) best = score; }

void drawrock(int r, int c)             /* into the background */
{
    int k = rock[r][c], x = X0 + c * 6, y = TOP + r; target = backw;
    text(x, y, face[k]);
    if (k == STONE) { solid(x, x + 5, y); if (hits[r][c] == 1) text(x + 1, y, ".\\/ "); }
    if (k == ORE) { if (hits[r][c] == 2) text(x, y, "%% %%%"); if (hits[r][c] == 1) text(x, y, "% . %%"); }
    target = bufw;
}
void panel(void)
{
    target = backw; number(70, 5, score, 5); number(70, 8, best, 5); number(73, 11, level, 2); number(74, 14, carts, 1); target = bufw;
}
void newlevel(void)
{
    int r, c, k; const char *const *p = plan[(level - 1) % LEVELS]; const char *s;
    target = backw; clear();
    solid(X0 - 2, X1 + 2, 0); text(5, 0, p[0]);
    for (r = 1; r < 25; r++) { cell(0, r, '#'); cell(1, r, '|'); cell(62, r, '|'); cell(63, r, '#'); }
    text(68, 1, "Q U A R R Y"); text(68, 4, "SCORE"); text(68, 7, "BEST"); text(68, 10, "LEVEL"); text(68, 13, "CARTS");
    text(66, 22, "P pause"); text(66, 23, "S sound"); text(66, 24, "Q quit");
    for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) rock[r][c] = fuse[r][c] = 0;
    left = 0; burning = 0; net = 0;
    for (r = 0; r < 8 && (s = p[r + 1]); r++) for (c = 0; c < COLS; c++) {
        for (k = 1; k < 7 && code[k] != s[c]; k++) ; if (k == 7) continue;
        rock[r][c] = k; hits[r][c] = k == STONE ? 2 : k == ORE ? 3 : 1; if (k != BEDROCK) left++; drawrock(r, c);
    }
    panel();
}
void ready(void)                        /* new ball on the cart */
{
    int i; for (i = 0; i < BALLS; i++) on[i] = 0; for (i = 0; i < ITEMS; i++) iy[i] = 0;
    on[0] = 2; len = 9; widet = drillt = slowt = 0; fast = level > 6 ? 6 : level - 1; speedt = now; stuck = 0;
}
void release(int x, int y)              /* a crystal sets something free */
{
    int i; for (i = 0; i < ITEMS; i++) if (!iy[i]) { ix[i] = x; iy[i] = y << 4; ik[i] = dice(16) ? dice(5) : 5; return; }
}
void breakrock(int r, int c)
{
    int k = rock[r][c], a, b; if (!k || k == BEDROCK && !fuse[r][c]) return;
    rock[r][c] = 0; if (k != BEDROCK) left--; points(worth[k]); drawrock(r, c); fuse[r][c] = 0; stuck = 0;
    if (k == CRYSTAL) release(X0 + c * 6 + 2, TOP + r);
    if (k == TNT) for (a = r - 1; a <= r + 1; a++) for (b = c - 1; b <= c + 1; b++)
        if ((u16)a < ROWS && (u16)b < COLS && rock[a][b] && !fuse[a][b]) { fuse[a][b] = 6; burning++; }
}
void burn(void)
{
    int r, c; burning = 0;
    for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) if (fuse[r][c]) { if ((fuse[r][c] -= dt) <= 0) { fuse[r][c] = 1; breakrock(r, c); fuse[r][c] = 0; sound(); } else burning++; }
    for (r = 0; r < ROWS && !burning; r++) for (c = 0; c < COLS; c++) if (fuse[r][c]) burning = 1;
}
int blocked(int x, int y)               /* cell; 1 = the ball bounces */
{
    static int r, c;
    if (x < X0 || x > X1 || y < 1) return 1;
    r = y - TOP; if ((u16)r >= ROWS) return 0;
    c = (u16)(x - X0) / 6; if (!rock[r][c]) return 0;
    if (rock[r][c] == BEDROCK) return 1;
    if (drillt) { breakrock(r, c); return 0; }
    if (--hits[r][c] <= 0) { breakrock(r, c); sound(); } else { drawrock(r, c); stuck = 0; }
    return 1;
}
int scaled(int v) { int f = slowt ? 7 : fast + 10, n = 0; if (v < 0) { v = -v; n = 1; } v = v * f >> 3; return n ? -v : v; }
void aim(int i, int k, int right) { if (k > 4) k = 4; vx[i] = scaled(right ? dvx[k] : -dvx[k]); vy[i] = -scaled(dvy[k]); }
void flyball(int i)                     /* one tick */
{
    static int x, y, nx, ny, a, b, h;
    x = bx[i] >> 8; y = by[i] >> 8; nx = bx[i] + vx[i]; ny = by[i] + vy[i]; a = nx >> 8; b = ny >> 8;
    if (a != x || b != y) {
        h = 0;
        if (a != x && blocked(a, y)) { vx[i] = -vx[i]; nx = bx[i]; h = 1; }
        if (b != y && blocked(x, b)) { vy[i] = -vy[i]; ny = by[i]; h = 1; }
        if (!h && a != x && b != y && blocked(a, b)) { vx[i] = -vx[i]; vy[i] = -vy[i]; nx = bx[i]; ny = by[i]; }
        b = ny >> 8;
        if (vy[i] > 0 && b == CARTY && y < CARTY) {
            h = (nx >> 8) - (cart >> 3);
            if (h >= -1 && h <= len) {
                a = h + h - len + 1; stuck++; aim(i, (a < 0 ? -a : a) * 5 / (len + 2), a == 0 ? vx[i] > 0 : a > 0); ny = (CARTY - 1) << 8;
                if (stuck > 25) { stuck = 0; vx[i] += vx[i] > 0 ? 9 : -9; }             /* never the same way for ever */
            }
        }
        if (b >= 24) { if (net) { net = 0; vy[i] = vy[i] > 0 ? -vy[i] : vy[i]; ny = 23 << 8; sound(); } else on[i] = 0; }
    }
    bx[i] = nx; by[i] = ny;
}
void take(int k)
{
    int i, j; sound(); points(25);
    if (k == 0) { len = 15; widet = 1000; if (cart > (X1 + 1 - 15) * 8) cart = (X1 + 1 - 15) * 8; }
    if (k == 1) { slowt = 750; for (i = 0; i < BALLS; i++) { vx[i] = vx[i] * 3 / 4; vy[i] = vy[i] * 3 / 4; } }
    if (k == 2) drillt = 300;
    if (k == 3) { for (i = 0; i < BALLS && on[i] != 1; i++) ; if (i < BALLS) for (j = 0; j < BALLS; j++) if (!on[j]) { on[j] = 1; bx[j] = bx[i]; by[j] = by[i]; aim(j, j + 1, j & 1); } }
    if (k == 4) net = 1;
    if (k == 5 && carts < 9) carts++;
}
void draw(void)
{
    static int i, r, c, x, y;
    restore();
    if (net) for (x = X0; x <= X1; x++) cell(x, 24, x & 1 ? '-' : '~');
    if (burning) for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) if (fuse[r][c]) text(X0 + c * 6, TOP + r, "*#**#*");
    for (i = 0; i < ITEMS; i++) if (iy[i]) { y = iy[i] >> 4; spot(ix[i] - 1, y, '<'); spot(ix[i], y, names[ik[i]]); spot(ix[i] + 1, y, '>'); }
    x = cart >> 3; solid(x, x + len - 1, CARTY); spot(x + 1, CARTY + 1, 'o'); spot(x + 2, CARTY + 1, 'O'); spot(x + len - 3, CARTY + 1, 'O'); spot(x + len - 2, CARTY + 1, 'o');
    for (i = 0; i < BALLS; i++) if (on[i]) spot(bx[i] >> 8, by[i] >> 8, drillt ? '@' : 'O');
    y = 16;
    if (widet) { text(66, y, about[0]); number(77, y, widet / 50, 2); y++; }
    if (slowt) { text(66, y, about[1]); number(77, y, slowt / 50, 2); y++; }
    if (drillt) { text(66, y, about[2]); number(77, y, drillt / 50, 2); y++; }
    if (net) text(66, y, about[4]);
    if (on[0] == 2) text(23, 19, "SPACE = launch");
    if (showfps) number(77, 20, fps, 2);
    show();
}
void say(int y, const char *s) { int n = 0, x; while (s[n]) n++; x = 32 - ((n + 6) >> 1); solid(x, x + n + 5, y); text(x + 3, y, s); }
int pause(void) { int k; say(17, "PAUSE - press any key"); show(); k = waitkey(); last = ticks(); return k; }
void keys(void)
{
    int k;
    while (kbhit()) {
        k = getch(); if (isquit(k)) quit = 1; k |= 32;
        if (k == 'p') { if (isquit(pause())) quit = 1; }
        else if (k == 's') mute = !mute; else if (k == 'f') showfps = !showfps;
    }
}
void play(void)
{
    int i, k, n; u16 shown; quit = 0; score = shown = 0; carts = 3; level = 1; cart = 27 * 8; now = last = ticks(); newlevel(); ready();
    while (!quit) {
        now = ticks(); dt = now - last; if (!dt) continue; last = now; if (dt > 6) dt = 6;
        keys();
        if (keydown(KD_LEFT) || keydown(82)) cart -= dt * 8; if (keydown(KD_RIGHT) || keydown(83)) cart += dt * 8;
        k = (X1 + 1 - len) * 8; if (cart > k) cart = k; if (cart < X0 * 8) cart = X0 * 8;
        if (on[0] == 2) {
            bx[0] = ((cart >> 3) + (len >> 1) + 1 << 8) + 128; by[0] = (CARTY - 1 << 8) + 128;
            if (keydown(KD_SPACE)) { on[0] = 1; aim(0, 1, dice(2)); speedt = now; }
        }
        if (widet && (widet -= dt) <= 0) { widet = 0; len = 9; }
        if (slowt && (slowt -= dt) <= 0) slowt = 0;
        if (drillt && (drillt -= dt) <= 0) drillt = 0;
        if (now - speedt > 1000) { speedt = now; if (fast < 7) fast++; }                 /* faster every 20 s, from the next cart hit on */
        for (n = dt; n; n--) for (i = 0; i < BALLS; i++) if (on[i] == 1) flyball(i);
        if (burning) burn();
        for (i = 0; i < ITEMS; i++) if (iy[i]) {
            iy[i] += dt * 3; k = iy[i] >> 4;
            if (k >= CARTY && (u16)(ix[i] - (cart >> 3) + 1) < len + 2) { iy[i] = 0; take(ik[i]); panel(); } else if (k > 23) iy[i] = 0;
        }
        if (score != shown) { shown = score; panel(); }
        draw();
        for (i = k = 0; i < BALLS; i++) k += on[i];
        if (left <= 0 && !burning) {
            points(100); panel(); draw(); say(12, "ROCK CLEARED  +100"); show(); sound(); delay(80);
            level++; newlevel(); ready(); last = ticks(); flushkeys();
        } else if (!k) {
            sound(); carts--; panel(); if (!carts) break;
            draw(); say(17, "BALL LOST"); show(); delay(50); ready(); last = ticks();
        }
        frames++; if (now - fpst >= 50) { fps = frames; frames = 0; fpst = now; }
    }
    if (!quit) { draw(); say(17, "GAME OVER"); show(); delay(75); waitkey(); }
}
void title(void)
{
    clear(); big(4, 3, "QUARRY");
    text(17, 10, "Clear the rock with the blasting ball and the cart.");
    text(14, 12, ".::. soil    %%%%%% ore, 3 hits    /\\/\\/\\ crystal, drops a tool"); solid(14, 19, 13); text(21, 13, "stone, 2 hits    !TNT! takes its neighbours along");
    text(14, 15, "<W> wide cart     <S> slow ball     <D> drill goes through rock"); text(14, 16, "<M> three balls   <N> safety net    <+> one more cart");
    text(9, 19, "LEFT RIGHT  move    SPACE  launch    P  pause    S  sound    Q  quit");
    message(22, "SPACE = start"); show();
}
int main(void)
{
    int k;
    screen_init();
    while (1) {
        title(); do { k = waitkey(); if (k == 's' || k == 'S') mute = !mute; } while (k != ' ' && k != 13 && !isquit(k));
        if (isquit(k)) break;
        seed ^= ticks(); play();
    }
    cls(); return 0;
}
