// PACMAN   Punkte fressen, Geistern (M) ausweichen; nach einer Kraftpille (o) sind sie essbar (w)
// Pfeiltasten, Leertaste = Pause, Q = Ende.  Zelle = 3 Zeichen: Attribut, Figur, Zwischenraum
include "../spiel.c"
const W = 19, H = 21, NG = 4;
int maze[] = {
 "###################", "#........#........#", "#o##.###.#.###.##o#", "#.................#", "#.##.#.#####.#.##.#", "#....#...#...#....#", "####.### # ###.####",
 "   #.#       #.#   ", "####.# ##-## #.####", "    .  #   #  .    ", "####.# ##### #.####", "   #.#       #.#   ", "####.# ##### #.####", "#........#........#",
 "#.##.###.#.###.##.#", "#o.#.....P.....#.o#", "##.#.#.#####.#.#.##", "#....#...#...#....#", "#.######.#.######.#", "#.................#", "###################" };
int map[420]; int ro[21]; int ddx[] = { 0, 1, 0, 0xFFFF }; int ddy[] = { 0xFFFF, 0, 1, 0 };     // 0 hoch, 1 rechts, 2 runter, 3 links
int gx[NG]; int gy[NG]; int gd[NG]; int gr[NG]; int gf[NG];           // gr = Schritte bis zum Verlassen des Hauses, gf = essbar
int x, y, d, want, dots, lives, level, best, fri, chain, anim;
int m(int cx, int cy) { return map[ro[cy] + cx]; }
int cell(int cx, int cy, int c) { put(cx + (cx<<1) + 1, cy + 2, c); }
int bg(int cx, int cy) { cell(cx, cy, m(cx,cy)); }
int load() {
    int i, k, c, p, w; dots = 0;
    for (i = 0; i < H; i++) {
        p = 0; w = 0;
        for (k = 0; k < W; k++) {
            c = ldb(maze[i],k); if (c == 'P') c = ' '; if (c == '.' || c == 'o') dots++; map[ro[i]+k] = c;
            if (c == '#') { put(p, i+2, w ? ' ' : INV); put(p+1, i+2, ' '); put(p+2, i+2, ' '); w = 1; }
            else { put(p, i+2, NORM); if (c == '-') { put(p,i+2,NORM); put(p+1,i+2,'='); put(p+2,i+2,'='); } else { put(p+1,i+2,c); put(p+2,i+2,' '); } w = 0; }
            p = p + 3;
        }
        put(p, i+2, NORM);
    }
}
int start() {
    int i; x = 9; y = 15; d = 3; want = 3; fri = 0;
    for (i = 0; i < NG; i++) { gx[i] = i ? 7+i : 9; gy[i] = i ? 9 : 7; gd[i] = 3; gr[i] = i * 14; gf[i] = 0; }
}
int show() { int i; for (i = 0; i < NG; i++) cell(gx[i], gy[i], gf[i] ? 'w' : 'M'); cell(x, y, anim & 1 ? 'O' : 'C'); }
int panel() { num(68,4,pts,5); num(68,6,best,5); num(68,8,level,2); num(68,10,lives,1); hide(); }
int wall(int c) { return c == '#' || c == '-'; }
int nx(int a, int k) { a = a + ddx[k]; if (neg(a)) return W-1; if (a >= W) return 0; return a; }
int adiff(int a, int b) { return neg(a - b) ? b - a : a - b; }
int ghost(int i) {                                                    // ein Schritt
    int k, a, b, tx, ty, q, bestq, bd;
    bg(gx[i], gy[i]);
    if (gr[i]) { if (--gr[i] == 0) { gx[i] = 9; gy[i] = 7; } return; }
    tx = x; ty = y;                                                   // Ziel: 0 jagt, 1 zielt voraus, 2 und 3 schwanken
    if (i == 1) { tx = x + (ddx[d]<<2); ty = y + (ddy[d]<<2); }
    if (i == 3 && adiff(gx[i],x) + adiff(gy[i],y) < 6) { tx = 1; ty = 19; }
    bestq = 0xFFFF; bd = (gd[i]+2) & 3;
    for (k = 0; k < 4; k++) {
        if (k == ((gd[i]+2) & 3)) continue;
        a = nx(gx[i],k); b = gy[i] + ddy[k]; if (wall(m(a,b))) continue;
        q = 100 + adiff(a,tx) + adiff(b,ty); if (gf[i]) q = rnd(100) + 100 - q; if (i == 2 && rnd(3) == 0 || rnd(100) < 8) q = rnd(100);
        if (gf[i] && neg(q)) q = 0; if (q < bestq) { bestq = q; bd = k; }
    }
    gd[i] = bd; gx[i] = nx(gx[i],bd); gy[i] = gy[i] + ddy[bd];
}
int touch() {                                                         // 1 = gefressen
    int i; for (i = 0; i < NG; i++) if (gx[i] == x && gy[i] == y && gr[i] == 0) {
        if (!gf[i]) return 1;
        chain = chain << 1; pts = pts + chain; beep(); gf[i] = 0; gx[i] = 9; gy[i] = 9; gr[i] = 12;
    }
    return 0;
}
int step() {
    int a, b, c; a = nx(x,want); b = y + ddy[want]; if (!wall(m(a,b))) d = want;
    a = nx(x,d); b = y + ddy[d]; if (wall(m(a,b))) return; bg(x,y); x = a; y = b; anim++;
    c = m(x,y); if (c == ' ') return; map[ro[y]+x] = ' '; dots--;
    if (c == '.') pts = pts + 10; else { pts = pts + 50; beep(); fri = level > 6 ? 90 : 350 - level * 40; chain = 100; for (a = 0; a < NG; a++) gf[a] = 1; }
}
int game() {                                                          // 1 = abgebrochen
    int k, i, t, tp, tg, sp, dead; cls(); pts = 0; lives = 3; level = 1; for (i = 0; i < H; i++) ro[i] = i * W;
    text(22,0,"P A C M A N"); text(60,4,"Score"); text(60,6,"Best"); text(60,8,"Level"); text(60,10,"Lives"); text(60,14,"Arrows  move"); text(60,15,"SPACE   pause"); text(60,16,"Q       quit");
    load(); start(); show(); panel(); wait(50); t = getticks(); tp = t; tg = t;
    while (1) {
        while (kbhit()) { k = getkey(); switch (k) { case K_UP: want = 0; break; case K_RIGHT: want = 1; break; case K_DOWN: want = 2; break; case K_LEFT: want = 3; break;
            case ' ': getkey(); tp = getticks(); tg = tp; t = tp; break; case 'q': return 1; case 'Q': return 1; case 3: return 1; } }
        k = getticks(); if (k == t) continue; dead = 0;
        if (fri) { i = k - t; if (fri > i) fri = fri - i; else { fri = 0; fillw(gf,NG,0); } } t = k;
        if (t - tp >= 8) { tp = tp + 8; step(); dead = touch(); show(); panel(); }
        sp = level > 4 ? 7 : 11 - level; if (fri) sp = 15;
        if (!dead && t - tg >= sp) { tg = t; for (i = 0; i < NG; i++) ghost(i); dead = touch(); show(); }
        if (dots == 0) { beep(); level++; wait(60); load(); start(); show(); panel(); wait(40); t = getticks(); tp = t; tg = t; continue; }
        if (dead) {
            cell(x,y,'X'); beep(); wait(60); lives--; panel(); if (lives == 0) break;
            for (i = 0; i < NG; i++) bg(gx[i],gy[i]); bg(x,y); start(); show(); wait(40); while (kbhit()) getkey(); t = getticks(); tp = t; tg = t;
        }
    }
    if (pts > best) best = pts; return 0;
}
int main() { seed(); do if (game()) break; while (again(12)); done(); }
