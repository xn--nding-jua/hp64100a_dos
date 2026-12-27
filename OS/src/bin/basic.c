// BASIC datei[.BAS]   uebersetzt ein BASIC-Programm in Maschinencode (datei.PRG)
// Ein Durchlauf. Ausdruecke per Operatorstapel; Werte stehen moeglichst in A, sonst in den Zwischenspeichern T0..T7.
// Laufzeitteil: src/basrt.c. Das Ergebnis entsteht in Bank 0 ab 4000 (Datei ab Adresse 8008).
include "../sys.c"
include "../../build/basdef.c"
const LDA=0, LDB=0x0800, CPA=0x1000, ADA=0x2000, STA=0x3000, JSM=0x4000, ISZ=0x4800, AND=0x5000, IOR=0x6000, JMP=0x6800, IND=0x8000, REL=0x400;
const TCA=0xF020, TCB=0xF820, CMA=0xF060, SZA3=0x7503, RZA3=0x7403, RZA4=0x7404, SAL=0xF180;
const T_EOL=0, T_NUM=1, T_STR=2, T_ID=3, T_KW=4, T_FN=5, T_OP=6;
const CON=1, VAR=2, ACC=3, STR=4;                                  // Werte: Konstante, Speicher, Register A, Zeichenkettenstapel
const O_NOT=4, O_EQ=5, O_ADD=11, O_SUB=12, O_MUL=14, O_NEG=16, O_PAR=20, O_FN=21, O_ARR=22;
const MAXL=700, MAXS=160, MAXD=1200;
int kws[] = { "PRINT","INPUT","LET","IF","THEN","ELSE","ELSEIF","ENDIF","END","GOTO","GOSUB","RETURN","FOR","TO","STEP","NEXT","WHILE","WEND",
  "DIM","CLS","LOCATE","POKE","BEEP","SLEEP","RANDOMIZE","STOP","DATA","READ","RESTORE","OPEN","CLOSE","AS","OUTPUT","APPEND","LINE","ON","REM","TAB","ENTER","CLEAR","TRIGGER","TIMEOUT","ERROR","RESUME",0 };
const K_PRINT=0,K_INPUT=1,K_LET=2,K_IF=3,K_THEN=4,K_ELSE=5,K_ELSEIF=6,K_ENDIF=7,K_END=8,K_GOTO=9,K_GOSUB=10,K_RETURN=11,K_FOR=12,K_TO=13,K_STEP=14,K_NEXT=15,K_WHILE=16,K_WEND=17,
  K_DIM=18,K_CLS=19,K_LOCATE=20,K_POKE=21,K_BEEP=22,K_SLEEP=23,K_RANDOMIZE=24,K_STOP=25,K_DATA=26,K_READ=27,K_RESTORE=28,K_OPEN=29,K_CLOSE=30,K_AS=31,K_OUTPUT=32,K_APPEND=33,K_LINE=34,K_ON=35,K_REM=36,K_TAB=37,K_ENTER=38,K_CLEAR=39,K_TRIGGER=40,K_TIMEOUT=41,K_ERROR=42,K_RESUME=43;
int opw[] = { "OR","XOR","AND","NOT","MOD",0 };  int opc[] = { 1,2,3,4,13 };
int fnn[] = { "ABS","SGN","SQR","RND","PEEK","LEN","ASC","VAL","CHR$","STR$","UCASE$","HEX$","MID$","LEFT$","RIGHT$","INSTR","STRING$","EOF","KEYDOWN","INKEY$","TIMER","SPOLL","SRQ","ERR","SCALE","DEC$",0 };
int fns[] = { 1,1,1,1,1,2,2,2,0x1001,0x1001,0x1002,0x1001,0x1112,0x1012,0x1012,0x22,0x1011,1,1,0x1000,0,1,0,0,0x12,0x1011 };       // Argumente (1 Zahl, 2 Text) je Ziffer, 1000 = Ergebnis Text
int fna[] = { F_ABS,F_SGN,F_SQR,F_RND,0,F_SLEN,F_SASC,F_SVAL,F_SCHR,F_SSTR,F_SUP,F_SHEX,F_SMID,F_SLEFT,F_SRIGHT,F_SINSTR,F_SREP,F_EOF,F_KEYDOWN,F_INKEYS,F_TIMER,F_SPOLL,F_SRQ,F_ERR,F_SCALE,F_DECS };
int pri[] = { 0,1,1,2,3,4,4,4,4,4,4,5,5,6,7,7,8,0,0,0,0,0,0 };
int savr, h, eofl, srcl, pc, low, bpv;
int lb[130]; int lp; int tk, tv, ts, te; int id[7];
int snm[960]; int sk[MAXS]; int sa[MAXS]; int s1[MAXS]; int s2[MAXS]; int ns;    // Namen: Art Bit 0 = Text, Bit 1 = Feld
int lnn[MAXL]; int lna[MAXL]; int nl; int fxa[MAXL]; int fxl[MAXL]; int fxs[MAXL]; int nf;  // Zeilen und Vorwaertsspruenge
int dat[600]; int dn;
int vk[18]; int vv[18]; int vn; int ok[32]; int oa[32]; int oc[32]; int on;
int bk[17]; int b1[17]; int b2[17]; int b3[17]; int b4[17]; int b5[17]; int b6[17]; int nb;
int iff[8]; int ni, iend;                                           // einzeiliges IF: offene Spruenge, Kette zum Zeilenende
int fn[40]; int f2[40];

int er(int m) {
    int i, c; puts("Line "); putn(srcl,0); puts(": "); puts(m); putc(10);
    for (i = 0; (c = ldb(lb,i)) && i < 78; i++) putc(c); putc(10); for (i = 0; i < lp && i < 78; i++) putc(i + 1 < lp ? ' ' : '^'); putc(10);
    asm { LDA savr ; STA R ; RET 1 }
}
int syn() { er("Syntax error"); }

// ---- Zeichen und Worte
int upc(int c) { if (c >= 'a' && c <= 'z') return c - 32; return c; }
int alpha(int c) { return c >= 'A' && c <= 'Z'; }
int digit(int c) { return c >= '0' && c <= '9'; }
int list(int t) { int i, w; w = *id; for (i = 0; t[i]; i++) if (*(t[i]) == w) if (strcmp(t[i],id) == 0) return i; return NONE; }
int look() { while (ldb(lb,lp) == ' ' || ldb(lb,lp) == 9) lp++; return ldb(lb,lp); }
int next() {
    int c, n, i;
    c = upc(look()); 
    if (c == 0 || c == '\'') { tk = T_EOL; return; }
    if (digit(c)) { tk = T_NUM; tv = 0; while (digit(c = ldb(lb,lp))) { if (tv > 6553 || tv == 6553 && c > '5') er("Number too large"); tv = tv*10 + c - '0'; lp++; } if (c == '.') er("Only whole numbers"); return; }
    lp++;
    if (c == '&') { if (upc(ldb(lb,lp)) != 'H') syn(); lp++; tk = T_NUM; tv = 0; while (1) { c = upc(ldb(lb,lp)); if (digit(c)) c = c - '0'; else if (c >= 'A' && c <= 'F') c = c - 'A' + 10; else return; tv = (tv<<4) + c; lp++; } }
    if (c == '"') { tk = T_STR; ts = lp; while ((c = ldb(lb,lp)) && c != '"') lp++; if (c == 0) er("Missing quote"); te = lp; lp++; return; }
    if (alpha(c)) {
        n = 0; fillw(id,7,0); lp--;
        while (alpha(c = upc(ldb(lb,lp))) || digit(c) || c == '_') { if (n < 10) stb(id,n++,c); lp++; }
        if (c == '$') { stb(id,n,c); lp++; }
        i = list(opw); if (i != NONE) { tk = T_OP; tv = opc[i]; return; }
        i = list(fnn); if (i != NONE) { tk = T_FN; tv = i; return; }
        i = list(kws); if (i != NONE) { tk = T_KW; tv = i; if (i == K_END && upc(look()) == 'I' && upc(ldb(lb,lp+1)) == 'F' && !alpha(upc(ldb(lb,lp+2)))) { lp = lp + 2; tv = K_ENDIF; } return; }
        tk = T_ID; return;
    }
    tk = T_OP; n = ldb(lb,lp);
    switch (c) {
      case '+': tv = O_ADD; return; case '-': tv = O_SUB; return; case '*': tv = O_MUL; return; case '/': tv = 15; return; case '\\': tv = 15; return; case '=': tv = O_EQ; return;
      case '<': tv = 7; if (n == '=') { tv = 9; lp++; } if (n == '>') { tv = 6; lp++; } return;
      case '>': tv = 8; if (n == '=') { tv = 10; lp++; } return;
      case '?': tk = T_KW; tv = K_PRINT; return;
    }
    tv = c; if (c != '(' && c != ')' && c != ',' && c != ';' && c != ':' && c != '#') syn();
}
int isop(int c) { return tk == T_OP && tv == c; }
int iskw(int k) { return tk == T_KW && tv == k; }
int need(int c) { if (!isop(c)) syn(); next(); }
int needkw(int k) { if (!iskw(k)) syn(); next(); }

// ---- Code erzeugen
int emit(int w) { if (pc + 8 >= low) er("Program too large"); *(pc + 0xBFF8) = w; pc++; }
int poke(int a, int w) { *(a + 0xBFF8) = w; }
int peek(int a) { return *(a + 0xBFF8); }
int lit(int op, int w) { emit(op | REL | 2); emit(JMP | REL | 2); emit(w); }
int memop(int op, int k, int v) {                    // Speicherbefehl mit Konstante oder Variable
    int i;
    if (k == VAR) { if (v >= 0xFE00) emit(op | (v & 0x3FF)); else lit(op | IND, v); return; }
    if (v + 32 < 160) { emit(op | (v + 0x42)); return; }                // Konstanten aus der Base Page des ROMs
    for (i = 7; i < 16; i++) if (v == 1 << i) { emit(op | (0xC3 + i)); return; }
    lit(op, v);
}
int call(int f) { emit(JSM | IND | (f & 0x3FF)); }
int jump(int a) { emit(JMP | IND | REL | 1); emit(a); return pc - 1; }  // liefert die Stelle der Zieladresse
int jz(int a) { emit(RZA3); return jump(a); }                           // springt, wenn A = 0
int bpop(int op, int a) { emit(op | (a & 0x3FF)); }

// ---- Namen
int sym(int kind) {                                  // sucht id, legt sonst neu an
    int i, p, n; kind = kind & 2;
    for (i = 0; ldb(id,i); i++) ; if (ldb(id,i-1) == '$') kind++;
    p = snm; for (i = 0; i < ns; i++) { if (*p == *id && sk[i] == kind) { for (n = 1; n < 6; n++) if (p[n] != id[n]) break; if (n == 6) return i; } p = p + 6; }
    if (ns >= MAXS) er("Too many variables");
    for (n = 0; n < 6; n++) p[n] = id[n]; sk[ns] = kind; s1[ns] = 0; s2[ns] = 0;
    if (kind == 0) sa[ns] = cell(); else if (kind == 1) sa[ns] = space(40);
    ns++; return ns - 1;
}
int space(int n) { if (n >= low || low - n < pc + 64) er("Out of memory"); low = low - n; return low; }
int cell() { if (bpv < BPE) { bpv++; return bpv - 1; } return space(1); }
int dim(int s, int a, int b) {                       // Groessen (Elementzahl), b = 0: eine Dimension
    int n, w; if (s1[s]) er("Already dimensioned"); w = sk[s] & 1 ? 40 : 1; n = b ? b : 1;
    if (a == 0 || a > 30000 || n > 30000 || a > 30000 / n || a * n > 30000 / w) er("Out of memory");
    sa[s] = space(a * n * w); s1[s] = a; s2[s] = b;
}
int arr(int s, int n) {                              // Adresse des Elements berechnen; Indizes in (B,) A
    if (s1[s] == 0) dim(s, 11, n == 2 ? 11 : 0);
    if ((s2[s] != 0) != (n == 2)) er("Wrong number of subscripts");
    if (n == 2) { call(F_IDX2); emit(s1[s]); emit(s2[s]); } else { call(F_IDX); emit(s1[s]); }
    emit(sa[s]); emit(sk[s] & 1 ? 40 : 1);
}

// ---- Ausdruecke
int push(int k, int v) { if (vn >= 16) er("Expression too complex"); vk[vn] = k; vv[vn] = v; vn++; }
int spill(int n) { int i; for (i = 0; i < n; i++) if (vk[i] == ACC) { if (i >= 8) er("Expression too complex"); vk[i] = VAR; vv[i] = V_T0 + i; bpop(STA, vv[i]); } }
int load(int i) { if (vk[i] != ACC) memop(LDA, vk[i], vv[i]); }
int call2(int l, int r, int f) {                     // l nach B, r nach A
    if (vk[r] == ACC) memop(LDB, vk[l], vv[l]);
    else if (vk[l] == ACC) { emit(LDB); memop(LDA, vk[r], vv[r]); }     // LDB A
    else { memop(LDB, vk[l], vv[l]); memop(LDA, vk[r], vv[r]); }
    if (f) call(f);
}
int strlit(int a, int e) {                           // Text aus der Zeile hinter dem Aufruf ablegen
    int n, i; if (e - a > 79) er("String too long"); call(F_SLIT); n = ((e - a) >> 1) + 1; emit(n);
    for (i = 0; i < n; i++) { emit((a < e ? ldb(lb,a) : 0) << 8 | (a + 1 < e ? ldb(lb,a+1) : 0)); a = a + 2; }
}
int apply() {                                        // obersten Operator ausfuehren
    int o, l, r, i, x, y;
    on--; o = ok[on]; r = vn - 1;
    if (o == O_NOT || o == O_NEG) {
        if (vk[r] == STR) er("Type mismatch");
        if (vk[r] == CON) { vv[r] = o == O_NOT ? ~vv[r] : -vv[r]; return; }
        spill(r); load(r); emit(o == O_NOT ? CMA : TCA); vk[r] = ACC; return;
    }
    l = r - 1; if ((vk[l] == STR) != (vk[r] == STR)) er("Type mismatch");
    if (vk[l] == STR) {
        if (o == O_ADD) { call(F_SCAT); vn--; return; }
        if (o < O_EQ || o > 10) er("Type mismatch");
        call(F_SCMP); vk[l] = ACC; vk[r] = CON; vv[r] = 0;
    }
    vn--; x = vv[l]; y = vv[r];
    if (vk[l] == CON && vk[r] == CON) {
        if (o == O_ADD) { vv[l] = x + y; return; } if (o == O_SUB) { vv[l] = x - y; return; } if (o == O_MUL) { vv[l] = x * y; return; }
    }
    if (o == O_SUB && vk[r] == CON) { o = O_ADD; y = -y; vv[r] = y; }
    spill(l);
    switch (o) {
      case O_ADD: i = ADA; break;
      case 1: i = IOR; break;
      case 3: i = AND; break;
      case O_SUB: if (vk[r] == ACC) { emit(TCA); memop(ADA, vk[l], x); } else { load(l); memop(LDB, vk[r], y); emit(TCB); emit(ADA | 1); } vk[l] = ACC; return;
      case O_MUL: if (vk[r] == CON) for (i = 1; i < 15; i++) if (y == 1 << i) { load(l); emit(SAL | (i-1)); vk[l] = ACC; return; }
          call2(l,r,F_MUL); vk[l] = ACC; return;
      case 15: call2(l,r,F_DIV); vk[l] = ACC; return;
      case 13: call2(l,r,F_MOD); vk[l] = ACC; return;
      case 2: call2(l,r,F_XOR); vk[l] = ACC; return;
      case 5: call2(l,r,F_EQ); vk[l] = ACC; return;
      case 6: call2(l,r,F_EQ); emit(CMA); vk[l] = ACC; return;
      case 7: call2(l,r,F_LT); vk[l] = ACC; return;
      case 8: call2(r,l,F_LT); vk[l] = ACC; return;
      case 9: call2(r,l,F_LT); emit(CMA); vk[l] = ACC; return;
      case 10: call2(l,r,F_LT); emit(CMA); vk[l] = ACC; return;
    }
    if (vk[r] == ACC) memop(i, vk[l], x); else { load(l); memop(i, vk[r], y); }
    vk[l] = ACC;
}
int func(int f, int n) {                             // Funktion f mit n Argumenten auf dem Wertestapel
    int s, i, m, b; s = fns[f] & 0xFFF;
    if (f == 12 && n == 2) { push(CON,79); n = 3; }
    b = vn - n; m = 0;
    for (i = 0; i < n; i++) { if ((s & 15) != (vk[b+i] == STR ? 2 : 1)) er("Wrong arguments"); if ((s & 15) == 1) m++; s = s >> 4; }
    if (s) er("Wrong arguments");
    spill(b); 
    if (m == 1) load(vn-1); if (m == 2) call2(vn-2, vn-1, 0);
    if (fna[f]) call(fna[f]); else emit(LDA | IND);                  // PEEK: LDA A,I
    vn = b; push(fns[f] & 0x1000 ? STR : ACC, 0);
}
int ex() {                                           // Ergebnis in vk[0]/vv[0]; 1 = Text. Endet vor dem ersten unpassenden Zeichen
    int s, k, o;
    vn = 0; on = 0;
    while (1) {
        if (on >= 28) er("Expression too complex");
        // Operand
        if (tk == T_NUM) { push(CON,tv); next(); }
        else if (tk == T_STR) { spill(vn); strlit(ts,te); push(STR,0); next(); }
        else if (isop('(')) { ok[on] = O_PAR; on++; next(); continue; }
        else if (isop(O_SUB)) { ok[on] = O_NEG; on++; next(); continue; }
        else if (isop(O_ADD)) { next(); continue; }
        else if (isop(O_NOT)) { ok[on] = O_NOT; on++; next(); continue; }
        else if (tk == T_FN) {
            s = tv; next();
            if ((fns[s] & 0xFFF) == 0) { spill(vn); call(fna[s]); push(fns[s] ? STR : ACC, 0); }
            else { need('('); ok[on] = O_FN; oa[on] = s; oc[on] = 1; on++; continue; }
        }
        else if (tk == T_ID) {
            if (look() == '(') { s = sym(2); next(); next(); ok[on] = O_ARR; oa[on] = s; oc[on] = 1; on++; continue; }
            s = sym(0); next();
            if (sk[s]) { spill(vn); memop(LDA, CON, sa[s]); call(F_SPUSH); push(STR,0); } else push(VAR,sa[s]);
        }
        else syn();
        // Operator, Klammer zu, Komma oder Ende
        while (1) {
            if (tk == T_OP && tv < O_PAR) {
                if (tv == O_NOT) syn();
                while (on && pri[ok[on-1]] >= pri[tv]) apply();
                ok[on] = tv; on++; next(); break;
            }
            while (on && ok[on-1] < O_PAR) apply();
            if (on == 0) return vk[0] == STR;
            if (isop(',') && ok[on-1] != O_PAR) { oc[on-1]++; next(); break; }
            if (!isop(')')) er("Missing )");
            next(); on--; o = ok[on]; s = oa[on]; k = oc[on];
            if (o == O_FN) func(s,k);
            if (o == O_ARR) {
                if (k > 2) syn(); if (vk[vn-1] == STR || k == 2 && vk[vn-2] == STR) er("Type mismatch");
                spill(vn-k); if (k == 2) call2(vn-2,vn-1,0); else load(vn-1); arr(s,k); vn = vn - k;
                if (sk[s] & 1) { call(F_SPUSH); push(STR,0); } else { emit(LDA | IND); push(ACC,0); }
            }
        }
    }
}
int exn() { if (ex()) er("Number expected"); load(0); }
int exs() { if (!ex()) er("String expected"); }
int exc() { if (ex() || vk[0] != CON) er("Constant expected"); return vv[0]; }

// ---- Zuweisungsziele
int lk, la;                                          // Art wie sk, Adresse
int lval() {
    int s, n; if (tk != T_ID) syn();
    if (look() != '(') { s = sym(0); lk = sk[s]; la = sa[s]; next(); return; }
    s = sym(2); next(); next(); exn(); n = 1;
    if (isop(',')) { n = 2; bpop(STA,V_IX); next(); exn(); bpop(LDB,V_IX); }
    need(')'); arr(s,n); bpop(STA,V_ADR); lk = sk[s];
}
int store() {                                        // A bzw. oberster Text -> Ziel
    switch (lk) { case 0: memop(STA,VAR,la); break; case 1: memop(LDA,CON,la); call(F_SSTORE); break;
      case 2: bpop(STA|IND,V_ADR); break; case 3: bpop(LDA,V_ADR); call(F_SSTORE); }
}

// ---- Zeilennummern
int target() {                                       // Sprung zur Zeile im aktuellen Wort
    int i; if (tk != T_NUM) er("Line number expected");
    for (i = 0; i < nl; i++) if (lnn[i] == tv) { jump(lna[i]); next(); return; }
    if (nf >= MAXL) er("Too many jumps");
    fxa[nf] = jump(0); fxl[nf] = tv; fxs[nf] = srcl; nf++; next();
}
int chain(int a) { int n; while (a) { n = peek(a); poke(a,pc); a = n; } }     // verkettete Vorwaertsspruenge aufloesen
int block(int k) { if (nb >= 16) er("Too many nested blocks"); nb++; bk[nb] = k; }
int stend() { return tk == T_EOL || isop(':') || iskw(K_ELSE); }

int st_print() {
    int f, nlf; f = 0; nlf = 1; 
    if (isop('#')) { next(); exn(); call(F_OUTSEL); f = 1; if (!stend()) need(','); }
    while (!stend()) {
        nlf = 1;
        if (isop(';')) { next(); nlf = 0; continue; }
        if (isop(',')) { next(); call(F_PCOM); nlf = 0; continue; }
        if (iskw(K_TAB)) { next(); need('('); exn(); need(')'); call(F_TAB); nlf = 0; continue; }
        if (ex()) call(F_SPRINT); else { load(0); call(F_PNUM); }
    }
    if (nlf) call(F_NL); if (f) call(F_OUTOFF);
}
int st_input(int whole) {
    int f; f = 0;
    if (isop('#')) { next(); exn(); need(','); f = 1; }
    else if (tk == T_STR) { strlit(ts,te); call(F_SPRINT); next(); if (isop(',')) next(); else need(';'); }
    call(f ? F_FLINE : F_ILINE);
    while (1) {
        lval(); if (whole) { if (!(lk & 1)) er("String expected"); call(F_IREST); } else call(lk & 1 ? F_ISTR : F_INUM);
        store(); if (whole || !isop(',')) return; next();
    }
}
int st_for() {
    int v, s; if (tk != T_ID) syn(); s = sym(0); if (sk[s]) er("Number expected"); next(); need(O_EQ); exn(); v = sa[s]; memop(STA,VAR,v);
    needkw(K_TO); block(K_FOR); b1[nb] = v;
    if (ex()) er("Number expected"); if (vk[0] == CON) { b2[nb] = CON; b3[nb] = vv[0]; } else { load(0); b2[nb] = VAR; b3[nb] = cell(); memop(STA,VAR,b3[nb]); }
    bk[nb] = K_FOR; b4[nb] = CON; b5[nb] = 1;
    if (iskw(K_STEP)) { next(); if (ex()) er("Number expected"); if (vk[0] == CON) b5[nb] = vv[0]; else { load(0); b4[nb] = VAR; b5[nb] = cell(); memop(STA,VAR,b5[nb]); } }
    b6[nb] = pc;
    if (b4[nb] == VAR) { memop(LDA,VAR,b5[nb]); bpop(STA,V_P2); }
    if (b4[nb] == CON && neg(b5[nb])) { memop(LDB,VAR,v); memop(LDA,b2[nb],b3[nb]); } else { memop(LDB,b2[nb],b3[nb]); memop(LDA,VAR,v); }
    call(b4[nb] == CON ? F_LT : F_FORS); emit(SZA3); b2[nb] = jump(0);                                   // b2 = Sprung aus der Schleife
}
int st_next() {
    int v; if (nb == 0) er("NEXT without FOR"); if (bk[nb] != K_FOR) er("NEXT without FOR"); v = b1[nb];
    if (tk == T_ID) { if (sa[sym(0)] != v) er("NEXT does not match FOR"); next(); }
    call(F_CHK); memop(LDA,VAR,v); memop(ADA,b4[nb],b5[nb]); memop(STA,VAR,v); jump(b6[nb]); poke(b2[nb],pc); nb--;
}
int st_if(int elif) {                                // elif: Fortsetzung eines Blocks
    int a; exn(); if (!elif && iskw(K_GOTO)) { next(); emit(SZA3); target(); return; }
    needkw(K_THEN);
    if (tk == T_EOL || elif) { if (!elif) { block(K_IF); b2[nb] = 0; } b1[nb] = jz(0); return; }
    if (ni >= 8) er("Too many nested IFs");
    iff[ni] = jz(0); ni++; if (tk == T_NUM) target(); else stmt1();
}
int elseb() { if (nb == 0) er("ELSE without IF"); if (bk[nb] != K_IF || b1[nb] == 0) er("ELSE without IF"); b2[nb] = jump(b2[nb]); poke(b1[nb],pc); b1[nb] = 0; }
int st_data() {
    int c, q;
    while (1) {
        c = look(); q = 0; if (c == '"') { q = 1; lp++; }
        while ((c = ldb(lb,lp)) && c != (q ? '"' : ',') && (q || c != ':')) { if (dn >= MAXD - 2) er("Too much DATA"); stb(dat,dn++,c); lp++; }
        if (!q) while (dn && ldb(dat,dn-1) == ' ') dn--; else if (c) lp++;
        stb(dat,dn++,0); if (look() != ',') break; lp++;
    }
    next();
}
int st_open() {
    int m; exs(); needkw(K_FOR); m = iskw(K_OUTPUT) ? 1 : iskw(K_APPEND) ? 2 : iskw(K_INPUT) ? 0 : 9; if (m == 9) syn(); next();
    needkw(K_AS); if (isop('#')) next(); exn(); memop(LDB,CON,m); call(F_OPEN);
}
int st_output() {                                    // OUTPUT adresse; werte [;]
    int n, e; exn(); bpop(STA,V_IX); need(';'); n = 0; e = 1;
    while (!stend()) {
        if (!e) syn(); if (ex()) ; else { load(0); call(F_SSTR); } if (n) call(F_SCAT); n++; e = 0;
        if (isop(';')) { next(); e = 1; }
    }
    if (n == 0) er("Text expected"); memop(LDA,CON,!e); bpop(LDB,V_IX); call(F_OUTPUT);
}
int st_enter() {                                     // ENTER adresse; ziel [,ziel]: ein einzelner Text bekommt die ganze Antwort
    int n; exn(); need(';'); call(F_ENTER); n = 0;
    while (1) { lval(); if (n == 0 && !isop(',') && (lk & 1)) call(F_IREST); else call(lk & 1 ? F_ISTR : F_INUM); n++; store(); if (!isop(',')) return; next(); }
}
int st_on() {
    int k, i; if (iskw(K_ERROR)) { next(); if (iskw(K_RESUME)) { next(); needkw(K_NEXT); i = 1; } else { needkw(K_GOTO); if (tk != T_NUM || tv) er("Only ON ERROR RESUME NEXT and ON ERROR GOTO 0"); next(); i = 0; } memop(LDA,CON,i); call(F_ONERR); return; } exn(); bpop(STA,V_IX); k = tv; if (!iskw(K_GOTO) && !iskw(K_GOSUB)) syn(); next();
    for (i = 1; 1; i++) {
        bpop(LDA,V_IX); memop(ADA,CON,-i);
        if (k == K_GOTO) { emit(RZA3); target(); } else { emit(0x7406); call(F_GOSUB); target(); iend2 = jump(iend2); }
        if (!isop(',')) break; next();
    }
    chain(iend2); iend2 = 0;
}
int iend2;
int more;                                            // stmt1 hat die IF-Bedingung abgeschlossen, Anweisung folgt direkt
int stmt1() { more = 1; }
int stmt() {
    int k, i;
    if (tk == T_ID) { i = 0; k = K_LET; } else { if (tk != T_KW) syn(); k = tv; next(); }
    switch (k) {
      case K_LET: lval(); i = lk; need(O_EQ); k = la; if (ex() != (i & 1)) er("Type mismatch"); if (!(i & 1)) load(0); lk = i; la = k; store(); break;
      case K_PRINT: st_print(); break;
      case K_INPUT: st_input(0); break;
      case K_LINE: needkw(K_INPUT); st_input(1); break;
      case K_IF: st_if(0); break;
      case K_ELSEIF: elseb(); st_if(1); break;
      case K_ENDIF: if (nb == 0) er("END IF without IF"); if (bk[nb] != K_IF) er("END IF without IF"); if (b1[nb]) poke(b1[nb],pc); chain(b2[nb]); nb--; break;
      case K_GOTO: call(F_CHK); target(); break;
      case K_GOSUB: call(F_GOSUB); target(); break;
      case K_RETURN: call(F_RET); break;
      case K_FOR: st_for(); break;
      case K_NEXT: st_next(); while (isop(',')) { next(); st_next(); } break;
      case K_WHILE: block(K_WHILE); b6[nb] = pc; exn(); b2[nb] = jz(0); break;
      case K_WEND: if (nb == 0) er("WEND without WHILE"); if (bk[nb] != K_WHILE) er("WEND without WHILE"); call(F_CHK); jump(b6[nb]); poke(b2[nb],pc); nb--; break;
      case K_DIM: while (1) { if (tk != T_ID) syn(); i = sym(2); next(); need('('); k = exc() + 1; if (isop(',')) { next(); dim(i,k,exc()+1); } else dim(i,k,0); need(')'); if (!isop(',')) break; next(); } break;
      case K_CLS: call(F_CLS); break;
      case K_BEEP: call(F_BEEP); break;
      case K_LOCATE: exn(); bpop(STA,V_IX); need(','); exn(); bpop(LDB,V_IX); call(F_LOCATE); break;
      case K_POKE: exn(); bpop(STA,V_IX); need(','); exn(); bpop(STA|IND,V_IX); break;
      case K_SLEEP: exn(); call(F_SLEEP); break;
      case K_RANDOMIZE: if (stend()) memop(LDA,CON,0); else exn(); call(F_RANDZ); break;
      case K_END: call(F_END); break;
      case K_STOP: call(F_END); break;
      case K_DATA: lp = dpos; st_data(); break;
      case K_READ: while (1) { lval(); call(lk & 1 ? F_RSTR : F_RNUM); store(); if (!isop(',')) break; next(); } break;
      case K_RESTORE: memop(LDA,CON,0); lit(STA|IND,V_DPTR); break;
      case K_OPEN: st_open(); break;
      case K_CLOSE: if (stend()) { memop(LDA,CON,0); call(F_CLOSE); break; } while (1) { if (isop('#')) next(); exn(); call(F_CLOSE); if (!isop(',')) break; next(); } break;
      case K_ON: st_on(); break;
      case K_OUTPUT: st_output(); break;
      case K_ENTER: st_enter(); break;
      case K_CLEAR: exn(); memop(LDB,CON,2); call(F_GCTL); break;
      case K_TRIGGER: exn(); memop(LDB,CON,3); call(F_GCTL); break;
      case K_TIMEOUT: exn(); call(F_TIMEOUT); break;
      case K_REM: tk = T_EOL; break;
      default: syn();
    }
}
int dpos;
int numln;                                           // Zeilennummer im Quelltext oder laufende Nummer
int compline() {
    int i; lp = 0; ni = 0; iend = 0; next(); numln = srcl;
    if (tk == T_NUM) {
        numln = tv; for (i = 0; i < nl; i++) if (lnn[i] == tv) er("Duplicate line number");
        if (nl >= MAXL) er("Too many lines"); lnn[nl] = tv; lna[nl] = pc; nl++; next();
    }
    if (tk == T_EOL || iskw(K_REM)) return;
    memop(LDA,CON,numln); bpop(STA,V_LN);
    if (iskw(K_ELSE)) { elseb(); next(); if (tk == T_EOL) return; }
    while (1) {
        while (isop(':')) next();
        if (tk == T_EOL) break;
        if (iskw(K_ELSE)) {
            if (ni == 0) er("ELSE without IF"); next(); iend = jump(iend); ni--; poke(iff[ni],pc);
            if (tk == T_NUM) target(); else continue;
        } else { dpos = lp; more = 0; if (iskw(K_DATA)) dpos = lp; if (tk == T_NUM) syn(); stmt(); if (more) continue; }
        if (tk == T_EOL) break;
        if (iskw(K_ELSE)) continue;
        if (!isop(':')) syn();
    }
    while (ni) { ni--; poke(iff[ni],pc); } chain(iend);
}
int getline() {                                      // 0 = Dateiende
    int n, c; n = 0; if (eofl) return 0; srcl++;
    while (1) { c = fgetc(h); if (c == NONE || c == 26) { eofl = 1; break; } if (c == 10) break; if (c == 13) continue; if (n >= 255) { stb(lb,n,0); er("Line too long"); } stb(lb,n++,c); }
    stb(lb,n,0); if (eofl && n == 0) { srcl--; return 0; } return 1;
}
int main() {
    int i, n, k, g;
    asm { LDA R ; STA savr }
    if (token(fn) == 0) { puts("BASIC file[.BAS]     compiles a BASIC program to file.PRG\n"); return; }
    k = 0; n = NONE; for (i = 0; ldb(fn,i); i++) { if (ldb(fn,i) == '.') n = i; if (ldb(fn,i) == '\\' || ldb(fn,i) == '/') n = NONE; }
    if (i > 70) { puts("Name too long\n"); return; }
    if (n == NONE || ldb(fn,n+1) == '.') { n = i; for (k = 0; k < 5; k++) stb(fn,n+k,ldb(".BAS",k)); }
    h = fopen(fn,0); if (h == NONE) { puts(fn); puts(": "); perr(); return; }
    for (i = 0; i < n; i++) stb(f2,i,ldb(fn,i)); for (k = 0; k < 5; k++) stb(f2,n+k,ldb(".PRG",k));
    if (strcmp(fn,f2) == 0) { puts("Source file must not be a .PRG file\n"); return; }
    // Laufzeitteil aus \BIN des Startlaufwerks nach Bank 0
    for (i = 0; k = ldb("C:\\BIN\\BASIC.RTL",i); i++) stb(fn,i,k); stb(fn,i,0); stb(fn,0,'A'+sysinfo(7));
    bank(0); g = fopen(fn,0); if (g == NONE) { puts(fn); puts(": "); perr(); return; }
    fillw(0x4000,0x4000,0); n = fread(g,0x4000,32); fclose(g); if (n == 0) { puts(fn); puts(": "); perr(); return; }
    if (peek(0x8010 - 3) != RT_END) { puts("BASIC.RTL does not match this compiler\n"); return; }
    pc = RT_END; low = 0xB800; bpv = BPV;
    lit(LDA,0); bpop(STA,V_DBASE); lit(LDA,0); bpop(STA,V_DEND);
    while (getline()) { compline(); if (brk()) { puts("Stopped\n"); return; } }
    fclose(h); if (err()) { perr(); return; }
    lp = 0; stb(lb,0,0);
    if (nb) { switch (bk[nb]) { case K_FOR: er("FOR without NEXT"); case K_WHILE: er("WHILE without WEND"); default: er("IF without END IF"); } }
    call(F_END);
    for (i = 0; i < nf; i++) {
        for (n = 0; n < nl; n++) if (lnn[n] == fxl[i]) break;
        if (n == nl) { srcl = fxs[i]; er("Line number not found"); } poke(fxa[i], lna[n]); }
    poke(RT_END+2, pc); poke(RT_END+6, dn); for (i = 0; i < (dn+1) >> 1; i++) emit(dat[i]);
    poke(0x800C, pc - 0x8010); poke(0x800D, pc); poke(0x800E, RT_END); poke(0x800F, low);
    g = fopen(f2,1); if (g == NONE) { puts(f2); puts(": "); perr(); return; }
    n = fwrite(g,0x4000,(pc - 0x8008) << 1); if (fclose(g) || n) { perr(); fdelete(f2); return; }
    puts(f2); puts(": "); putn(srcl,0); puts(" lines, "); putn((pc - RT_END) << 1,0); puts(" bytes of code, "); putn((low - pc) << 1,0); puts(" bytes free\n");
}
