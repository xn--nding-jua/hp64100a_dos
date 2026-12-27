// ASTEROID   Links/Rechts drehen, Hoch = Schub, Leertaste = Feuer, Q = Ende
// Positionen in 1/256 Zeichen (x 0..79, y 1..24), Geschwindigkeiten als Zweierkomplement
include "../spiel.c"
const NR = 24, NS = 5, XM = 0x5000, Y0 = 0x100, YM = 0x1900;
int rx[NR]; int ry[NR]; int rvx[NR]; int rvy[NR]; int rt[NR];        // Brocken: rt 3 gross, 2 mittel, 1 klein, 0 frei
int bx[NS]; int by[NS]; int bvx[NS]; int bvy[NS]; int bt[NS];        // Schuesse
int ax[] = { 0, 50, 70, 50, 0, 0xFFCE, 0xFFBA, 0xFFCE };             // 8 Richtungen ab oben im Uhrzeigersinn; Zeichen sind doppelt so hoch wie breit
int ay[] = { 0xFFDD, 0xFFE7, 0, 25, 35, 25, 0, 0xFFE7 };
int gl[] = { '^', '/', '>', '\\', 'v', '/', '<', '\\' };
int nx_[] = { 0, 1, 1, 1, 0, 0xFFFF, 0xFFFF, 0xFFFF }; int ny_[] = { 0xFFFF, 0xFFFF, 0, 1, 1, 1, 0, 0xFFFF };
int sx, sy, svx, svy, dir, lives, level, safe, best;
int wx(int x) { if (neg(x)) return x + XM; if (x >= XM) return x - XM; return x; }
int wy(int y) { if (y < Y0 || neg(y)) return y + 0x1800; if (y >= YM) return y - 0x1800; return y; }
int dot(int x, int y, int c) {                                       // mit Umlauf am Rand
    if (neg(x)) x = x + 80; else if (x >= 80) x = x - 80; if (y == 0 || neg(y)) y = y + 24; else if (y >= 25) y = y - 24; put(x,y,c);
}
int str(int x, int y, int s, int er) { int i, c; for (i = 0; c = ldb(s,i); i++) if (c != ' ') dot(x+i, y, er ? ' ' : c); }
int rock(int i, int er) {
    int x, y; x = rx[i] >> 8; y = ry[i] >> 8;
    if (rt[i] == 3) { str(x-3,y-1," /---\\ ",er); str(x-3,y,"|  .  |",er); str(x-3,y+1," \\---/ ",er); }
    else if (rt[i] == 2) { str(x-1,y-1," __ ",er); str(x-1,y,"(__)",er); }
    else dot(x,y,er ? ' ' : 'o');
}
int ox, oy, od;                                                      // wo das Schiff gerade steht
int ship() {                                                         // erst direkt vor dem Zeichnen loeschen, sonst flackert es
    int x, y; x = sx >> 8; y = sy >> 8;
    if (x != ox || y != oy || dir != od || safe & 4) { dot(ox,oy,' '); dot(ox+nx_[od], oy+ny_[od], ' '); }
    if (!(safe & 4)) { dot(x,y,'O'); dot(x+nx_[dir], y+ny_[dir], gl[dir]); } ox = x; oy = y; od = dir;
}
int newrock(int x, int y, int t) {
    int i, s; for (i = 0; i < NR; i++) if (rt[i] == 0) break; if (i == NR) return;
    s = 20 + (4-t) * 14 + level * 3; if (s > 110) s = 110;
    rx[i] = x; ry[i] = y; rt[i] = t; rvx[i] = rnd(s*2) - s; rvy[i] = rnd(s) - (s >> 1); if (rvx[i] + 6 < 12) rvx[i] = 15;
}
int dist(int a, int b, int max) { int d; d = a - b; if (neg(d)) d = -d; if (d > (max >> 1)) d = max - d; return d; }
int hit(int x, int y) {                                              // Nummer des getroffenen Brockens oder NONE
    int i, t; for (i = 0; i < NR; i++) if (t = rt[i]) {
        if (dist(x,rx[i],XM) < (t == 3 ? 0x380 : t == 2 ? 0x200 : 0xC0)) if (dist(y,ry[i],0x1800) < (t == 3 ? 0x180 : t == 2 ? 0x100 : 0xC0)) return i; }
    return NONE;
}
int smash(int i) {
    int t; t = rt[i]; rock(i,1); rt[i] = 0; pts = pts + (t == 3 ? 20 : t == 2 ? 50 : 100); beep();
    if (t > 1) { newrock(rx[i],ry[i],t-1); newrock(rx[i],ry[i],t-1); }
}
int nums() { num(17,0,pts,5); num(30,0,lives,1); num(40,0,level,2); num(52,0,best,5); }
int head() { cls(); text(0,0,"ASTEROID   score        ships     level        best"); text(60,0,"SPACE fire  Q quit"); }
int reset() { sx = 0x2800; sy = 0xC00; svx = 0; svy = 0; dir = 0; safe = 75; }
int game() {
    int i, k, t, n, turn, fire, up, turned; head(); pts = 0; lives = 3; level = 0; fillw(rt,NR,0); fillw(bt,NS,0); reset(); up = 0; turned = 0;
    while (lives) {
        n = 0; for (i = 0; i < NR; i++) if (rt[i]) n++;
        if (n == 0) { level++; safe = 75; for (i = 0; i < 2 + level && i < 6; i++) { if (rnd(2)) newrock(rnd(XM), 0x200, 3); else newrock(0x300, Y0 + rnd(0x1700), 3); } }
        t = getticks(); turn = 0; fire = 0;
        while (kbhit()) { k = getkey(); if (k == K_LEFT && !turned) turn = 7; if (k == K_RIGHT && !turned) turn = 1; if (k == K_UP) up = 1; if (k == ' ') fire = 1; if ((k|32) == 'q' || k == 3) return 1; }
        if (keydown(KD_LEFT) || keydown(KD_RIGHT)) { if (++turned == 4) { turn = keydown(KD_LEFT) ? 7 : 1; turned = 1; } } else turned = 0;
        dir = (dir + turn) & 7;
        if (up || keydown(KD_UP)) { up = 0; svx = svx + (ax[dir] + 0x100 >> 2) - 0x40; svy = svy + (ay[dir] + 0x100 >> 2) - 0x40; if (svx + 200 > 400) svx = neg(svx) ? -200 : 200; if (svy + 100 > 200) svy = neg(svy) ? -100 : 100; }
        sx = wx(sx + svx); sy = wy(sy + svy);
        for (i = 0; i < NS; i++) {
            if (bt[i]) {
                dot(bx[i]>>8, by[i]>>8, ' '); if (--bt[i] == 0) continue;
                bx[i] = wx(bx[i] + bvx[i]); by[i] = wy(by[i] + bvy[i]); k = hit(bx[i],by[i]); if (k != NONE) { bt[i] = 0; smash(k); }
            } else if (fire) { fire = 0; bt[i] = 14; bx[i] = sx; by[i] = sy; bvx[i] = ax[dir]*6 + svx; bvy[i] = ay[dir]*6 + svy; }
        }
        for (i = 0; i < NR; i++) if (rt[i]) {
            k = wx(rx[i] + rvx[i]); n = wy(ry[i] + rvy[i]); if ((k ^ rx[i] | n ^ ry[i]) & 0xFF00) rock(i,1);
            rx[i] = k; ry[i] = n; rock(i,0); }
        for (i = 0; i < NS; i++) if (bt[i]) dot(bx[i]>>8, by[i]>>8, '*');
        if (safe) safe--; else { k = hit(sx,sy); if (k != NONE) { text((sx>>8) > 70 ? 70 : sx>>8, sy>>8, "*BANG*"); beep(); wait(40); smash(k); lives--; head(); reset(); } }
        ship(); nums(); hide();
        while (getticks() - t < 3) ;
    }
    if (pts > best) best = pts; return 0;
}
int main() { seed(); do if (game()) break; while (again(12)); done(); }
