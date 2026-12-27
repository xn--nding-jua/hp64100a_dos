// SNAKE   Schlange: Futter (Ziffern) fressen, nicht anstossen. Pfeiltasten, Leertaste = Pause, Q = Ende
include "../spiel.c"
const W = 38, H = 21;                                    // Feld in Zellen zu 2 Zeichen, linke obere Zelle bei (2,2)
int px[800]; int py[800]; int head, len, grow, best;
int cell(int x, int y, int c) { put(2 + (x<<1), 2+y, c); }
int at(int x, int y) { return get(2 + (x<<1), 2+y); }
int food(int n) { int x, y; do { x = rnd(W); y = rnd(H); } while (at(x,y) != ' '); cell(x,y,'0'+n); }
int game() {                                             // 1 = abgebrochen
    int x, y, d, nd, k, t, sp, c, i;
    cls(); text(2,0,"SNAKE    score        length        best"); text(50,0,"SPACE pause   Q quit"); num(31,0,3,3); num(43,0,best,5);
    for (y = 1; y < H+3; y++) { put(0,y,'#'); put(78,y,'#'); } for (x = 0; x < 79; x++) { put(x,1,'#'); put(x,H+2,'#'); }
    pts = 0; num(17,0,0,5); head = 0; len = 1; grow = 2; x = 10; y = 10; d = 1; px[0] = x; py[0] = y; cell(x,y,'@'); food(1+rnd(9)); hide(); sp = 9;
    while (1) {
        t = getticks(); nd = d;
        while (getticks() - t < sp) if (kbhit() && nd == d) {
            k = getkey();
            switch (k) { case K_UP: nd = 0; break; case K_RIGHT: nd = 1; break; case K_DOWN: nd = 2; break; case K_LEFT: nd = 3; break;
                case ' ': getkey(); t = getticks(); break; case 'q': return 1; case 'Q': return 1; case 3: return 1; }
            if (nd == (d ^ 2)) nd = d;                   // nicht in sich selbst umkehren
        }
        d = nd; cell(x,y,'O');
        switch (d) { case 0: y--; break; case 1: x++; break; case 2: y++; break; default: x--; }
        if (x >= W || y >= H) break;                     // unter 0 ist sehr gross
        if (!grow) { i = head >= len-1 ? head-(len-1) : head+800-(len-1); cell(px[i],py[i],' '); } else { grow--; len++; num(31,0,len,3); }
        c = at(x,y); if (c == 'O') break;
        if (++head == 800) head = 0; px[head] = x; py[head] = y; cell(x,y,'@');
        if (c >= '1' && c <= '9') {
            c = c - '0'; pts = pts + c * 10; grow = grow + c; num(17,0,pts,5); beep(); food(1+rnd(9)); sp = pts > 1500 ? 3 : 9 - pts / 250;
            if (len + grow > 780) break;
        }
    }
    if (x < W && y < H) cell(x,y,'X'); beep(); if (pts > best) best = pts; return 0;
}
int main() { seed(); do if (game()) break; while (again(12)); done(); }
