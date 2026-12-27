// Laufzeitteil fuer uebersetzte BASIC-Programme (BIN\BASIC.RTL). BASIC.PRG haengt den erzeugten Maschinencode dahinter.
// Kopfworte: 800E = Einsprung des BASIC-Programms, 800F = unterste Adresse der Felder und Zeichenketten.
// Uebergabe: A = letzter (einziger) Operand, B = linker Operand, Ergebnis in A. Adressen verteilt tools/mkrt.py.
include "sys.c"
const FPT = 0xFFAA, SL = 40, SMAX = 79;            // Sprungtabelle in der Base Page; Zeichenkette = 40 Woerter
int ln, adr, ix, p2, dbase, dend, t0_, t1_, t2_, t3_, t4_, t5_, t6_, t7_;
int p0, p1, savr, col, sp, gp, cc, dptr, ipos, rs, ofil;
int sst[320]; int gst[40]; int ibuf[42]; int fh[5]; int la[5]; int nb[6]; int gbuf[130]; int gd[30]; int tmo, res, errv;
int rtab[] = { f_mul, f_div, f_mod, f_lt, f_eq, f_xor, f_fors, f_idx, f_idx2, f_abs, f_sgn, f_rnd, f_sqr, f_inkeys, f_timer,
  f_spush, f_slit, f_scat, f_scmp, f_sstore, f_slen, f_sasc, f_sval, f_schr, f_sstr, f_smid, f_sleft, f_sright, f_sup, f_sinstr, f_shex, f_srep,
  f_sprint, f_pnum, f_pcom, f_nl, f_tab, f_iline, f_inum, f_istr, f_irest, f_fline, f_rnum, f_rstr, f_open, f_close, f_outsel, f_outoff, f_eof,
  f_gosub, f_ret, f_chk, f_end, f_cls, f_locate, f_sleep, f_randz, f_keydown, f_beep,
  f_output, f_enter, f_gctl, f_spoll, f_srq, f_timeout, f_onerr, f_err, f_scale, f_decs };

int main() {
    int i, u;
    asm { LDA R ; STA savr }
    for (i = 0; i < 69; i++) *(FPT+i) = rtab[i];
    u = *0x800F; fillw(u, 0xB800 - u, 0); fillw(BPV, FPT - BPV, 0);
    tmo = 12; res = 0; errv = 0; fillw(gd,30,0); ofil = NONE; rs = getticks() | 1; fillw(fh, 5, NONE);
    u = *0x800E; callp(u);
}
int f_end() {
    int i; f_outoff(); for (i = 1; i < 5; i++) fclos1(i);
    if (col) putc(10);
    asm { LDA savr ; STA R ; RET 1 }
}
int fail(int m) { f_outoff(); if (col) putc(10); col = 0; puts(m); puts(" in line "); putn(ln,0); putc(10); f_end(); }
int failr(int c, int m) { if (res) errv = c; else fail(m); }                        // nach ON ERROR RESUME NEXT nur merken, siehe ERR
int f_chk() { if (++cc & 15) return; if (brk()) fail("Break"); }

// ---- Zahlen (mit Vorzeichen, 16 Bit)
int f_mul() { asm { STA p1 ; STB p0 } return p0 * p1; }
int sdiv() { int s; if (p1 == 0) fail("Division by zero"); s = p0 ^ p1; if (neg(p0)) p0 = -p0; if (neg(p1)) p1 = -p1; return s; }
int f_div() { int s; asm { STA p1 ; STB p0 } s = sdiv(); p0 = p0 / p1; return neg(s) ? -p0 : p0; }
int f_mod() { int s; asm { STA p1 ; STB p0 } s = p0; sdiv(); p0 = p0 % p1; return neg(s) ? -p0 : p0; }
int f_lt() { asm { ADA =0x8000 ; STA p1 ; ADB =0x8000 ; STB p0 } return p0 < p1 ? 0xFFFF : 0; }
int f_eq() { asm { STA p1 ; CPB p1 ; JMP e1 ; CLA ; RET 1
e1: CLA ; CMA } }
int f_xor() { asm { STA p1 ; STB p0 } return p0 ^ p1; }
int f_fors() { asm { STA p1 ; STB p0 }                 // B = Grenze, A = Zaehler, p2 = Schritt: fertig?
    p0 = p0 + 0x8000; p1 = p1 + 0x8000; return neg(p2) ? p1 < p0 : p0 < p1; }
int f_idx() { int r;                                   // JSM idx ; WORD Groesse, Basis, Elementlaenge
    asm { STA p1 ; LDA R,I ; STA r ; ADA =3 ; STA R,I }
    if (p1 >= *(r+1)) fail("Index out of range"); if (*(r+3) != 1) p1 = p1 * SL; return p1 + *(r+2); }
int f_idx2() { int r;                                  // JSM idx2 ; WORD Groesse1, Groesse2, Basis, Elementlaenge
    asm { STA p1 ; STB p0 ; LDA R,I ; STA r ; ADA =4 ; STA R,I }
    if (p0 >= *(r+1) || p1 >= *(r+2)) fail("Index out of range"); p1 = p1 + p0 * *(r+2); if (*(r+4) != 1) p1 = p1 * SL; return p1 + *(r+3); }
int f_abs() { asm { STA p1 } return neg(p1) ? -p1 : p1; }
int f_sgn() { asm { STA p1 } return neg(p1) ? 0xFFFF : p1 != 0; }
int f_rnd() { int i; asm { STA p1 }                    // 0 .. n-1
    for (i = 0; i < 13; i++) rs = (rs >> 1) ^ (rs & 1 ? 0xB400 : 0);
    if (p1 == 0) return 0; return (rs >> 1) % p1; }
int f_randz() { asm { STA p1 } rs = p1 ? p1 : getticks() | 1; }
int f_sqr() { int r; asm { STA p1 } if (neg(p1)) fail("Illegal argument"); r = 0; while ((r+1) * (r+1) <= p1 && r < 181) r++; return r; }
int f_timer() { return getticks(); }
int f_sleep() { int t; asm { STA p1 } t = getticks(); while (getticks() - t < p1) if (brk()) fail("Break"); }
int f_keydown() { asm { STA p1 } return keydown(p1) ? 0xFFFF : 0; }

// ---- Zeichenketten: Stapel aus Puffern zu 40 Woertern, sp = naechster freier
int top() { return sst + (sp-1) * SL; }
int snew() { int p; if (sp >= 8) fail("String expression too complex"); p = sst + sp * SL; sp++; *p = 0; return p; }
int slen(int s) { int i; for (i = 0; ldb(s,i); i++) ; return i; }
int scpy(int d, int s) { int i; i = 0; while (i < SL) { *d = *s; if ((*s & 255) == 0 || *s < 256) return; d++; s++; i++; } }
int f_spush() { int s; asm { STA s } scpy(snew(), s); }
int f_slit() { int r; asm { LDA R,I ; STA r } *0xFFA9 = *(r+1); asm { LDA r ; ADA 0xFFA9 ; ADA =1 ; STA R,I } scpy(snew(), r+2); }   // JSM slit ; WORD n ; n Woerter
int f_scat() { int a, b, n, i, c; b = top(); sp--; a = top(); n = slen(a);
    for (i = 0; c = ldb(b,i); i++) { if (n >= SMAX) fail("String too long"); stb(a,n++,c); } stb(a,n,0); }
int f_scmp() { int a, b, i, c, d; b = top(); sp--; a = top(); sp--;
    for (i = 0; 1; i++) { c = ldb(a,i); d = ldb(b,i); if (c != d) return c < d ? 0xFFFF : 1; if (c == 0) return 0; } }
int f_sstore() { int d; asm { STA d } sp--; scpy(d, sst + sp * SL); }
int f_slen() { int a; a = top(); sp--; return slen(a); }
int f_sasc() { sp--; return ldb(sst + sp * SL, 0); }
int numb(int s, int i) {                               // Zahl ab Position i lesen; p2 = Position danach
    int c, n, m; while (ldb(s,i) == ' ') i++;
    n = 0; m = 0; c = ldb(s,i); if (c == '-') { m = 1; i++; } else if (c == '+') i++;
    while ((c = ldb(s,i)) >= '0' && c <= '9') { n = n*10 + c - '0'; i++; }
    p2 = i; return m ? -n : n;
}
int f_sval() { int a; a = top(); sp--; return numb(a,0); }
int f_schr() { int p; asm { STA p1 } p = snew(); *p = p1 << 8; }
int f_sstr() { int p, i, n; asm { STA p1 }  p = snew(); i = 0; if (neg(p1)) { stb(p,i++,'-'); p1 = -p1; }
    n = 0; do { stb(nb,n++,'0' + p1 % 10); p1 = p1 / 10; } while (p1); while (n) stb(p,i++,ldb(nb,--n)); stb(p,i,0); }
int f_shex() { int p, i, c; asm { STA p1 } p = snew(); for (i = 0; i < 4; i++) { c = p1 >> 12; p1 = p1 << 4; stb(p,i,c < 10 ? '0'+c : 'A'-10+c); } stb(p,4,0); }
int cut(int a, int n) { int i, l; l = slen(top()); if (n > SMAX) n = neg(n) ? 0 : SMAX; if (a > l) a = l; i = 0; while (i < n && a < l) { stb(top(),i,ldb(top(),a)); i++; a++; } stb(top(),i,0); }
int f_smid() { asm { STA p1 ; STB p0 } if (p0 == 0 || neg(p0)) fail("Illegal argument"); cut(p0-1, p1); }
int f_sleft() { asm { STA p1 } cut(0, p1); }
int f_sright() { int l; asm { STA p1 } l = slen(top()); if (neg(p1)) p1 = 0; cut(p1 < l ? l - p1 : 0, SMAX); }
int f_sup() { int i, c; for (i = 0; c = ldb(top(),i); i++) if (c >= 'a' && c <= 'z') stb(top(),i,c-32); }
int f_sinstr() { int a, b, i, k, c; b = top(); sp--; a = top(); sp--;
    for (i = 0; ldb(a,i); i++) { k = 0; while ((c = ldb(b,k)) && c == ldb(a,i+k)) k++; if (c == 0) return i+1; } return 0; }
int f_srep() { int p, i; asm { STA p1 ; STB p0 } if (p0 > SMAX) fail("String too long"); p = snew(); for (i = 0; i < p0; i++) stb(p,i,p1); stb(p,i,0); }
int f_inkeys() { int p; p = snew(); if (kbhit()) *p = getkey() << 8; }

// ---- Ausgabe
int pc(int c) { putc(c); if (ofil == NONE) { if (c == 10 || c == 13) col = 0; else if (c == 8) { if (col) col--; } else if (c != 7) if (++col >= 80) col = 0; } }
int f_sprint() { int a, i, c; a = top(); sp--; for (i = 0; c = ldb(a,i); i++) pc(c); }
int f_pnum() { asm { STA p1 } if (!neg(p1)) pc(' '); asm { LDA p1 } f_sstr(); f_sprint(); pc(' '); }
int f_pcom() { if (ofil != NONE) { pc(','); return; } do pc(' '); while (col % 14); }
int f_nl() { pc(10); }
int f_tab() { asm { STA p1 } if (p1 > 80) return; while (col + 1 < p1) pc(' '); }
int f_cls() { cls(); col = 0; }
int f_locate() { asm { STA p1 ; STB p0 } p0--; p1--; if (p0 > 24 || p1 > 79) fail("Illegal argument"); gotoxy(p1,p0); col = p1; }
int f_beep() { beep(); }

// ---- Eingabe: eine Zeile in ibuf, Felder mit Komma getrennt
int f_iline() { pc('?'); pc(' '); readline(ibuf,78); col = 0; ipos = 0; if (brk()) fail("Break"); }
int fld() { int c; while ((c = ldb(ibuf,ipos)) && c != ',') ipos++; if (c) ipos++; }
int f_inum() { int n; n = numb(ibuf,ipos); ipos = p2; fld(); return n; }
int f_istr() { int p, i, c, q; p = snew(); i = 0; q = 0; while (ldb(ibuf,ipos) == ' ') ipos++;
    if (ldb(ibuf,ipos) == '"') { q = 1; ipos++; }
    while ((c = ldb(ibuf,ipos)) && c != (q ? '"' : ',')) { stb(p,i++,c); ipos++; } stb(p,i,0); fld(); }
int f_irest() { ipos = 0; scpy(snew(), ibuf); }

// ---- DATA: alle Werte nullterminiert hintereinander ab dbase, dend Bytes
int dat() { int p; if (dptr >= dend) fail("Out of DATA"); p = dptr; while (ldb(dbase,dptr)) dptr++; dptr++; return p; }
int f_rnum() { return numb(dbase, dat()); }
int f_rstr() { int p, a, i, c; a = dat(); p = snew(); i = 0; do { c = ldb(dbase,a++); stb(p,i++,c); } while (c); }

// ---- Dateien #1 bis #4
int fclos1(int n) { int h; h = fh[n]; if (h != NONE) { fh[n] = NONE; if (fclose(h)) return 1; } return 0; }
int fnum(int n) { if (n == 0 || n > 4) fail("Bad file number"); return n; }
int f_open() { int a; asm { STA p1 ; STB p0 } fnum(p1); if (fh[p1] != NONE) fail("File already open"); a = top(); sp--;
    fh[p1] = fopen(a,p0); if (fh[p1] == NONE) { if (res) { errv = 2; return; } f_outoff(); if (col) putc(10); col = 0; perr(); fail("Cannot open file"); }
    if (p0 == 0) la[p1] = fgetc(fh[p1]); }
int f_close() { int i; asm { STA p1 } if (p1) { if (fclos1(fnum(p1))) fail("Disk error"); return; } for (i = 1; i < 5; i++) if (fclos1(i)) fail("Disk error"); }
int isop(int n) { if (fh[fnum(n)] == NONE) fail("File not open"); return fh[n]; }
int f_outsel() { asm { STA p1 } ofil = isop(p1); setredir(ofil); }
int f_outoff() { if (ofil != NONE) { ofil = NONE; setredir(NONE); } }
int f_eof() { asm { STA p1 } isop(p1); return la[p1] == NONE || la[p1] == 26 ? 0xFFFF : 0; }
int f_fline() { int i, c, h; asm { STA p1 } h = isop(p1); if (la[p1] == NONE || la[p1] == 26) fail("Input past end");
    i = 0; while ((c = la[p1]) != NONE && c != 26 && i < SMAX) { la[p1] = fgetc(h); if (c == 10) break; if (c != 13) stb(ibuf,i++,c); }
    stb(ibuf,i,0); ipos = 0; }

// ---- GOSUB:  JSM gosub ; JMP ziel (2 Woerter) ; Ruecksprungstelle
int f_gosub() { int r; f_chk(); asm { LDA R,I ; STA r } if (gp >= 40) fail("GOSUB too deep"); gst[gp] = r + 2; gp++; }
int f_ret() { int r; if (gp == 0) fail("RETURN without GOSUB"); gp--; r = gst[gp]; asm { LDA r ; STA R,I } }

// ---- HP-IB: Laufwerke sind tabu, damit kein BASIC-Programm eine Platte beschaedigt
int gadr(int a) {
    int i; if (a > 29) fail("Bad GPIB address");
    if (gd[a] == 0) { gd[a] = 1; for (i = 2; i < dskind(0,3); i++) if (dskind(i,1) == a) gd[a] = 2; if (gd[a] == 1 && a < 8) if (hbus(0,a) != NONE) gd[a] = 2; }
    if (gd[a] == 2) fail("GPIB address is a disk drive");
}
int noans() { failr(1, "No answer from GPIB device"); }
int f_output() { int a, n; asm { STA p1 ; STB p0 } gadr(p0); a = top(); sp--; n = slen(a); scpy(gbuf,a); if (p1) { stb(gbuf,n,13); stb(gbuf,n+1,10); n = n + 2; } if (n) if (hsend(p0,NONE,gbuf,n)) noans(); }
int f_enter() {
    int n, i, k, c; asm { STA p1 } gadr(p1); *ibuf = 0; ipos = 0; n = hrecv(p1,NONE,gbuf,tmo); if (brk()) fail("Break"); if (n == NONE) { noans(); return; }
    k = 0; for (i = 0; i < n && k < SMAX; i++) { c = ldb(gbuf,i); if (c == 10 || c == 0) break; if (c != 13) stb(ibuf,k++,c); } stb(ibuf,k,0);
}
int f_gctl() { asm { STA p1 ; STB p0 } gadr(p1); if (hbus(p0,p1)) noans(); }
int f_spoll() { int s; asm { STA p1 } gadr(p1); s = hbus(1,p1); if (s == NONE) { noans(); return 0; } return s; }
int f_srq() { return hbus(4,0) ? 0xFFFF : 0; }
int f_timeout() { asm { STA p1 } if (p1 == 0 || p1 > 60) fail("Illegal argument"); tmo = p1 << 2; }
int f_onerr() { asm { STA p1 } res = p1; errv = 0; }
int f_err() { int e; e = errv; errv = 0; return e; }
int f_scale() {                                        // SCALE("+1.234E-01",n) = Wert mal 10^n, gerundet
    int a, i, c, m, v, k, dg, e, es, pt; asm { STA p1 } a = top(); sp--; i = 0;
    while ((c = ldb(a,i)) && c != '+' && c != '-' && c != '.' && (c < '0' || c > '9')) i++;
    m = 0; if (c == '-') m = 1; if (c == '-' || c == '+') i++;
    k = 0; dg = 0; pt = 0;                             // dg Ziffern ohne fuehrende Nullen in gbuf, k = Stellen vor dem Komma
    while (1) { c = ldb(a,i); if (c == '.') { if (pt) break; pt = 1; } else if (c >= '0' && c <= '9') { if (dg || c != '0') { stb(gbuf,dg++,c); if (!pt) k++; } else if (pt) k--; } else break; i++; }
    e = 0; es = 0; if ((c | 32) == 'e') { i++; c = ldb(a,i); if (c == '-') es = 1; if (c == '-' || c == '+') i++; while ((c = ldb(a,i)) >= '0' && c <= '9') { if (e < 1000) e = e*10 + c - '0'; i++; } }
    k = k + p1 + (es ? -e : e); if (dg == 0 || neg(k)) return 0;
    v = 0; if (k > 5) v = 0xFFFF;
    else { for (i = 0; i < k; i++) { c = i < dg ? ldb(gbuf,i) - '0' : 0; if (v > 3276) { v = 0xFFFF; break; } v = v*10 + c; } if (v < 0x8000 && k < dg) if (ldb(gbuf,k) >= '5') v++; }
    if (v >= 0x8000) { failr(3, "Number too large"); return m ? 0x8001 : 0x7FFF; } return m ? -v : v;
}
int f_decs() {                                         // DEC$(1234,2) = "12.34"
    int p, i, n; asm { STA p1 ; STB p0 } if (p1 > 5) fail("Illegal argument"); p = snew(); i = 0; if (neg(p0)) { stb(p,i++,'-'); p0 = -p0; }
    n = 0; do { stb(nb,n++,'0' + p0 % 10); p0 = p0 / 10; } while (p0 || n <= p1); while (n) { if (n == p1) stb(p,i++,'.'); stb(p,i++,ldb(nb,--n)); } stb(p,i,0);
}
