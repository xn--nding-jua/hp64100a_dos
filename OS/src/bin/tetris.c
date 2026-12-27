// TETRIS   Links/Rechts schieben, Hoch drehen, Runter schneller, Leertaste fallen lassen, P = Pause, Q = Ende
include "../spiel.c"
const W = 10, H = 20, X0 = 28, Y0 = 3;                   // Spielfeld auf dem Bildschirm, Zelle = 2 Zeichen
int sh[] = { 0x0F00,0x2222,0x00F0,0x4444, 0x6600,0x6600,0x6600,0x6600, 0x4E00,0x4640,0x0E40,0x4C40, 0x6C00,0x4620,0x06C0,0x8C40,
  0xC600,0x2640,0x0C60,0x4C80, 0x8E00,0x6440,0x0E20,0x44C0, 0x2E00,0x4460,0x0E80,0xC440 };       // 7 Steine x 4 Drehungen, 4 x 4 Bit
int bd[200]; int bag[7]; int nbag, p, r, x, y, nxt, lines, level, best; int pay[] = { 0, 40, 100, 300, 1200 };
int cell(int cx, int cy, int c) { *(row(cy + Y0) + 14 + cx) = c; }
int back(int cx, int cy) { cell(cx, cy, bd[cy*W+cx] ? 0x5B5D : 0x202E); }                        // "[]" oder " ."
int hit(int px, int py, int pr) {                        // 1 = kein Platz
    int m, i, k, cx; m = sh[(p<<2) + pr];
    for (i = 0; i < 4; i++) for (k = 0; k < 4; k++) { if (m & 0x8000) { cx = px + k; if (cx >= W || py + i >= H) return 1; if (bd[(py+i)*W + cx]) return 1; } m = m << 1; }
    return 0;
}
int draw(int on) {
    int m, i, k; m = sh[(p<<2) + r];
    for (i = 0; i < 4; i++) for (k = 0; k < 4; k++) { if (m & 0x8000) { if (on) cell(x+k, y+i, 0x5B5D); else back(x+k, y+i); } m = m << 1; }
}
int pick() {                                             // alle 7 Steine in zufaelliger Folge, dann neu mischen
    int i, k, t; if (nbag == 0) { for (i = 0; i < 7; i++) bag[i] = i; for (i = 6; i; i--) { k = rnd(i+1); t = bag[i]; bag[i] = bag[k]; bag[k] = t; } nbag = 7; }
    nbag--; return bag[nbag];
}
int panel() {
    int m, i, k; num(9,5,pts,5); num(9,7,best,5); num(9,9,lines,3); num(9,11,level,2); m = sh[nxt<<2];
    for (i = 0; i < 2; i++) for (k = 0; k < 4; k++) { *(row(6+i) + 29 + k) = m & 0x8000 ? 0x5B5D : 0x2020; m = m << 1; } hide();
}
int fix() {                                              // Stein ablegen, volle Reihen entfernen
    int m, i, k, n, a; m = sh[(p<<2) + r];
    for (i = 0; i < 4; i++) for (k = 0; k < 4; k++) { if (m & 0x8000) bd[(y+i)*W + x+k] = 1; m = m << 1; }
    n = 0;
    for (i = 0; i < H; i++) {
        for (k = 0; k < W; k++) if (!bd[i*W+k]) break; if (k < W) continue; n++;
        for (k = 0; k < W; k++) cell(k,i,0x3D3D); for (a = i*W + W - 1; a >= W; a--) bd[a] = bd[a-W]; for (a = 0; a < W; a++) bd[a] = 0;
    }
    if (n) { beep(); wait(12); for (i = 0; i < H; i++) for (k = 0; k < W; k++) back(k,i); }
    lines = lines + n; m = pay[n] * level; pts = pts > 60000 - m ? 60000 : pts + m; level = 1 + lines / 10;
}
int spawn() { p = nxt; nxt = pick(); r = 0; x = 3; y = 0; panel(); if (hit(x,y,r)) { draw(1); return 1; } draw(1); return 0; }
int try(int nx, int ny, int nr) { if (hit(nx,ny,nr)) return 0; draw(0); x = nx; y = ny; r = nr; draw(1); return 1; }
int game() {                                             // 1 = abgebrochen
    int i, k, t, sp, land; cls(); pts = 0; lines = 0; level = 1; nbag = 0; fillw(bd,200,0);
    text(33,1,"T E T R I S"); text(2,5,"Score"); text(2,7,"Best"); text(2,9,"Lines"); text(2,11,"Level"); text(58,4,"Next"); text(56,12,"Left, Right  move"); text(56,13,"Up           turn"); text(56,14,"Down         faster"); text(56,15,"SPACE        drop"); text(56,16,"P            pause"); text(56,17,"Q            quit");
    for (i = 0; i < H; i++) { put(X0-2,Y0+i,'<'); put(X0-1,Y0+i,'!'); put(X0+20,Y0+i,'!'); put(X0+21,Y0+i,'>'); for (k = 0; k < W; k++) back(k,i); } for (k = 0; k < 24; k++) put(X0-2+k,Y0+H,'=');
    nxt = pick(); t = getticks();
    while (!spawn()) {
        land = 0;
        while (!land) {
            sp = level > 12 ? 3 : 40 - level * 3;
            while (getticks() - t < sp && !land) if (kbhit()) {
                k = getkey();
                switch (k) {
                  case K_LEFT: try(x-1,y,r); break; case K_RIGHT: try(x+1,y,r); break;
                  case K_UP: i = (r+1) & 3; if (!try(x,y,i)) if (!try(x+1,y,i)) if (!try(x-1,y,i)) if (p == 0) try(x-2,y,i); break;
                  case K_DOWN: if (try(x,y+1,r)) { pts++; t = getticks(); } break;
                  case ' ': while (try(x,y+1,r)) pts = pts + 2; land = 1; break;
                  case 'p': getkey(); t = getticks(); break; case 'P': getkey(); t = getticks(); break; case 'q': return 1; case 'Q': return 1; case 3: return 1;
                }
                hide();
            }
            t = getticks(); if (!land) if (!try(x,y+1,r)) land = 1;
        }
        fix();
    }
    if (pts > best) best = pts; return 0;
}
int main() { seed(); do if (game()) break; while (again(12)); done(); }
