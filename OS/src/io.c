// Interrupts, Bildschirm, Tastatur, RS-232, Speicherbaenke
const SCR = 0xFA18, CRTC = 0x8000, CRTP = 0x8001;
const K_UP=0x80, K_DOWN=0x81, K_LEFT=0x82, K_RIGHT=0x83, K_PGUP=0x84, K_PGDN=0x85, K_RUP=0x86, K_RDN=0x87,
      K_INS=0x88, K_DEL=0x89, K_F1=0x8A, K_RECALL=0x92, K_CLRL=0x93, K_SUP=0x94, K_SDOWN=0x95, K_SLEFT=0x96, K_SRIGHT=0x97;
const HZ = 50;                      // Netzfrequenz = Zeitbasis

int ia, ib, ic_, iraw;              // Interrupt-Sicherung
int tick, tick2, sec_, min_, hour_, day_ = 1, mon_ = 1, year_ = 2026;
int kst[128]; int kbuf[32]; int kin, kout, kshift, kctrl, kcaps, krep, krept;
int cx, cy, ca, brk, outh = 0xFFFF;
int sbuf[1024]; int sin, sout, sovr;
int mlen[] = {31,28,31,30,31,30,31,31,30,31,30,31};

int kput(int c) {
    if (c == 3) brk = 1;
    if (((kin+1)&31) != kout) { kbuf[kin] = c; kin = (kin+1)&31; }
}
int kevent() {
    int c, dn, m;
    c = iraw & 127; dn = iraw & 128;
    kst[c] = dn; m = keymap[c]; if (c == 127) m = 0x8484;
    if (m == 0) return;
    c = m >> 8;
    if (c >= 0xF0) {
        if (c == 0xF0) kctrl = dn;
        else if (c == 0xF1) kshift = dn;
        else if (dn) kcaps = !kcaps;
        return;
    }
    if (!dn) { krept = 0; return; }
    if (kshift) c = m & 255;
    if (kcaps && c >= 'a' && c <= 'z') c = c - 32;
    if (kctrl && c >= 64 && c < 128) c = c & 31;
    krep = c; krept = 25; kput(c);
}
int tevent() {
    tick++;
    if (krept) { krept--; if (krept == 0) { kput(krep); krept = 2; } }
    if (++tick2 >= HZ) {
        tick2 = 0;
        if (++sec_ >= 60) { sec_ = 0;
            if (++min_ >= 60) { min_ = 0;
                if (++hour_ >= 24) { hour_ = 0; 
                    if (++day_ > mlen[mon_-1] + (mon_ == 2 && (year_&3) == 0)) { day_ = 1;
                        if (++mon_ > 12) { mon_ = 1; year_++; } } } } }
    }
}
int sevent() {
    int n; n = (sin+1) & 1023;
    if (n != sout) { sbuf[sin] = iraw & 255; sin = n; } else sovr++;
}
interrupt kbirq { asm {
    STA ia ; STB ib ; LDA =0 ; SEC a1 ; LDA =1
a1: STA ic_ ; LDA R4 ; STA iraw ; JSM kevent
    SEC a2,C
a2: LDA ic_ ; SZA a3 ; SEC a3,S
a3: LDA ia ; LDB ib ; RET 0,P } }
interrupt tkirq { asm {
    STA ia ; STB ib ; LDA =0 ; SEC a1 ; LDA =1
a1: STA ic_ ; LDA R4 ; JSM tevent
    SEC a2,C
a2: LDA ic_ ; SZA a3 ; SEC a3,S
a3: LDA ia ; LDB ib ; RET 0,P } }
interrupt srirq { asm {
    STA ia ; STB ib ; LDA =0 ; SEC a1 ; LDA =1
a1: STA ic_ ; LDA R5 ; STA iraw ; JSM sevent
    SEC a2,C
a2: LDA ic_ ; SZA a3 ; SEC a3,S
a3: LDA ia ; LDB ib ; RET 0,P } }
interrupt noirq { asm { RET 0,P } }

int irqinit() {
    int i;
    for (i = 0xFFF0; i != 0; i++) *i = noirq;
    *0xFFF0 = kbirq; *0xFFF2 = tkirq; *0xFFF6 = srirq;
    asm { LDA =0xFFF0 ; STA IV }
    i = in(0,0); out(12,0,0x45);
    asm { EIR }
}
int getticks() { return tick; }
int wait(int n) { int t; t = tick; while (tick - t < n) ; }

int beep() { out(9,0,0); }
int bank(int n) { if (n) out(10,2,0x0A00); else out(10,1,0x0A00); }

// ---- Bildschirm
int curs() { *CRTC = 0x80; *CRTP = cx; *CRTP = cy+1; }
int gotoxy(int x, int y) { cx = x; cy = y; ca = SCR + (y<<5) + (y<<3); curs(); }
int fillw(int p, int n, int v) { asm {
    LDB n ; SZB f2 ; TCB ; ADB =1
f1: LDA v ; STA p,I ; ISZ p ; NOP ; RIB f1
f2: NOP } }
int copyw(int d, int s, int n) { asm {      // aufwaerts
    LDA s ; STA D ; LDA d ; ADA =-1 ; STA C ; LDB n ; SZB f2 ; TCB ; ADB =1
f1: WWD A,I ; PWC A,I ; RIB f1
f2: NOP } }
int copydn(int d, int s, int n) { asm {     // abwaerts (ueberlappend d>s)
    LDA s ; ADA n ; ADA =-1 ; STA D ; LDA d ; ADA n ; STA C ; LDB n ; SZB f2 ; TCB ; ADB =1
f1: WWD A,D ; PWC A,D ; RIB f1
f2: NOP } }
int cls() { fillw(SCR, 1000, 0x2020); gotoxy(0,0); }
int scroll() { copyw(SCR, SCR+40, 960); fillw(SCR+960, 40, 0x2020); }
int scr(int c) {
    int p;
    switch (c) {
    case 10: cx = 0; cy++; break;
    case 13: cx = 0; break;
    case 8: if (cx) cx--; break;
    case 7: beep(); return;
    case 9: do scr1(' '); while (cx & 7); break;
    default: scr1(c); return;
    }
    if (cy >= 25) { cy = 24; scroll(); }
    ca = SCR + (cy<<5) + (cy<<3);
}
int scr1(int c) {
    int p; p = ca + (cx>>1);
    if (cx & 1) *p = (*p & 0xFF00) | c; else *p = (*p & 255) | (c << 8);
    if (++cx >= 80) { cx = 0; if (++cy >= 25) { cy = 24; scroll(); } ca = SCR + (cy<<5) + (cy<<3); }
}
int putc(int c) {
    if (outh != 0xFFFF) { if (c == 10) fputc(outh, 13); fputc(outh, c); return; }
    scr(c & 255);
}
int puts(int s) { int i, c; for (i = 0; c = ldb(s,i); i++) putc(c); }
int digs[10];
int put32(int h, int l, int w) {            // 32 Bit dezimal, rechtsbuendig
    int n, r, t; n = 0;
    do {
        r = h % 10; h = h / 10;
        t = (r<<8) | (l>>8); r = t % 10; t = t / 10;
        r = (r<<8) | (l&255); l = (t<<8) + r / 10; digs[n++] = r % 10;
    } while (h || l);
    while (w > n) { putc(' '); w--; }
    while (n) putc('0' + digs[--n]);
}
int putn(int n, int w) { put32(0, n, w); }
int put2(int n) { putc('0' + n/10); putc('0' + n%10); }
int puthex(int n, int d) {
    int k; while (d) { d--; k = (n >> (d<<2)) & 15; putc(k < 10 ? '0'+k : 'A'-10+k); }
}

// ---- Tastatur
int keydown(int k) { return kst[k & 127]; }
int kbhit() { return kin != kout; }
int getkey() {
    int c; curs();
    while (kin == kout) ;
    c = kbuf[kout]; kout = (kout+1) & 31; brk = 0;
    return c;
}
int yes() { int c; c = getkey(); putc(c); putc(10); return (c|32) == 'y'; }
int hist[320]; int hcnt, hpos;               // 8 Zeilen Verlauf
int strlen(int s) { int i; for (i = 0; ldb(s,i); i++) ; return i; }
int upc(int c) { if (c >= 'a' && c <= 'z') return c-32; return c; }
int strcmp(int a, int b) {                  // ohne Gross/Klein; 0 = gleich
    int i, c; i = 0;
    do { c = upc(ldb(a,i)); if (c != upc(ldb(b,i))) return 1; i++; } while (c);
    return 0;
}
int readline(int buf, int max) {
    int x0, n, p, c, i, h, y0;
    x0 = cx; y0 = cy; n = 0; p = 0; h = hcnt;
    if (max > 79 - x0) max = 79 - x0;
    fillw(buf, (max>>1)+1, 0);
    while (1) {
        gotoxy(x0+p, y0); c = getkey();
        if (c == 13) break;
        if (c == 3) { n = 0; puts("^C"); break; }
        if (c == K_LEFT) { if (p) p--; continue; }
        if (c == K_RIGHT) { if (p < n) p++; continue; }
        if (c == K_SLEFT) { p = 0; continue; }
        if (c == K_SRIGHT) { p = n; continue; }
        if (c == K_UP || c == K_RECALL || c == K_DOWN || c == K_CLRL || c == 27) {
            if (c == K_DOWN) { if (h < hcnt) h++; } else if (c != K_CLRL && c != 27) { if (h && h + 8 > hcnt) h--; }
            for (i = 0; i < n; i++) { gotoxy(x0+i, y0); scr1(' '); }
            n = 0; p = 0; fillw(buf, (max>>1)+1, 0);
            if (h < hcnt && c != K_CLRL && c != 27) {
                copyw(buf, hist + (h&7)*40, (max>>1)+1); stb(buf, max, 0);
                n = strlen(buf); p = n; gotoxy(x0, y0); for (i = 0; i < n; i++) scr1(ldb(buf,i));
            }
            continue;
        }
        if (c == 8 || c == 127) { if (p == 0) continue; p--; c = K_DEL; }
        if (c == K_DEL) {
            if (p >= n) continue;
            for (i = p; i < n; i++) stb(buf, i, ldb(buf,i+1));
            n--;
        } else {
            if (c < 32 || c >= 128 || n >= max) continue;
            for (i = n; i > p; i--) stb(buf, i, ldb(buf,i-1));
            stb(buf, p, c); n++; stb(buf, n, 0);
            p++; gotoxy(x0+p-1, y0); scr1(c);
        }
        gotoxy(x0+p, y0); for (i = p; i < n; i++) scr1(ldb(buf,i)); 
        if (c == K_DEL) scr1(' ');
    }
    stb(buf, n, 0); gotoxy(x0+n, y0); scr(10);
    if (n) { copyw(hist + (hcnt&7)*40, buf, 40); hcnt++; }
    return n;
}

// ---- RS-232 (8251); Baudrate ist per Schalter fest eingestellt
int serctl(int v) { out(5,0,v); wait(1); }
int serinit(int mode) { serctl(0); serctl(0); serctl(0); serctl(0x40); serctl(mode); serctl(0x37); sin = 0; sout = 0; sovr = 0; }
int serget() {                              // 0xFFFF = nichts da
    int c; if (sin == sout) return 0xFFFF;
    c = sbuf[sout]; sout = (sout+1) & 1023; return c;
}
int serput(int c) {                         // 0 = ok, 1 = Zeitueberschreitung (kein CTS)
    int t; t = tick;
    while (!(in(6,0) & 1)) if (tick - t > 150) return 1;
    out(5,1,c); return 0;
}
int serstat() { return in(6,0); }
