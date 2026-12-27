// EDIT - Bildschirmeditor. Text (max. 65000 Zeichen) liegt als Lueckenpuffer in den RAM-Baenken (Wort 4000-7FFF)
include "../sys.c"
const MAX = 65000, ROWS = 23;
int gs, ge;                 // Luecke [gs,ge) im 64-K-Puffer
int cur, top, ls, col, want, crow, hs, ln, ins = 1, dirty, neu;
int fname[40]; int tb[2048]; int ob[2052]; int lb[41]; int pat[32]; int num[8]; int clip[2048]; int clipn, cutok; int msg;

int bcp(int d, int dh, int s, int sh, int n) { asm {     // Bytes kopieren (n >= 1); dh/sh = oberstes Adressbit
    LDA d ; ADA =-1 ; STA C ; LDA s ; STA D ; CBL ; LDA dh ; SZA b1 ; CBU
b1: DBL ; LDA sh ; SZA b2 ; DBU
b2: LDB n ; TCB ; ADB =1
b3: WBD A,I ; PBC A,I ; RIB b3 } }
int sel(int raw) { if (raw & 0x8000) out(10,2,0x0A00); else out(10,1,0x0A00); }
int rdraw(int p, int n) {                                 // raw[p..p+n) -> tb
    int k; k = n; if ((p & 0x7FFF) + n > 0x8000) k = 0x8000 - (p & 0x7FFF);
    sel(p); bcp(tb<<1, 1, p | 0x8000, 0, k);
    if (k < n) { sel(0x8000); bcp((tb<<1) + k, 1, 0x8000, 0, n-k); }
}
int wrraw(int p, int src, int n) {                        // src (Wortadresse) -> raw[p..)
    int k; k = n; if ((p & 0x7FFF) + n > 0x8000) k = 0x8000 - (p & 0x7FFF);
    sel(p); bcp(p | 0x8000, 0, src<<1, 1, k);
    if (k < n) { sel(0x8000); bcp(0x8000, 0, (src<<1) + k, 1, n-k); }
}
int len() { return gs - ge; }                             // Puffer 65536 Bytes: Laenge = 65536-(ge-gs)
int get(int i) { asm {
    LDA i ; CMA ; SEC g1,C
g1: ADA gs ; SES g2 ; LDA i ; ADA ge ; LDB gs ; TCB ; ADA B ; STA i
g2: LDB =10 ; STB PA ; LDA =0x0A00 ; LDB i ; SBM g3 ; STA R5 ; JMP g4
g3: STA R6
g4: SBR 1 ; LDA B ; AND =0x3FFF ; IOR =0x4000 ; LDB A ; LDA i ; RLA g5 ; LDA B,I ; SAR 8 ; RET 1
g5: LDA B,I ; AND =255 ; RET 1 } }
int gapto(int p) {
    int n, k;
    while (p < gs) { n = gs - p; k = n > 4096 ? 4096 : n; rdraw(gs-k, k); gs = gs - k; ge = ge - k; wrraw(ge, tb, k); }
    while (p > gs) { n = p - gs; k = n > 4096 ? 4096 : n; rdraw(ge, k); wrraw(gs, tb, k); gs = gs + k; ge = ge + k; }
}
int insch(int c) {
    if (len() >= MAX) { msg = "Text buffer full"; beep(); return 1; }
    gapto(cur); sel(gs); stb(0x4000, gs & 0x7FFF, c); gs++; cur++; dirty = 1; return 0;
}
int delch(int n) { gapto(cur); ge = ge + n; dirty = 1; }
int strip(int n) { asm {                                  // CR aus tb[0..n) entfernen -> neue Laenge
    DBU ; CBU ; LDA =tb ; SAL 1 ; STA D ; ADA =-1 ; STA C ; LDB n ; TCB ; ADB =1
s1: WBD A,I ; CPA =13 ; JMP s2 ; PBC A,I
s2: RIB s1 ; LDA =tb ; SAL 1 ; TCA ; ADA =1 ; ADA C ; RET 1 } }
int load() {
    int h, n; gs = 0; ge = 0; neu = 0; ge = 1;             // leer: Luecke = 65535 Bytes, letztes Byte unbenutzt
    ge = 0; gs = 0;
    h = fopen(fname, 0);
    if (h == NONE) { if (err() == 1) { neu = 1; return 0; } perr(); return 1; }
    if (fsize(h,1) || fsize(h,0) > MAX) { puts("File too big (max. 65000 bytes)\n"); fclose(h); return 1; }
    while (n = fread(h, tb, 8)) { n = strip(n); if (n) { wrraw(gs, tb, n); gs = gs + n; } }
    fclose(h); if (err()) { perr(); return 1; }
    return 0;
}
int save() {
    int h, i, n, k, c, o, l;
    msg = "Saving ..."; status();
    h = fopen(fname, 1); if (h == NONE) { serr(); return 1; }
    l = len(); o = 0; 
    for (i = 0; i < l; i++) {
        c = get(i);
        if (c == 10) { stb(ob, o++, 13); }
        stb(ob, o++, c);
        if (o >= 4096) { if (fwrite(h, ob, 4096)) { fclose(h); serr(); return 1; } if (o > 4096) { stb(ob, 0, ldb(ob,4096)); } o = o - 4096; }
    }
    if (o) if (fwrite(h, ob, o)) { fclose(h); serr(); return 1; }
    if (fclose(h)) { serr(); return 1; }
    dirty = 0; neu = 0; msg = "File saved"; return 0;
}
int serr() { msg = "ERROR: file could not be written (disk full or protected)"; beep(); }

// ---- Anzeige
int copyrow(int r) { asm {
    LDA r ; STA C ; LDA =lb ; STA D ; LDB =-39
c1: WWD A,I ; PWC A,I ; RIB c1 } }
int rowadr(int r) { return SCR + (r<<5) + (r<<3); }
int show(int r, int p) {                                  // Zeile ab p in Bildzeile r; liefert Anfang der naechsten oder NONE
    int x, c, l, e; fillw(lb, 40, 0x2020); x = 0; l = len(); e = hs + 80;
    while (1) {
        if (p >= l) { p = NONE; break; }
        c = get(p); p++;
        if (c == 10) break;
        if (c == 9) { x = (x + 8) & 0xFFF8; continue; }
        if (x >= hs && x < e) stb(lb, x - hs, c < 32 || c > 126 ? '?' : c);
        x++;
    }
    copyrow(rowadr(r) - 1); return p;
}
int redraw() {
    int r, p; p = top;
    for (r = 1; r <= ROWS; r++) {
        if (p == NONE) fillw(rowadr(r), 40, 0x2020); else p = show(r, p);
        if (kbhit() && r > crow+1) { later = 1; return; }
    }
    later = 0;
}
int later;
int status() {
    int i;
    fillw(SCR, 40, 0x2020); *SCR = 0x9020; *(SCR+39) = 0x2080; gotoxy(1,0); puts(" EDIT  "); puts(fname); if (dirty) puts(" *");
    if (msg) { puts("   "); puts(msg); msg = 0; } else if (neu) puts("   (new file)");
    gotoxy(57,0); puts("Line "); putn(ln,0); puts("  Col "); putn(col+1,0); gotoxy(76,0); puts(ins ? "INS" : "OVR");
}
int labels() { gotoxy(0,24); puts("\x90 Save   \x80\x90 Find   \x80\x90 Next   \x80\x90 Goto   \x80\x90 Cut    \x80\x90 Paste  \x80\x90 Help   \x80\x90 Quit   "); }
int bol(int p) { while (p) { if (get(p-1) == 10) break; p--; } return p; }
int eol(int p) { int l; l = len(); while (p < l) { if (get(p) == 10) break; p++; } return p; }
int colof(int s, int p) { int x; x = 0; while (s < p) { if (get(s) == 9) x = (x+8) & 0xFFF8; else x++; s++; } return x; }
int atcol(int s, int c) {                                  // Position in Zeile s zur Spalte c
    int x, l, k; x = 0; l = len();
    while (s < l && x < c) { k = get(s); if (k == 10) break; if (k == 9) x = (x+8) & 0xFFF8; else x++; if (x > c) break; s++; }
    return s;
}
int full_;
int place() {                                              // Cursor sichtbar machen
    int n, p;
    ls = bol(cur); col = colof(ls, cur);
    n = hs; if (col < hs) hs = col & 0xFFF0; if (col >= hs + 80) hs = (col - 64) & 0xFFF0; if (col < 80) hs = 0; if (n != hs) full_ = 1;
}
int down1() { int e; e = eol(cur); if (e >= len()) return 0; cur = e+1; ln++; return 1; }
int up1() { int s; s = bol(cur); if (s == 0) return 0; cur = bol(s-1); ln--; return 1; }
int mvdown() { if (!down1()) return 0; cur = atcol(cur, want); if (++crow >= ROWS) { crow--; top = eol(top)+1; scrup(); } return 1; }
int mvup() { if (!up1()) return 0; cur = atcol(cur, want); if (crow) crow--; else { top = bol(cur); scrdn(); } return 1; }
int scrup() { int i, a; if (later) { full_ = 1; return; } for (i = 1; i < ROWS; i++) cprow(i, i+1); pend = ROWS; }
int scrdn() { int i; if (later) { full_ = 1; return; } for (i = ROWS; i > 1; i--) cprow(i, i-1); pend = 1; }
int pend;                                                  // nachzuzeichnende Zeile
int cprow(int d, int s) { d = rowadr(d) - 1; s = rowadr(s); asm {
    LDA d ; STA C ; LDA s ; STA D ; LDB =-39
c1: WWD A,I ; PWC A,I ; RIB c1 } }
int recenter() {                                           // cur beliebig gesprungen
    int i, p; p = bol(cur); for (i = 0; i < ROWS/2 && p; i++) p = bol(p-1); top = p; crow = i; full_ = 1;
}
int count() { int i, n; n = 1; for (i = 0; i < cur; i++) if (get(i) == 10) n++; ln = n; }
int ask(int q, int buf, int max) {
    int r; fillw(SCR, 40, 0x2020); *SCR = 0x9020; *(SCR+39) = 0x2080; gotoxy(1,0); puts(q); r = readline(buf, max); return r;
}
int lc(int c) { if (c >= 'A' && c <= 'Z') return c + 32; return c; }
int next() {
    int i, k, l, c; if (*pat == 0) return; l = len(); c = lc(ldb(pat,0));
    for (i = cur+1; i < l; i++) if (lc(get(i)) == c) {
        for (k = 1; ldb(pat,k); k++) { if (i+k >= l) break; if (lc(get(i+k)) != lc(ldb(pat,k))) break; }
        if (ldb(pat,k) == 0) { cur = i; count(); recenter(); return; }
        if (kbhit()) break;
    }
    msg = "Not found"; beep();
}
int cut() {
    int e, i; e = eol(ls); if (e < len()) e++; cur = ls; if (e == cur) return;
    if (!cutok) clipn = 0;
    for (i = cur; i < e && clipn < 4095; i++) stb(clip, clipn++, get(i));
    delch(e - cur); full_ = 1; cutok = 2;
}
int paste() { int i; cur = ls; for (i = 0; i < clipn; i++) { if (insch(ldb(clip,i))) break; if (ldb(clip,i) == 10) { ln++; if (crow < ROWS-1) crow++; else top = eol(top)+1; } } full_ = 1; }
int help() {
    cls(); puts("EDIT - keys\n\n arrows            move            SHIFT-left/right  start / end of line\n PREV/NEXT PAGE    page up/down    SHIFT-up/down     start / end of text\n");
    puts(" ROLL UP/DOWN      scroll          INS CHAR          insert / overwrite\n DEL CHAR          delete          CLR LINE          cut line\n\n");
    puts(" Softkeys (below the screen) or CTRL keys:\n  Save CTRL-S    Find CTRL-F    Next CTRL-N    Goto line CTRL-G\n  Cut  CTRL-K    Paste CTRL-V   Help SK7       Quit CTRL-Q\n\n");
    puts(" Cut several lines in a row to collect them, then Paste them elsewhere.\n\nPress any key"); getkey(); labels(); full_ = 1;
}
int main() {
    int c, i, n, p, oc;
    if (token(fname) == 0) { puts("File name: "); if (readline(fname, 60) == 0) return; }
    if (load()) return;
    cls(); labels(); ln = 1; full_ = 1; cur = 0; top = 0;
    if (!neu) msg = "(CTRL-Q or SK8 = quit)";
    while (1) {
        place();
        if (full_ || (later && !kbhit())) { full_ = 0; pend = 0; redraw(); }
        if (pend) { p = top; for (i = 1; i < pend; i++) p = eol(p)+1; if (pend != crow+1) show(pend, p); else show(pend, ls); pend = 0; }
        if (!kbhit()) status();
        gotoxy(col - hs, crow+1);
        c = getkey(); oc = cutok; if (cutok) cutok--;
        switch (c) {
        case K_LEFT: if (cur) { if (get(cur-1) == 10) { want = 0xFFF; mvup(); } else cur--; } want = colof(bol(cur),cur); break;
        case K_RIGHT: if (cur < len()) { if (get(cur) == 10) { want = 0; mvdown(); } else cur++; } want = colof(bol(cur),cur); break;
        case K_UP: mvup(); break;
        case K_DOWN: mvdown(); break;
        case K_RUP: mvdown(); break;
        case K_RDN: mvup(); break;
        case K_SLEFT: cur = ls; want = 0; break;
        case K_SRIGHT: cur = eol(cur); want = colof(ls,cur); break;
        case K_SUP: cur = 0; top = 0; crow = 0; ln = 1; want = 0; full_ = 1; break;
        case K_SDOWN: cur = len(); count(); recenter(); want = 0; break;
        case K_PGDN: for (i = 0; i < ROWS-1; i++) { if (!down1()) break; if (crow < ROWS) { } p = eol(top); if (p < len()) top = p+1; }
                     p = top; crow = 0; n = bol(cur); while (p < n) { p = eol(p)+1; crow++; } cur = atcol(n, want); full_ = 1; break;
        case K_PGUP: for (i = 0; i < ROWS-1; i++) { if (!up1()) break; if (top) top = bol(top-1); }
                     p = top; crow = 0; n = bol(cur); while (p < n) { p = eol(p)+1; crow++; } cur = atcol(n, want); full_ = 1; break;
        case K_INS: ins = !ins; break;
        case K_DEL: if (cur < len()) { n = get(cur); delch(1); if (n == 10) full_ = 1; else pend = crow+1; } break;
        case 127:
        case 8: if (cur) { n = get(cur-1);
                    if (n == 10) { cur--; ln--; if (crow) crow--; else top = bol(cur); delch(1); full_ = 1; }
                    else { cur--; delch(1); pend = crow+1; } want = colof(bol(cur),cur); } break;
        case 13: if (!insch(10)) { ln++; want = 0; if (crow < ROWS-1) crow++; else top = eol(top)+1; full_ = 1; } break;
        case K_CLRL: case 11: case K_F1+4: cutok = oc; cut(); break;
        case 22: case K_F1+5: paste(); break;
        case 19: case K_F1: save(); break;
        case 6: case K_F1+1: if (ask("Find: ", pat, 40)) next(); break;
        case 14: case K_F1+2: next(); break;
        case 7: case K_F1+3: if (ask("Go to line: ", num, 6)) { n = 0; for (i = 0; ldb(num,i); i++) n = n*10 + ldb(num,i) - '0'; cur = 0; ln = 1; while (ln < n) if (!down1()) break; recenter(); want = 0; } break;
        case K_F1+6: help(); break;
        case 17: case 3: case K_F1+7:
            if (dirty) { fillw(SCR, 40, 0x2020); *SCR = 0x9020; *(SCR+39) = 0x2080; gotoxy(1,0); puts("Save changes (Y/N, other key = continue)? "); n = getkey() | 32;
                if (n == 'y') { if (save()) break; } else if (n != 'n') break; }
            cls(); return;
        default:
            if (c == 9 || (c >= 32 && c < 127)) {
                if (!ins && cur < len()) if (get(cur) != 10) delch(1);
                insch(c); pend = crow+1; want = colof(ls,cur);
            }
        }
    }
}
