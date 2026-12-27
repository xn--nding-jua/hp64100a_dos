// HP-IB ueber PHI-Chip; CS/80 (HP 79xx) und AMIGO (HP 9895A)
// PHI-Register: 0 IntCond 1 IntMask 2 FIFO 3 Status 4 Control 5 Adresse 6 PP-Maske 7 PP-Sinn
const T_NONE=0, T_FLP=1, T_CS80=2, T_AMIGO=3;
int phtmo, hpn, hto, hto1 = 1;  // hto: Zeitlimit fuer hin in 0,25 s
int phw(int r, int v) { out(7,2,r<<8); out(7,1,v); }
int phr(int r) { out(7,2,r<<8); return in(7,1); }
int hpinit() {
    int i;
    i = in(7,2) & 7;
    phw(5,0); phw(6,0); phw(7,0); phw(4,1);
    for (i = 0; i < 16; i++) phr(2);
    phw(1,0x3FFE); phw(0,0xFFFF);          // Reg. 0 zeigt nur freigegebene Bits
    phw(5,0x80 | (in(7,2) & 7));
    phw(4,0x12); wait(2); phw(4,2); wait(2);
}
// Ausgabe in den FIFO; phtmo=1 bei Zeitueberschreitung
int phout(int v) { asm {
    LDA =7 ; STA PA ; LDB =1
w1: SHS w2 ; RIB w1 ; LDA =1 ; STA phtmo ; RET 1
w2: LDA v ; STA R5 } }
int phsel() { phw(4,2); out(7,2,0x200); }
int hlisten(int adr, int sec) { phsel(); phout(0x403F); phout(0x405E); phout(0x4020+adr); phout(0x4060+sec); }
int htalk(int adr, int sec, int cnt) { phsel(); phout(0x403F); phout(0x403E); phout(0x4040+adr); phout(0x4060+sec); phout(cnt); }
int hend() { phsel(); phout(0x403F); }      // UNL
int hunt() { phsel(); phout(0x405F); }      // UNT
int hreset() { hpinit(); phtmo = 0; }
int hwaitpp(int adr, int tm) {              // Parallel Poll abwarten; 0 = ok
    int t; phw(6, 0x80 >> adr); phw(7,0); t = tick;
    while (!(phr(0) & 0x20)) if (phtmo || tick - t > tm) return 1;
    return 0;
}
int hin(int buf) { hto1 = hto; asm {                    // Daten bis Ende (EOI/Zaehler) nach buf
    LDA buf ; SAL 1 ; ADA =-1 ; STA D ; DBU ; LDA buf ; SAM h0 ; DBL
h0: LDA =7 ; STA PA ; LDA =0x400 ; STA R6 ; CLA ; STA R5
h1: LDA =0x200 ; STA R6 ; JMP h3
h2: PBD R5,I
h3: SHS h2
h5: LDB =0xC000
h4: CLA ; STA R6 ; LDA R5 ; RAR 2 ; RLA h1 ; SAM h9 ; RIB h4 ; DSZ hto1 ; JMP h5
    LDA =1 ; STA phtmo
h9: LDA D ; STA hpn } }
int hout(int buf, int n) { asm {            // n Bytes mit EOI am Ende
    LDA buf ; SAL 1 ; STA C ; CBU ; LDA buf ; SAM h0 ; CBL
h0: LDA =7 ; STA PA ; CLA ; LDB n ; CPB =1 ; JMP h3 ; TCB ; ADB =2
h1: SHC h2 ; WBC R5,I ; CLA ; RIB h1
h3: SHS h4 ; ADA =1 ; RZA h3 ; JMP h6
h2: ADA =1 ; RZA h1
h6: LDA =1 ; STA phtmo ; RET 1
h4: WBC A,I ; IOR =0x8000 ; STA R5 } }

int hb[16];
int hident(int adr) {                       // HP-IB "Identify"; 0 = kein Geraet
    hb[0] = 0; phtmo = 0; phsel();
    phout(0x403F); phout(0x403E); phout(0x405F); phout(0x4060+adr); phout(0x8002);
    hto = 1; hin(hb); hto = 10; if (phtmo) { hreset(); return 0; }
    hunt(); return hb[0];
}
int hcmd(int adr, int sec, int n) { hlisten(adr, sec); hout(hb, n); hend(); return phtmo; }
int hstat1(int adr) {                       // QSTAT/DSJ (1 Byte)
    int r; htalk(adr, 0x10, 0x8001); hin(hb); r = hb[0] >> 8; hunt();
    return phtmo ? 0xFF : r;
}
// ---- allgemeine Geraete (fuer Programme); wer 0,25 s mal tm nicht antwortet, wird per IFC abgehaengt
int hidle() { int t; t = tick; while (!(phr(0) & 2)) if (phtmo || tick - t > 50) { hreset(); return 1; } return 0; }
int hsend(int adr, int sec, int buf, int n) {
    phtmo = 0; phsel(); phout(0x403F); phout(0x405E); phout(0x4020+adr); if (sec != 0xFFFF) phout(0x4060+sec);
    hout(buf, n); hend(); return hidle();
}
int hget(int buf, int tm) { hto = tm; hin(buf); hto = 10; if (phtmo) { hreset(); return 0xFFFF; } hunt(); return hpn - (buf<<1) + 1; }
int hrecv(int adr, int sec, int buf, int tm) {
    phtmo = 0; phsel(); phout(0x403F); phout(0x403E); phout(0x4040+adr); if (sec != 0xFFFF) phout(0x4060+sec); phout(0x8000);
    return hget(buf, tm);
}
int hbus(int op, int adr) {
    int r;
    if (op == 0) { r = hident(adr); return r ? r : 0xFFFF; }
    if (op == 4) return (phr(0) >> 4) & 1;
    phtmo = 0; phsel(); phout(0x403F);
    if (op == 1) {
        phout(0x403E); phout(0x4018); phout(0x4040+adr); phout(0x8001); r = hget(hb, 1);
        phsel(); phout(0x4019); if (hidle()) return 0xFFFF; return r == 0xFFFF ? r : hb[0] >> 8;
    }
    phout(0x4020+adr); phout(op == 2 ? 0x4004 : 0x4008); phout(0x403F); return hidle();
}
// ---- CS/80
int cserr[10];
int csinit(int adr) {
    int i;
    hb[0] = 0x0800; hcmd(adr, 0x12, 1);     // Channel independent clear
    if (hwaitpp(adr, 500)) { hreset(); return 1; }
    for (i = 0; i < 4; i++) {
        if (hstat1(adr) == 0) return 0;
        hb[0] = 0x200D; hcmd(adr, 5, 2);    // Unit 0, Request Status (loescht Fehler). Nie nur 1 Byte: HPDrive verliert solche Kommandos
        if (hwaitpp(adr, 500)) break;
        htalk(adr, 14, 0xC000); hin(cserr); hunt();
        if (hwaitpp(adr, 500)) break;
    }
    hreset(); return 1;
}
int csio(int adr, int wr, int hi, int lo, int buf, int n) {   // n = Anzahl 256-Byte-Bloecke
    phtmo = 0;
    hb[0] = 0x2010; hb[1] = 0; hb[2] = hi; hb[3] = lo;
    // Bytes: 20 10 | 00 00 | hi hi | lo lo | 18 LL LL LL LL op
    hb[4] = 0x1800; hb[5] = n; hb[6] = wr ? 2 : 0;       // Laenge = n*256
    if (hcmd(adr, 5, 14) || hwaitpp(adr, 500)) { hreset(); return 1; }
    if (wr) { hlisten(adr, 14); hout(buf, n<<8); hend(); }
    else { htalk(adr, 14, 0xC000); hin(buf); hunt(); }
    if (phtmo || hwaitpp(adr, 1000)) { hreset(); csinit(adr); return 1; }
    if (!wr && hpn != (buf<<1) + (n<<8) - 1) { hstat1(adr); return 1; }      // zu wenig Daten
    if (hstat1(adr)) { csinit(adr); return 1; }
    return 0;
}
int csdesc(int adr) {                       // Describe: letzte Blockadresse (Bytes 32..35) nach cserr
    phtmo = 0; hb[0] = 0x2035; if (hcmd(adr, 5, 2) || hwaitpp(adr, 500)) { hreset(); return 1; }
    fillw(dsc, 32, 0); htalk(adr, 14, 0xC000); hin(dsc); hunt(); if (phtmo || hwaitpp(adr, 500)) { hreset(); return 1; }
    return hstat1(adr);
}
int dsc[32];
// ---- AMIGO (HP 9895A, 8 Zoll: 77 x 2 x 30 x 256)
int amstat(int adr, int un) {
    hb[0] = 0x0300 | un; hcmd(adr, 8, 2); if (hwaitpp(adr, 150)) return 1;
    htalk(adr, 8, 0x8004); hin(hb); hunt(); return hwaitpp(adr, 150);
}
int amio(int adr, int un, int wr, int blk, int buf) {
    int try, t;
    for (try = 0; try < 4; try++) {
        phtmo = 0; t = blk / 30;
        hb[0] = 0x0200 | un; hb[1] = t >> 1; hb[2] = (t&1)<<8 | (blk - t*30);
        hcmd(adr, 8, 6); if (hwaitpp(adr, 150)) { hreset(); return 1; }
        if (hstat1(adr) == 0) {
            if (wr) {
                hb[0] = 0x0800 | un; hcmd(adr, 9, 2); if (hwaitpp(adr, 150)) { hreset(); return 1; }
                hlisten(adr, 0); hout(buf, 256); hend();
            } else {
                hb[0] = 0x0500 | un; hcmd(adr, 10, 2); if (hwaitpp(adr, 150)) { hreset(); return 1; }
                htalk(adr, 0, 0x8000); hin(buf); t = hpn; hunt();        // kein DSJ vor der Datenphase!
            }
            if (phtmo || hwaitpp(adr, 150)) { hreset(); return 1; }
            if (hstat1(adr) == 0 && (wr || t == (buf<<1) + 255)) return 0;
        }
        amstat(adr, un);
    }
    return 1;
}
