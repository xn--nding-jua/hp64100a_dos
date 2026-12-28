/* MOTH RAID - defend the lanterns of a village against a swarm of moths. HP 64100A, DOS/64, 80 x 25 text
 *
 *   hcc mothraid.c        LEFT RIGHT (or Z X) move   SPACE spark   P pause   S sound   Q quit
 *
 * The swarm flies in waves, single moths leave it and dive at a lantern. Moth dust dims the lanterns, too.
 * The game is over when all lanterns are dark or the cart has been hit three times.
 */
#include "screen.inc"

#define COLS 8
#define MOTHS 32
#define LAMPS 5
#define SPARKS 6
#define DUSTS 8
#define LAMPY 18                        /* rows 18-20 */
#define CARTY 21                        /* rows 21-22 */
#define FULL 4                          /* brightness of a lantern */

/* one turn of the flight path: 64 steps, sideways and up/down */
const signed char sway[64] = { 0,1,1,2,2,3,3,4,4,5,5,5,6,6,6,6,6,6,6,6,6,5,5,5,4,4,3,3,2,2,1,1, 0,-1,-1,-2,-2,-3,-3,-4,-4,-5,-5,-5,-6,-6,-6,-6,-6,-6,-6,-6,-6,-5,-5,-5,-4,-4,-3,-3,-2,-2,-1,-1 };
const signed char wide[32] = { 0,5,10,14,18,21,24,25,26,25,24,21,18,14,10,5, 0,-5,-10,-14,-18,-21,-24,-25,-26,-25,-24,-21,-18,-14,-10,-5 };

/* moths: 3 kinds x 2 wing positions x 2 rows, 5 cells */
const char *const art[3][2][2] = {
    { { "(\\o/)", " )|( " }, { " \\o/ ", " /|\\ " } },          /* brown moth */
    { { "{=@=}", " ' ' " }, { "-=@=-", " , , " } },               /* hawk moth */
    { { "<[#]>", " /=\\ " }, { "~[#]~", " \\=/ " } } };           /* armoured, 2 hits */
u16 img[3][2][2][6];                    /* the same as screen words: [kind][wings][odd column], 2 rows x 3 words */

enum { GONE, SWARM, DIVE, HOME };
int ms[MOTHS], mk[MOTHS], mhp[MOTHS], mx[MOTHS], my[MOTHS], mt[MOTHS];      /* state, kind, hits, place in 1/16 cells, lantern */
int sx[SPARKS], sy[SPARKS];             /* sy in 1/16 rows, 0 = free */
int dx[DUSTS], dy[DUSTS];
int ex[4], ey[4], et[4], en;            /* clouds of dust after a hit */
int lamp[LAMPS]; const char lampx[LAMPS] = { 5, 21, 37, 53, 69 };
int cart, lives, wave, alive, sink, twin, hitpause, ix, iy, ik, bx, by, bhp, bmax, lit, flash;     /* cart in 1/8 cells */
u16 score, best, now, last, phase, sinktime, divetime, dusttime, firetime; int dt, quit;
int olamp[LAMPS], owave, olives; u16 oscore, obest, ophase;     /* what the picture shows */
u16 frames, fpst; int fps, showfps;

int dice(int n) { return rnd() % n; }

void prepare(void)                      /* moth pictures for even and odd columns */
{
    static char t[6]; int k, w, o, r, i;
    for (k = 0; k < 3; k++) for (w = 0; w < 2; w++) for (o = 0; o < 2; o++) for (r = 0; r < 2; r++) {
        t[0] = t[5] = ' '; for (i = 0; i < 5; i++) t[i + o] = art[k][w][r][i];
        for (i = 0; i < 3; i++) img[k][w][o][r * 3 + i] = t[i + i] << 8 | t[i + i + 1];
    }
}
void scenery(void)
{
    int i;
    target = backw; clear();
    for (i = 0; i < 34; i++) cell(dice(80), 2 + dice(14), i & 3 ? '.' : '\'');         /* stars */
    text(66, 2, " _ "); text(66, 3, "( `"); text(66, 4, " ~ ");                         /* moon */
    for (i = 0; i < 80; i++) { cell(i, 23, '='); cell(i, 24, (i & 7) == 3 ? 'o' : (i & 3) == 1 ? '.' : ' '); }
    solid(0, 79, 0); text(2, 0, "MOTH RAID"); text(16, 0, "SCORE"); text(32, 0, "BEST"); text(47, 0, "NIGHT"); text(59, 0, "CARTS");
    target = bufw; for (i = 0; i < LAMPS; i++) olamp[i] = -1; owave = olives = -1; oscore = obest = 0xFFFF;
}
void moths(void);
void newwave(void)
{
    int i, r; wave++; sink = 0; phase = 0; alive = 0; bhp = 0; iy = 0;
    for (i = 0; i < SPARKS; i++) sy[i] = 0; for (i = 0; i < DUSTS; i++) dy[i] = 0; for (i = 0; i < 4; i++) et[i] = 0;
    for (i = 0; i < MOTHS; i++) {
        r = i >> 3; ms[i] = GONE; if ((wave & 3) == 0 && r > 0) continue;               /* every fourth night: the queen with 8 moths */
        if (wave == 1 && r == 3) continue;
        ms[i] = SWARM; alive++; mk[i] = r == 0 && wave > 1 ? 2 : r == 1 || (wave > 4 && r == 2) ? 1 : 0; mhp[i] = mk[i] == 2 ? 2 : 1;
    }
    if ((wave & 3) == 0) { bmax = bhp = 14 + wave + wave; bx = 34; by = 7; }
    now = last = sinktime = divetime = dusttime = ticks(); hitpause = 0; ophase = 0xFFFF; moths();
}
void newgame(void)
{
    int i; score = 0; lives = 3; wave = 0; cart = 36 * 8; twin = 0; for (i = 0; i < LAMPS; i++) lamp[i] = FULL; scenery(); newwave();
}
void drop(int x, int y) { int i; for (i = 0; i < DUSTS; i++) if (!dy[i]) { dx[i] = x; dy[i] = y << 4; return; } }
void dim(int l, int n) { lamp[l] -= n; if (lamp[l] < 0) lamp[l] = 0; flash = 6; sound(); }
void points(int n) { if (score < 65000u) score += n; if (score > best) best = score; }

void swarmpos(int i)                    /* place of moth i in the swarm */
{
    static int r, c; r = i >> 3; c = i & 7;
    mx[i] = (8 + (c << 3) + sway[(phase + (r << 3)) & 63]) << 4;
    my[i] = (2 + r + r + r + sink + (sway[(phase + phase + (c << 4)) & 63] > 0)) << 4;
}
int hitmoth(int x, int y)               /* 1 = the spark is used up */
{
    static int i, a, b;
    for (i = 0; i < MOTHS; i++) {
        if (!ms[i]) continue;
        a = x - (mx[i] >> 4); b = y - (my[i] >> 4); if ((u16)a > 4 || (u16)b > 1) continue;
        if (--mhp[i]) return 1;
        points((mk[i] + 1) * (ms[i] == DIVE ? 20 : 10)); ms[i] = GONE; alive--; sound();
        ex[en] = mx[i] >> 4; ey[en] = my[i] >> 4; et[en] = 10; en = (en + 1) & 3;
        if (!iy && dice(9) == 0) { ix = x; iy = y << 4; ik = dice(3); }
        return 1;
    }
    if (bhp > 0 && (u16)(x - bx) < 13 && (u16)(y - by) < 4) {
        if (--bhp == 0) { points(500); sound(); flash = 20; }
        return 1;
    }
    return 0;
}
void fire(void)
{
    int i, n = twin ? 2 : 1, x = (cart >> 3) + 3;
    if (now - firetime < 11) return;
    for (i = 0; i < SPARKS && n; i++) if (!sy[i]) { sx[i] = twin ? (n == 2 ? x - 2 : x + 2) : x; sy[i] = (CARTY - 1) << 4; n--; if (!twin) break; }
    firetime = now;
}
void dive(void)                         /* a moth of the swarm picks a lantern that still shines */
{
    int i = dice(MOTHS), n, l;
    for (n = 0; n < MOTHS && ms[i] != SWARM; n++) i = (i + 1) & 31;
    if (n == MOTHS || !lit) return;
    l = dice(LAMPS); while (!lamp[l]) if (++l == LAMPS) l = 0;
    ms[i] = DIVE; mt[i] = l;
}
void moths(void)
{
    static int i, a, b, v, moved;
    moved = phase != ophase; ophase = phase;          /* the swarm itself moves only 6 times a second */
    v = dt * (3 + (wave > 6 ? 3 : wave >> 1));
    for (i = 0; i < MOTHS; i++) {
        if (ms[i] == SWARM) { if (moved) swarmpos(i); }
        else if (ms[i] == DIVE) {
            a = ((lampx[mt[i]] + 1) << 4) - mx[i]; b = v + (sway[(now + i * 9) & 63] >> 1);     /* steers at it, fluttering */
            if (a > 0) mx[i] += a > b ? b : a; else mx[i] += a < -b ? -b : a;
            my[i] += v; if (my[i] >= (LAMPY - 2) << 4) {
                if (lamp[mt[i]]) dim(mt[i], 2);
                ms[i] = HOME; my[i] = 16;
            }
        } else if (ms[i] == HOME) {     /* comes back from the top */
            a = mx[i]; b = my[i]; swarmpos(i);
            if (b + v < my[i]) { my[i] = b + v; if (mx[i] - a > v + v) mx[i] = a + v + v; else if (a - mx[i] > v + v) mx[i] = a - v - v; } else ms[i] = SWARM;
        }
    }
}
void things(void)
{
    static int i, k, y, x;
    /* sparks go row by row, otherwise they could jump over a moth */
    for (i = 0; i < SPARKS; i++) if (sy[i]) {
        k = sy[i] >> 4; sy[i] -= dt * 9; y = sy[i] >> 4;
        for (; k > y; k--) { if (k < 1) { sy[i] = 0; break; } if (cellat(sx[i], k) != ' ' && hitmoth(sx[i], k)) { sy[i] = 0; break; } }
        if (sy[i] < 16) sy[i] = 0;
    }
    x = cart >> 3;
    for (i = 0; i < DUSTS; i++) if (dy[i]) {
        dy[i] += dt * 4; y = dy[i] >> 4;
        if (y >= LAMPY && y <= LAMPY + 2) for (k = 0; k < LAMPS; k++) if (lamp[k] && (u16)(dx[i] - lampx[k]) < 7) { dim(k, 1); dy[i] = 0; break; }
        if (y >= CARTY && dy[i] && !hitpause && (u16)(dx[i] - x) < 7) { dy[i] = 0; lives--; hitpause = 100; twin = 0; sound(); }
        if (y > 22) dy[i] = 0;
    }
    if (iy) {
        iy += dt * 3; y = iy >> 4;
        if (y >= CARTY && (u16)(ix - x + 1) < 9) {
            iy = 0; sound(); points(25);
            if (ik == 0) { for (i = k = 0; i < LAMPS; i++) if (lamp[i] < lamp[k]) k = i; lamp[k] = lamp[k] + 2 > FULL ? FULL : lamp[k] + 2; }  /* oil */
            else if (ik == 1) twin = 600;
            else { for (i = 0; i < MOTHS; i++) if (ms[i] == DIVE) { ms[i] = GONE; alive--; points(20); } for (i = 0; i < DUSTS; i++) dy[i] = 0; flash = 20; }  /* flare */
        } else if (y > 22) iy = 0;
    }
}
const char *const queen[2][4] = { { "/\\\\_ (@) _//\\", "\\##\\{===}/##/", " \\##{===}##/ ", "  ~~ \\V/ ~~  " }, { " ___ (@) ___ ", "/###{===}###\\", "\\~##{===}##~/", "     /V\\     " } };
void status(void)                       /* lanterns and top row, into the background when they have changed */
{
    static int i, x; target = backw;
    for (i = 0; i < LAMPS; i++) if (lamp[i] != olamp[i]) {      /* the brighter, the more solid area */
        olamp[i] = lamp[i];
        x = lampx[i]; text(x, LAMPY, " .-^-. "); text(x, LAMPY + 2, " '-v-' ");
        if (lamp[i]) { solid(x, x + 6, LAMPY + 1); text(x + 1, LAMPY + 1, lamp[i] == 4 ? " \\*/ " : lamp[i] == 3 ? ". * ." : lamp[i] == 2 ? "::*::" : "##.##"); }
        else text(x, LAMPY + 1, "(     )");
    }
    if (score != oscore) number(22, 0, oscore = score, 5);
    if (best != obest) number(37, 0, obest = best, 5);
    if (wave != owave) number(53, 0, owave = wave, 2);
    if (lives != olives) number(65, 0, olives = lives, 1);
    target = bufw;
}
void draw(void)
{
    static int i, x, y, w; static u16 p, q;
    status(); restore();
    w = phase >> 2 & 1;
    if (bhp > 0) { for (i = 0; i < 4; i++) sprite(bx, by + i, queen[phase >> 1 & 1][i]); text(2, 1, "QUEEN"); for (i = 0; i < bhp && i < 60; i++) cell(9 + i, 1, '='); }
    for (i = 0; i < MOTHS; i++) if (ms[i]) {
        x = mx[i] >> 4; y = my[i] >> 4; if ((u16)x > 74 || (u16)(y - 1) > 21) continue;
        touched[y] = touched[y + 1] = 2; p = bufw + rowof[y] + (x >> 1); q = wordaddr(img[mk[i]][ms[i] == DIVE ? now >> 2 & 1 : w][x & 1]);
        poke(p, peek(q)); poke(p + 1, peek(q + 1)); poke(p + 2, peek(q + 2)); p += 40; poke(p, peek(q + 3)); poke(p + 1, peek(q + 4)); poke(p + 2, peek(q + 5));
    }
    for (i = 0; i < 4; i++) if (et[i] > 0) { sprite(ex[i], ey[i], et[i] > 5 ? "\\*#*/" : ". ' ."); sprite(ex[i], ey[i] + 1, et[i] > 5 ? "/*#*\\" : "' . '"); et[i] -= dt; }
    for (i = 0; i < SPARKS; i++) if (sy[i]) spot(sx[i], sy[i] >> 4, '|');
    for (i = 0; i < DUSTS; i++) if (dy[i]) spot(dx[i], dy[i] >> 4, now & 4 ? '%' : ':');
    if (iy) { y = iy >> 4; spot(ix - 1, y, '('); spot(ix, y, "OTF"[ik]); spot(ix + 1, y, ')'); }
    x = cart >> 3;
    if (!(hitpause & 8)) { sprite(x, CARTY, twin ? " |___| " : "  _|_  "); sprite(x, CARTY + 1, "[o===o]"); }
    if (twin) { text(69, 0, "TWIN"); number(74, 0, twin / 50, 2); }
    if (flash && !(flash & 2)) cell(0, 1, INVERSE), cell(79, 1, NORMAL);        /* only row 1 lights up, no flashing screen */
    if (showfps) number(77, 24, fps, 2);
    show();
}
void title(void)
{
    clear(); big(16, 2, "MOTH"); big(16, 8, "RAID");
    text(19, 14, "The moths are after the lanterns of the village.");
    text(8, 16, "(\\o/) 10     {=@=} 20     <[#]> 30, two hits     diving: double");
    text(6, 18, "(O) oil for a lantern    (T) twin sparks    (F) flare stops divers");
    text(6, 20, "LEFT RIGHT  move    SPACE  spark    P  pause    S  sound    Q  quit");
    message(23, "SPACE = start"); show();
}
int pause(const char *s) { int k; message(12, s); show(); k = waitkey(); last = now = ticks(); return k; }
void keys(void)
{
    int k;
    while (kbhit()) {
        k = getch(); if (isquit(k)) quit = 1; k |= 32;
        if (k == 'p') { k = pause("PAUSE - press any key"); if (isquit(k)) quit = 1; }
        else if (k == 's') mute = !mute; else if (k == 'f') showfps = !showfps;
    }
}
void play(void)
{
    int i, k; quit = 0; newgame(); draw(); message(12, "NIGHT 1"); show(); delay(60); last = ticks();
    while (!quit) {
        now = ticks(); dt = now - last; if (!dt) continue; last = now; if (dt > 8) dt = 8;
        keys();
        if (keydown(KD_LEFT) || keydown(82)) cart -= dt * 6; if (keydown(KD_RIGHT) || keydown(83)) cart += dt * 6;
        if (cart < 0) cart = 0; if (cart > 73 * 8) cart = 73 * 8;
        if (keydown(KD_SPACE)) fire();
        phase = now >> 3;
        if (twin) { twin -= dt; if (twin < 0) twin = 0; } if (hitpause) { hitpause -= dt; if (hitpause < 0) hitpause = 0; } if (flash) { flash -= dt; if (flash < 0) flash = 0; }
        if (now - sinktime > 400) { sinktime = now; if (sink < 4) sink++; }
        k = wave > 9 ? 40 : 210 - wave * 18; if (now - divetime > k) { divetime = now; dive(); }
        k = wave > 9 ? 25 : 105 - wave * 8;
        if (now - dusttime > k) {
            dusttime = now; i = dice(MOTHS); if (ms[i]) drop((mx[i] >> 4) + 2, (my[i] >> 4) + 2);
            if (bhp > 0) { drop(bx + 2, by + 4); drop(bx + 10, by + 4); }
        }
        if (bhp > 0) { bx = 33 + wide[(now >> 3) & 31]; by = 7 + (sway[(now >> 2) & 63] >> 1); }
        moths();
        things();
        draw();
        for (i = lit = 0; i < LAMPS; i++) lit += lamp[i];
        if (lives <= 0 || !lit) break;
        if (!alive && bhp <= 0) {
            k = lit * 10; points(k); draw(); message(10, "THE NIGHT IS OVER"); text(31, 13, "Lantern bonus"); number(46, 13, k, 3); show(); delay(100);
            for (i = 0; i < LAMPS; i++) if (lamp[i] < FULL) lamp[i]++;
            newwave(); draw(); message(12, bhp ? "THE QUEEN IS COMING" : "NEXT NIGHT"); show(); delay(60); last = sinktime = divetime = dusttime = ticks();
        }
        frames++; if (now - fpst >= 50) { fps = frames; frames = 0; fpst = now; }
    }
    if (!quit) { sound(); draw(); message(10, lit ? "THE CART IS BROKEN" : "ALL LANTERNS ARE DARK"); message(12, "GAME OVER"); show(); delay(75); waitkey(); }
}
int main(void)
{
    int k;
    screen_init(); prepare();
    while (1) {
        title(); do { k = waitkey(); if (k == 's' || k == 'S') mute = !mute; } while (k != ' ' && k != 13 && !isquit(k));
        if (isquit(k)) break;
        seed ^= ticks(); play();
    }
    cls(); return 0;
}
