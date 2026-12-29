/* CCA.PRG: Assembler. NAME.S -> NAME.O
   .func NAME [Parameter [Plaetze]]   Beginn einer Funktion; Parameter und Plaetze sind %0, %1, ...
   Anweisungen durch Zeilenende oder ; getrennt, Marken mit :, Kommentar ab //
   Operanden: A B R, T0..SR, %n, Zahl (Adresse in der Base Page), =Zahl, =Name+n, Name (globale Variable), ,I = indirekt */
#include <string.h>
#include "cc.h"
static unsigned it[2000], ni, lt[250], lo[250], rcnt[60]; static int nlit, nref, nl_, ln, ch;
static char rn[60][34], lb[100][12]; static int lp[100]; static char fn[34]; static int npar, nslot;
static char ops[] = "LDALDBCPACPBADAADBSTASTBJSMISZANDDSZIORJMP", sks[] = "RZARZBSZASZBSLASLBRLARLBSAPSBPSAMSBMSOCSOSSECSES", fix[] = "NOPTCATCBCMACMBCLACLBEIRDIRCLE", shf[] = "AARABRSARSBRSALSBL", bpn[] = "T0T1T2T3T4T5T6T7T8L0L1SPFPHLSR";
static const unsigned fixv[] = { 0, 0xF020, 0xF820, 0xF060, 0xF860, 0xF14F, 0xF94F, 0x7110, 0x7118, 0xFE81 }, shfv[] = { 0xF100, 0xF900, 0xF140, 0xF940, 0xF180, 0xF980 };
static void stop(const char *s) { bprint(C_FILE); print("("); num(ln); print("): error: "); print(s); nl(); quit(); }
static int find(const char *t, const char *s, int n) { int i; if (strlen(s) != n) return -1; for (i = 0; *t; t += n, i++) if (!strncmp(t, s, n)) return i; return -1; }
static unsigned buf = 1; static int left;
static int get(void) { int c; if (left) { left = 0; return buf & 255; } if (rend()) return 0; buf = rw(); left = 1; return buf >> 8; }
static int next(void) { ch = get(); if (ch == 13) ch = get(); if (ch == 26) ch = 0; if (ch == 10) ln++; return ch; }
static void blank(void) { while (ch == ' ' || ch == 9) next(); if (ch == '/') while (ch && ch != 10) next(); }
static int isid(int c) { return c == '_' || c == '.' || (unsigned)(c - '0') < 10 || (unsigned)((c | 32) - 'a') < 26; }
static void word(char *d, int max) { int n = 0; while (isid(ch)) { if (n < max - 1) d[n++] = ch; next(); } d[n] = 0; }
static unsigned number(void) {
    unsigned v = 0; int neg = 0, b = 10, d; if (ch == '-') { neg = 1; next(); } if (ch == '0') { next(); if ((ch | 32) == 'x') { b = 16; next(); } }
    for (;;) { d = ch - '0'; if ((unsigned)d > 9) { d = (ch | 32) - 'a' + 10; if (d < 10 || d >= b) break; } v = v * b + d; next(); } return neg ? -v : v;
}
static void put(unsigned a, unsigned b) { if (ni >= 2000) stop("function too large"); it[ni++] = a; it[ni++] = b; }
static int ref(const char *s, unsigned f) { int i; for (i = 0; i < nref; i++) if (!strcmp(rn[i], s)) break; if (i == nref) { if (++nref > 60) stop("too many names"); strcpy(rn[i], s); rcnt[i] = 0; } rcnt[i] = rcnt[i] + 1 | f; return i; }
static int lit(unsigned t, unsigned v) { int i; for (i = 0; i < nlit; i++) if (lt[i] == t && lo[i] == v) return i; if (++nlit > 250) stop("too many constants"); lt[i] = t; lo[i] = v; return i; }
static int label(const char *s, int def) { int i; for (i = 0; i < nl_; i++) if (!strcmp(lb[i], s)) break; if (i == nl_) { if (++nl_ > 100) stop("too many labels"); strcpy(lb[i], s); lp[i] = 0; } if (def && lp[i]++) stop("label defined twice"); return i; }
static void name(const char *s) { static union { char c[36]; unsigned w[18]; } b; int i, n = strlen(s); strcpy(b.c, s); b.c[n+1] = 0; for (i = 0; i <= n >> 1; i++) ww(b.w[i]); }
static void flush(void) {
    int i; unsigned k; if (!fn[0]) return;
    for (i = 0; i < ni; i += 2) { k = it[i] >> 12; if ((k == I_J || k == I_S) && !lp[it[i+1]]) { if (k == I_S) { print(lb[it[i+1]]); print(": "); stop("label missing"); } k = it[i+1]; it[i] = I_JX << 12; it[i+1] = lit(L_CALL << 12 | ref(lb[k], 0x8000), 0); } }
    ww(R_FUNC); name(fn); ww(npar); ww(nslot); ww(0); ww(0); ww(0); ww(0); ww(nl_); ww(nref); for (i = 0; i < nref; i++) { ww(rcnt[i]); name(rn[i]); }
    ww(nlit); for (i = 0; i < nlit; i++) { ww(lt[i]); ww(lo[i]); } ww(ni >> 1); for (i = 0; i < ni; i++) ww(it[i]); fn[0] = 0;
}
static void operand(int o) {
    char w[34]; int m, i; unsigned v = 0; blank();
    if (ch == '=') { next(); m = M_LIT; if (ch == '-' || (unsigned)(ch - '0') < 10) v = lit(L_NUM << 12, number()); else { word(w, 34); if (ch == '+') { next(); v = number(); } v = lit(L_WORD << 12 | ref(w, 0), v); } }
    else if (ch == '%') { next(); m = M_SLOT; v = number(); if (v >= nslot) stop("bad operand"); }
    else if ((unsigned)(ch - '0') < 10) { m = M_ABS; v = number(); if (v >= 0x200 && v < 0xFE00) stop("bad operand"); }
    else { word(w, 34); if (!w[0]) stop("operand missing"); m = M_ABS; if (!w[1] && (w[0] == 'A' || w[0] == 'B' || w[0] == 'R')) v = w[0] == 'R' ? 3 : w[0] - 'A'; else if ((i = find(bpn, w, 2)) >= 0) v = BP + i; else { m = M_GLOB; if (ch == '+') { next(); v = number(); } v = lit(L_WORD << 12 | ref(w, 0), v); } }
    blank(); if (ch == ',') { next(); if (ch != 'I' || m == M_GLOB) stop("bad operand"); next(); m |= IND; } put(I_M << 12 | o << 8 | m, v);
}
static void statement(void) {
    char w[34]; int i, glue; blank(); if (ch == 10 || ch == ';') { next(); return; } if (!ch) return; word(w, 34); if (!w[0]) stop("syntax error");
    if (!strcmp(w, ".func")) { flush(); blank(); word(fn, 34); blank(); npar = nslot = 0; if (ch >= '0') { npar = nslot = number(); blank(); if (ch >= '0') nslot = number(); } ni = nlit = nref = nl_ = 0; if (!fn[0] || npar > nslot) stop("syntax error"); goto eol; }
    if (!fn[0]) stop(".func missing"); if (ch == ':') { next(); if (strlen(w) > 11) stop("label too long"); put(I_L << 12, label(w, 1)); return; }
    glue = ni && it[ni-2] >> 12 == I_M && ((i = it[ni-2] >> 8 & 15) == CPA || i == CPB || i == ISZ || i == DSZ); blank();
    if ((i = find(fix, w, 3)) >= 0) put(0, fixv[i]); else if ((i = find(shf, w, 3)) >= 0) { int n = number(); if (n < 1 || n > 16) stop("bad operand"); put(0, shfv[i] | n - 1); }
    else if ((i = find(sks, w, 3)) >= 0) { word(w, 12); put(I_S << 12 | i << 8, label(w, 0)); }
    else if (!strcmp(w, "RET")) { put(0, 0xF080 | number() & 63); if (!glue) put(I_B << 12, 0); } else if (!strcmp(w, "WORD")) put(0, number());
    else if ((i = find(ops, w, 3)) >= 0) {
        if ((i == JMP || i == JSM) && (ch == '_' || (unsigned)((ch | 32) - 'a') < 26)) { word(w, 34); if (ch != ',') { if (i == JSM) put(I_C << 12, lit(L_CALL << 12 | ref(w, 0x8000), 0)); else { w[11] = 0; put(I_J << 12 | (glue ? 0 : 1 << 8), label(w, 0)); } goto eol; } if (w[0] != 'A' && w[0] != 'B' || w[1]) stop("bad operand"); next(); next(); put(I_M << 12 | i << 8 | M_ABS | IND, w[0] - 'A'); }
        else operand(i);
    } else stop("unknown instruction");
eol: blank(); if (ch == 10 || ch == ';') next(); else if (ch) stop("syntax error");
}
int main(void) { char n[80]; bank(0); ln = 1; bgets(n, C_FILE, 80); print(n); nl(); ropen(n); ext(n, "O"); wopen(n, 1); ww(R_UNIT); next(); while (ch) statement(); flush(); rclose(); wclose(); nextsrc(); return 0; }
