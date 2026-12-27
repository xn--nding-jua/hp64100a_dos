// Interne 5,25-Zoll-Laufwerke: FD1791 mit DMA. 35 Spuren x 2 Seiten x 16 Sektoren (0..15) x 256 Byte
int fltrk[2] = {0xFF, 0xFF}; int flon, fltime, flerr;
int fw(int r, int v) { out(4,1, 0x0C00 | ((~r&3)<<8) | v); asm { NOP } }
int fr(int r) { out(4,1, 0x0400 | ((~r&3)<<8)); asm { NOP } return in(4,1) & 255; }
int fdrv(int d, int s) { out(4,1, 0x0800 | (s ? 0 : 0x80) | (d == 0 ? 0x08 : 0x01)); }   // Motoren an, Laufwerk waehlen
int floff() { if (flon) { out(4,1, 0x081B); flon = 0; } }      // Motoren aus, nichts gewaehlt
int flwait(int tm) {                         // Kommandoende abwarten
    int t; t = tick; wait1();
    while (fr(0) & 1) if (tick - t > tm) { fw(0,0xD0); return 0xFF; }
    return fr(0);
}
int wait1() { asm { LDB =-60 
a: RIB a } }
int flready(int d) {                         // 0 = bereit
    int t, b;
    if (!flon) { fdrv(d,0); flon = 1; wait(40); fltrk[0] = 0xFF; fltrk[1] = 0xFF; }
    fdrv(d,0); b = d ? 0x0800 : 0x0100; t = tick;
    do { out(4,1,0x0000); asm { NOP } if (!(in(4,1) & b)) { fltime = tick; return 0; } } while (tick - t < 50);
    return 1;
}
int flio(int d, int wr, int blk, int buf, int n) {   // n Bloecke
    int t, s, side, k, st, try;
    if (flready(d)) { flerr = 1; return 1; }
    while (n) {
        t = blk >> 5; side = (blk>>4) & 1; s = blk & 15; k = 16 - s; if (k > n) k = n;
        for (try = 0; ; try++) {
            if (try == 5) { fltime = tick; return 1; }
            fdrv(d, side); wait1();
            if (fltrk[d] == 0xFF || try == 3) { fw(0,0x0C); flwait(150); fltrk[d] = 0; }
            fw(1, fltrk[d]);
            if (fltrk[d] != t) { fw(3,t); fw(0,0x1C); st = flwait(150); if (st & 0x18) { fltrk[d] = 0xFF; continue; } fltrk[d] = t; }
            fw(2, s);
            asm { LDA =4 ; STA DMAPA ; LDA buf ; STA DMAMA ; LDA k ; SAL 7 ; ADA =-1 ; STA DMAC }
            if (wr) { asm { SDO ; DMA } out(4,1, 0x6F00 | 0xB2 | (side<<3)); }
            else { asm { SDI ; DMA } out(4,1, 0x2F00 | 0x92 | (side<<3)); }
            st = fldma(s + k);
            asm { DDR }
            if (st == 0) break; flerr = st;
            if (st & 0x40) { fltime = tick; return 2; }         // schreibgeschuetzt
        }
        blk = blk + k; n = n - k; buf = buf + (k<<7);
    }
    fltime = tick; return 0;
}
int fldma(int s) {                               // wartet auf DMA-Ende, beendet Mehrsektor-Kommando
    int t, st; t = tick;
    // waehrend der DMA darf das Interface-Register nicht angefasst werden: nur den Zaehler beobachten
    while (!(*13 & 0x8000)) if (tick - t > 75) { st = fr(0); fw(0,0xD0); wait1(); out(4,1,0x9000); return (st & 0xDC) | 0x10; }
    wait1();                                // letztes Byte und Pruefsumme laufen noch
    // Das Sektorregister erreicht s, sobald der letzte Sektor fertig ist. Dann sofort abbrechen, sonst
    // sucht der FDC den Folgesektor und wuerde ihn beim Schreiben zerstoeren.
    while (fr(2) != s && (fr(0) & 1)) if (tick - t > 75) break;
    st = fr(0); fw(0,0xD0); wait1(); out(4,1,0x8000);
    if (st & 1) return 0;
    return st & 0x5C;
}

// Ganze Spur schreiben (Formatieren). buf = n Woerter Spurabbild mit den FD1791-Steuerbytes F5/F6/F7/FE/FB, etwas kuerzer als eine
// Umdrehung: den Rest bis zum Index fuellt der FDC mit Nullen und meldet dabei "Lost Data" (kein Fehler).
// 0 = ok, 1 = nicht bereit / Fehler, 2 = schreibgeschuetzt
int fltrack(int d, int t, int side, int buf, int n) {
    int st, t0;
    if (flready(d)) return 1;
    fdrv(d, side); wait1();
    if (t == 0 || fltrk[d] == 0xFF) { fw(0,0x08); st = flwait(150); if (!(st & 4)) return 1; fltrk[d] = 0; }   // ohne Pruefung: Spur ist leer
    if (fltrk[d] != t) { fw(1,fltrk[d]); fw(3,t); fw(0,0x18); st = flwait(150); fltrk[d] = t; wait(2); }
    fw(1,t);
    asm { LDA =4 ; STA DMAPA ; LDA buf ; STA DMAMA ; LDA n ; ADA =-1 ; STA DMAC ; SDO ; DMA }
    out(4,1, 0x6F00 | 0xF4); t0 = tick; st = 0;
    while (!(*13 & 0x8000)) if (tick - t0 > 75) { st = 1; break; }
    wait1();
    if (st) { st = fr(0); fw(0,0xD0); wait1(); }
    else st = flwait(75) & 0x60;
    out(4,1,0x8000); asm { DDR }
    fltime = tick; if (st & 0x40) return 2; return st != 0;
}
