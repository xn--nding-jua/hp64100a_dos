/* CC4.PRG: Codeerzeugung. Liest CC3.TMP, haengt die Funktionen an NAME.O an.
   Ein Akkumulator (A; 32 Bit in B:A). Variable haben feste Plaetze ("slots"), die erst der Binder verteilt und nach dem Aufrufgraphen ueberlagert.
   In rekursiven Funktionen liegen Felder und Variable, deren Adresse gebraucht wird, auf einem Stapel (FP).
   Bank 1: 4000 Codeelemente der laufenden Funktion, oben die Tabellen von CC3 */
#include "cc.h"
struct node { int op, k; union { struct { struct node *a, *b, *c; }; long v; struct { unsigned s, num; int off; }; }; };
struct opd { int m; unsigned v; };
#define MAXN 300
#define MAXO 160
static struct node nd[MAXN], *np; static struct opd od[MAXO], *op;
/* Namen der Laufzeit: Bezug = Nummer + 1 */
static const char rtn[] = "__mul\0__udiv\0__sdiv\0__umod\0__smod\0__shl\0__shr\0__sar\0__ldb\0__stb\0__wcopy\0__wfill\0__ladd\0__lsub\0__lneg\0__land\0__lor\0__lxor\0__leq\0__lts\0__ltu\0__lmul\0__ludiv\0__lsdiv\0__lumod\0__lsmod\0__lshl\0__lshr\0__lsar\0__fadd\0__fsub\0__fmul\0__fdiv\0__fneg\0__fcmp\0__uitof\0__itof\0__ftoui\0__ftoi\0__exit\0";
enum { R_MUL = 1, R_UDIV, R_SDIV, R_UMOD, R_SMOD, R_SHL, R_SHR, R_SAR, R_LDB, R_STB, R_WCOPY, R_WFILL, R_LADD, R_LSUB, R_LNEG, R_LAND, R_LOR, R_LXOR, R_LEQ, R_LTS, R_LTU, R_LMUL, R_LUDIV, R_LSDIV, R_LUMOD, R_LSMOD, R_LSHL, R_LSHR, R_LSAR, R_FADD, R_FSUB, R_FMUL, R_FDIV, R_FNEG, R_FCMP, R_UITOF, R_ITOF, R_FTOUI, R_FTOI, R_EXIT };
#define E_RT    60                      /* 32-Bit-Rechnung ueber die Laufzeit, c = Nummer */
/* laufende Funktion */
#define MAXV 300
#define MAXR 400
#define MAXK 700
static int nvar, nown;   /* vpos: Platz bzw. Abstand im Feldbereich oder auf dem Stapel */
static int nref, lhd[64], nlit;
/* Tabellen in Bank 0 ueber den Namen (Zeiger erreichen die Baenke nicht, daher peek und poke) */
#define TB0     0x6700
#define LT(i)   (TB0 + (i))             /* Literal: Art << 12 | Bezug, Wert, Verkettung */
#define LO(i)   (LT(MAXK) + (i))
#define LNX(i)  (LO(MAXK) + (i))
#define VINFO(i) (LNX(MAXK) + (i))
#define VPOS(i) (VINFO(MAXV) + (i))
#define RS(i)   (VPOS(MAXV) + (i))
#define RNUM(i) (RS(MAXR) + (i))
#define RCNT(i) (RNUM(MAXR) + (i))
#define FBASE(i) (RCNT(MAXR) + (i))
#define WL(i)   (FBASE(250) + (i))
#define TKN(i)  (WL(250) + (i))
static void orcnt(int r, unsigned v) { poke(RCNT(r), peek(RCNT(r)) | v); }
static int rec, tn, tbase, tmax, naggw, nstk, argmax, nlab, icall, mem, npw, fk; static unsigned fname, fnum;
static unsigned ni, li0, li1; static struct opd *hold[16][2];
/* Skipbefehle (Nummer im Codeelement) */
enum { RZA, RZB, SZA, SZB, SLA, SLB, RLA, RLB, SAP, SBP, SAM, SBM, SOC, SOS, SEC, SES };
#define CLA 0xF14F
#define CLB 0xF94F
#define TCA 0xF020
#define TCB 0xF820
#define CMA 0xF060
#define CMB 0xF860
#define CLE 0xFE81
#define SAL 0xF180
#define SAR 0xF140
#define AAR 0xF100
#define SBL 0xF980
#define RA  0
#define RB  1

static void stop(const char *s) { print("CC: function "); if (fname) bprint(fname + N_STR); print(": "); print(s); nl(); quit(); }

/* ---- Codeelemente */
static void it(unsigned a, unsigned b) { unsigned p = 0x4000 + ni; BANK1; poke(p, a); poke(p + 1, b); BANK0; li0 = a; li1 = b; ni += 2; if (0x4000 + ni > peek(C_TAB) - 8) stop("function too large"); }
static void W(unsigned w) { it(I_W << 12, w); }
static void sh(int w, int n) { while (n > 16) { W(w | 15); n -= 16; } if (n > 0) W(w | n - 1); }
static int ref(unsigned s, unsigned num) {
    int i; num &= 0x3FFF; for (i = nref - 1; i >= 0; i--) if (peek(RS(i)) == s && peek(RNUM(i)) == num) return i;
    if (nref == MAXR) stop("too many global names"); poke(RS(nref), s); poke(RNUM(nref), num); poke(RCNT(nref), 0); return nref++;
}
static int lit(int type, int r, unsigned off) {
    unsigned t = type << 12 | r; int h = (off ^ t) & 63, i; if (type >= L_WORD && type <= L_CALL) { poke(RCNT(r), peek(RCNT(r)) + 1); if (type == L_CALL) orcnt(r, 0x8000); if (type == L_FPTR) orcnt(r, 0x4000); }
    for (i = lhd[h]; i >= 0; i = peek(LNX(i))) if (peek(LO(i)) == off && peek(LT(i)) == t) return i;
    if (nlit == MAXK) stop("too many constants"); poke(LT(nlit), t); poke(LO(nlit), off); poke(LNX(nlit), lhd[h]); lhd[h] = nlit; return nlit++;
}
static int newlab(void) { return 0x8000 + nown++; }
static void L(int l) { it(I_L << 12, l); }
static void J(int l) { it(I_J << 12 | 1 << 8, l); }         /* danach geht es nicht weiter */
static void J2(int l) { it(I_J << 12, l); }                 /* nach CPA: es geht dahinter weiter */
static void S(int s, int l) { it(I_S << 12 | s << 8, l); }
static void R(int n) { it(I_C << 12, lit(L_CALL, ref(n, 0), 0)); }
static void O(int o, struct opd *p) { unsigned w = I_M << 12 | o << 8 | p->m; if (!o && li1 == p->v && li0 == (I_M << 12 | STA << 8 | p->m) && !(p->m & IND)) return; it(w, p->v); }
static void OA(int o, unsigned a) { unsigned w = I_M << 12 | o << 8 | M_ABS; if (!o && li1 == a && li0 == (I_M << 12 | STA << 8 | M_ABS)) return; it(w, a); }
static void OI(int o, unsigned a) { it(I_M << 12 | o << 8 | M_ABS | IND, a); }
static struct opd *opd(int m, unsigned v) { struct opd *p = op++; if (p >= od + MAXO) stop("expression too complex"); p->m = m; p->v = v; return p; }
static int romc(unsigned v) {               /* Konstante im Boot-ROM: Adresse oder 0 */
    static const unsigned c[] = { 0xFF, 0x1FF, 0x3FF, 0x7FF, 0xFFF, 0x1FFF, 0x3FFF, 0x7FFF, 0xC000, 0xE000, 0xF000, 0xF800, 0xFC00, 0xFE00, 0xFF00, 0xFF80, 0xFFC0, 0x2020 }; int i; unsigned b;
    if (v + 32 < 160) return 0x42 + v; if (!(v & v - 1)) { for (i = 0, b = 1; b != v; i++) b += b; return 0xC3 + i; } for (i = 0; i < 18; i++) if (c[i] == v) return 0xDB + i; return 0;
}
static struct opd *num16(unsigned v) { int a = romc(v); return a ? opd(M_ABS, a) : opd(M_LIT, lit(L_NUM, 0, v)); }
static void ON(int o, unsigned v) { int a = romc(v); if (a) OA(o, a); else it(I_M << 12 | o << 8 | M_LIT, lit(L_NUM, 0, v)); }
static void OL(int o, int l) { it(I_M << 12 | o << 8 | M_LIT, l); }
static struct opd *tv(void) { int s = tn++; if (tn > tmax) tmax = tn; return opd(M_SLOT, tbase + s); }

/* ---- Eigenschaften von Knoten */
#define WIDE(k) ((k) >= LONG && (k) <= FLOAT)
#define BYTE(k) ((k) == CHAR || (k) == SCHAR)
#define UNS(k)  ((k) == CHAR || (k) == UINT || (k) == ULONG)
#define AGG     8
static int vi(unsigned s) { s &= 0x7FFF; return s >= VAB ? s - VAB + nvar : s; }
static int stk(struct node *e) { return (e->s & 0x8000) && rec && (peek(VINFO(vi(e->s))) & (V_TAKEN | V_AGG)); }
static int single(struct node *e) { return (e->off & 1) && (e->s & 0x8000 ? !(peek(VINFO(vi(e->s))) & (V_AGG | V_SIZE)) : (e->num & BYTEVAR) != 0); }      /* einzelnes char */
static struct node *peel(struct node *e) { struct node *a; while (e->op == E_CAST && (a = e->a, !WIDE(e->k)) && e->k && !WIDE(a->k) && a->k && (!BYTE(e->k) || a->k == e->k)) e = a; return e; }
static int hascall(struct node *e) {
    for (;;) {
        if (!e || e->op == E_NUM || e->op == E_VAR || e->op == E_SA || e->op == E_FN || e->op == E_HOLD) return 0;
        if (e->op == E_CALL || e->op == E_BUILT && (int)e->c == K_SYSCALL) return 1; if (e->op == E_COND && hascall(e->c)) return 1;
        if (e->op == E_DEREF || e->op == E_CAST || e->op == E_NEG || e->op == E_NOT || e->op == E_LNOT) { e = e->a; continue; }
        if (e->op != E_BUILT && hascall(e->a)) return 1; e = e->b;
    }
}
/* ---- Operanden */
static struct opd *vop(struct node *e, int d) {     /* Wort mit der (nicht auf dem Stapel liegenden) Variablen e, d Woerter weiter */
    int i; d += e->off >> 1; if (!(e->s & 0x8000)) return opd(M_GLOB, lit(L_WORD, ref(e->s, e->num), d));
    i = vi(e->s); if (peek(VINFO(i)) & V_AGG) { mem = 1; return opd(M_LIT | IND, lit(L_AGW, 0, peek(VPOS(i)) + d)); } return opd(M_SLOT, peek(VPOS(i)) + d);
}
static int saw(struct node *e, int w) {             /* Literal: Adresse von e als Byte- (w 0) oder Wortadresse */
    int i, d = w ? e->off >> 1 : e->off; if (!(e->s & 0x8000)) return lit(w ? L_WORD : L_BYTE, ref(e->s, e->num), d);
    mem = 1; i = vi(e->s); if (peek(VINFO(i)) & V_AGG) return lit(w ? L_AGW : L_AGB, 0, (w ? peek(VPOS(i)) : peek(VPOS(i)) * 2) + d); return lit(w ? L_SLW : L_SLB, peek(VPOS(i)), d);
}
static int simple2(struct node *e, struct opd **p) {        /* 32 Bit: p[0] hoch, p[1] niedrig */
    while (e->op == E_CAST && WIDE(e->k) && WIDE(e->a->k)) e = e->a;
    if (e->op == E_NUM) { p[0] = num16(e->v >> 16); p[1] = num16(e->v); return 1; }
    if (e->op == E_HOLD) { p[0] = hold[e->s & 15][0]; p[1] = hold[e->s & 15][1]; return p[1] != 0; }
    if (e->op == E_VAR && !stk(e)) { p[0] = vop(e, 0); p[1] = vop(e, 1); return 1; } return 0;
}
static struct opd *wvar(struct node *e) { if (e->op != E_VAR || e->k == AGG || stk(e) || BYTE(e->k) && !single(e) || !BYTE(e->k) && (e->off & 1)) return 0; return vop(e, 0); }
static struct opd *simple(struct node *e) {
    struct opd *p[2]; e = peel(e);
    switch (e->op) {
    case E_NUM: return num16(e->v); case E_SA: return stk(e) ? 0 : opd(M_LIT, saw(e, 0)); case E_FN: return opd(M_LIT, lit(L_FPTR, ref(e->s, e->num), 0));
    case E_HOLD: return hold[e->s & 15][1]; case E_VAR: return e->k == SCHAR ? 0 : wvar(e);
    case E_CAST: if (!WIDE(e->k) && !BYTE(e->k) && WIDE(e->a->k) && simple2(e->a, p)) return p[1];
    }
    return 0;
}
/* ---- Knoten */
static struct node *mk(int o, int k, struct node *a, struct node *b) { struct node *n = np++; if (n >= nd + MAXN) stop("expression too complex"); n->op = o; n->k = k; n->a = a; n->b = b; return n; }
static struct node *numn(unsigned v, int k) { struct node *n = mk(E_NUM, k, 0, 0); n->v = v; return n; }
static struct node *call(int f, int k, struct node *a, struct node *b) { struct node *n = mk(E_FN, UINT, 0, 0); n->s = f; n->num = 0; if (b) b = mk(E_ARG, b->k, b, 0); return mk(E_CALL, k, n, mk(E_ARG, a->k, a, b)); }
static struct node *ptrto(struct node *l) { struct node *n; if (l->op == E_DEREF) return l->a; n = mk(E_SA, UINT, 0, 0); n->s = l->s; n->num = l->num; n->off = l->off; return n; }

static void ge(struct node *e); static void eff(struct node *e); static void cond(struct node *e, int t, int sense);
static void signx(int k) { if (k == SCHAR) { sh(SAL, 8); sh(AAR, 8); } }
static void addrw(struct node *e) {         /* Wortadresse des Zeigers e nach A */
    struct node *i, *x; struct opd *s; int m;
    e = peel(e);
    if (e->op == E_SA && !(e->off & 1)) { if (stk(e)) { OA(LDA, FP); m = peek(VPOS(vi(e->s))) + (e->off >> 1); if (m) ON(ADA, m); } else OL(LDA, saw(e, 1)); return; }
    if (e->op == E_NUM) { ON(LDA, (unsigned)e->v >> 1 | 0x8000); return; }
    if (e->op == E_ADD) {
        if (e->b->op == E_NUM && !((int)e->b->v & 1)) { addrw(e->a); ON(ADA, (int)e->b->v >> 1); return; }
        i = peel(e->b);
        if (i->op == E_MUL && i->b->op == E_NUM && !((int)i->b->v & 1)) {
            m = tn; if ((int)i->b->v != 2) i = mk(E_MUL, UINT, i->a, numn((unsigned)i->b->v >> 1, UINT)); else i = i->a; x = peel(e->a);
            if (x->op == E_SA && !stk(x) && !(x->off & 1)) { ge(i); OL(ADA, saw(x, 1)); }
            else { s = simple(i); if (!s) { ge(i); s = tv(); O(STA, s); } addrw(e->a); O(ADA, s); } tn = m; return;
        }
    }
    ge(e); sh(SAR, 1); ON(IOR, 0x8000);
}
/* ---- Ausdruecke: Ergebnis in A bzw. B:A */
static void pair(struct opd **p) { O(LDB, p[0]); O(LDA, p[1]); }
static void stpair(struct opd **p) { O(STA, p[1]); O(STB, p[0]); }
static void tp(struct opd **p) { p[0] = tv(); p[1] = tv(); }
static void load(struct node *e) {
    if (BYTE(e->k)) {
        if (e->op == E_VAR) {
            int o = e->off & 1; if (!stk(e)) O(LDA, vop(e, 0)); else { struct node *w = ptrto(e); w->off &= ~1; addrw(w); OI(LDA, RA); }
            if (e->k == SCHAR) { if (o) sh(SAL, 8); sh(AAR, 8); } else if (!o) sh(SAR, 8); else ON(AND, 255); return;
        }
        ge(e->a); R(R_LDB); signx(e->k); return;
    }
    if (e->op == E_DEREF && e->a->op == E_NUM && (e->a->v = (unsigned)e->a->v >> 1 | 0x8000, (unsigned)e->a->v >= 0xFE00)) { OA(WIDE(e->k) ? LDB : LDA, (unsigned)e->a->v); if (WIDE(e->k)) OA(LDA, (unsigned)e->a->v + 1); return; }
    addrw(ptrto(e)); if (WIDE(e->k)) { OI(LDB, RA); ON(ADA, 1); } OI(LDA, RA);
}
static struct opd *two(struct node *l, struct node *r, int comm) {      /* l nach A, r als Operand */
    struct opd *o = simple(r); if (o) { ge(l); return o; } if (comm && (o = simple(l))) { ge(r); return o; }
    ge(r); o = tv(); O(STA, o); ge(l); return o;
}
static int log2(unsigned v) { int i = 0; if (!v || v & v - 1) return -1; while (v >>= 1) i++; return i; }
static void binary(int o, struct node *l, struct node *r, int k) {
    struct opd *m; unsigned v; int p, n, hi, last, b;
    if (o == E_ADD || o == E_AND || o == E_OR) { m = two(l, r, 1); O(o == E_ADD ? ADA : o == E_AND ? AND : IOR, m); return; }
    if (o == E_SUB) { if (r->op == E_NUM) { ge(l); ON(ADA, -(unsigned)r->v); return; } m = simple(l); if (m) { ge(r); W(TCA); O(ADA, m); return; } m = two(l, r, 0); O(LDB, m); W(TCB); OA(ADA, RB); return; }
    if (o == E_XOR) { m = two(l, r, 1); OA(STA, T1); O(AND, m); W(TCA); OA(STA, T2); OA(LDA, T1); O(IOR, m); OA(ADA, T2); return; }
    if (r->op == E_NUM) {
        v = r->v; p = log2(v);
        if (o == E_SHL || o == E_SHR) { ge(l); if (v > 16) v = 16; sh(o == E_SHL ? SAL : UNS(k) ? SAR : AAR, v); return; }
        if (o == E_MUL) {
            if (p >= 0) { ge(l); sh(SAL, p); return; }
            n = 0; for (v = r->v; v; v &= v - 1) n++;
            if (n == 2 || n == 3) {
                m = simple(l); if (!m) { ge(l); m = tv(); O(STA, m); } else O(LDA, m); v = r->v; for (hi = 15; !(v >> hi); hi--) ; last = hi;
                for (b = hi - 1; b >= 0; b--) if (v >> b & 1) { sh(SAL, last - b); O(ADA, m); last = b; } sh(SAL, last); return;
            }
        }
        if (o == E_DIV && p >= 0) { if (UNS(k)) { ge(l); sh(SAR, p); return; } if (p > 0 && p < 15) { ge(l); n = newlab(); S(SAP, n); ON(ADA, (1 << p) - 1); L(n); sh(AAR, p); return; } }
        if (o == E_MOD && p >= 0 && UNS(k)) { ge(l); ON(AND, v - 1); return; }
    }
    m = two(l, r, o == E_MUL); O(LDB, m); p = UNS(k);
    R(o == E_MUL ? R_MUL : o == E_DIV ? p ? R_UDIV : R_SDIV : o == E_MOD ? p ? R_UMOD : R_SMOD : o == E_SHL ? R_SHL : p ? R_SHR : R_SAR);
}
static void pre2(struct node *l, struct node *r) {          /* l nach L0:L1, r nach B:A */
    struct opd *p[2]; p[0] = 0;
    if (WIDE(r->k)) { if (!simple2(r, p)) { ge(r); tp(p); stpair(p); } } else if (!(p[1] = simple(r))) { ge(r); p[1] = tv(); O(STA, p[1]); }
    ge(l); OA(STA, L1); OA(STB, L0); if (p[0]) O(LDB, p[0]); O(LDA, p[1]);
}
static void store2(struct opd *a, struct opd **v) { if (a) O(LDA, a); OA(STA, T0); O(LDB, v[0]); OI(STB, T0); OA(ISZ, T0); O(LDA, v[1]); OI(STA, T0); }
static void stbyte(struct node *p, struct opd *v, int k, int want) { struct opd *o = simple(p); if (o) O(LDA, o); else ge(p); O(LDB, v); OA(STB, T2); R(R_STB); if (want) signx(k); }
static void assign(struct node *e, int want) {
    struct node *l = e->a, *r = e->b; struct opd *p[2], *m, *v;
    if (WIDE(l->k)) { if (simple2(l, p)) { ge(r); stpair(p); return; } if (!simple2(r, p)) { ge(r); tp(p); stpair(p); } addrw(ptrto(l)); store2(0, p); return; }
    m = wvar(l); if (m) { ge(r); O(STA, m); return; }
    v = simple(r); if (!v) { ge(r); v = tv(); O(STA, v); }
    if (BYTE(l->k)) { stbyte(ptrto(l), v, l->k, want); return; }
    addrw(ptrto(l)); OA(STA, RB); O(LDA, v); OI(STA, RB);
}
static void assop(struct node *e, int want) {
    struct node *l = e->a, *b = e->b, *x, *y; struct opd *p[2], *n[2], *ta = 0, *m, *o = 0, **h = hold[(int)e->c & 15]; int post = e->op == E_POSTOP && want, d = 0;
    if (WIDE(l->k)) {
        if (!simple2(l, p)) { addrw(ptrto(l)); ta = tv(); O(STA, ta); OI(LDB, RA); ON(ADA, 1); OI(LDA, RA); tp(p); stpair(p); h[0] = p[0]; h[1] = p[1]; }
        else if (post) { pair(p); tp(n); stpair(n); h[0] = n[0]; h[1] = n[1]; } else { h[0] = p[0]; h[1] = p[1]; }
        ge(b); if (!ta) stpair(p); else { if (post) tp(n); else { n[0] = p[0]; n[1] = p[1]; } stpair(n); store2(ta, n); O(LDB, n[0]); } if (post) { O(LDB, h[0]); O(LDA, h[1]); } return;
    }
    m = l->k == SCHAR ? 0 : wvar(l);
    if (BYTE(l->k) && !m) {
        x = ptrto(l); o = simple(x); if (!o || l->op == E_DEREF) { ge(x); o = tv(); O(STA, o); } O(LDA, o); R(R_LDB); signx(l->k); m = tv(); O(STA, m); h[0] = 0; h[1] = m; ge(b); OA(STA, T2); O(LDA, o); R(R_STB); if (post) O(LDA, m); else if (want) signx(l->k); return;
    }
    if (!m) { addrw(ptrto(l)); m = tv(); O(STA, m); m = opd(M_SLOT | IND, m->v); } h[0] = 0; h[1] = m;
    x = peel(b); if (!BYTE(l->k) && (x->op == E_ADD || x->op == E_SUB) && !WIDE(x->k) && x->b->op == E_NUM) { y = peel(x->a); if (y->op == E_HOLD && y->s == (unsigned)e->c) d = x->op == E_ADD ? (int)x->b->v : -(int)x->b->v; }
    if (post) O(LDA, m); if (d == 1 || d == -1) { O(d > 0 ? ISZ : DSZ, m); W(0); if (want && !post) O(LDA, m); return; }
    if (post) { o = tv(); O(STA, o); } ge(b); O(STA, m); if (post) O(LDA, o);
}
static void built(struct node *e) {
    struct node *a[9]; struct opd *o[9], *v; int n = 0, i, first, f = (int)e->c; struct node *x; for (x = e->b; x; x = x->b) a[n++] = x->a;
    switch (f) {
    case K_EXIT: it(I_JX << 12, lit(L_CALL, ref(R_EXIT, 0), 0)); return; case K_DI: W(0x7118); return; case K_EI: W(0x7110); return;
    case K_PEEK: ge(a[0]); OI(LDA, RA); return;
    case K_POKE: v = simple(a[1]); if (!v) { ge(a[1]); v = tv(); O(STA, v); } ge(a[0]); OA(STA, RB); O(LDA, v); OI(STA, RB); return;
    case K_IN: ON(LDB, a[0]->v); OA(STB, 9); OA(LDA, 4 + (int)a[1]->v); return;
    case K_OUT: ge(a[2]); ON(LDB, a[0]->v); OA(STB, 9); OA(STA, 4 + (int)a[1]->v); return;
    }
    first = f == K_SYSCALL; for (i = first; i < n; i++) if (!(o[i] = simple(a[i]))) { ge(a[i]); if (first && n == 2) break; o[i] = tv(); O(STA, o[i]); }
    if (first) { for (i = 3; i < n; i++) { O(LDA, o[i]); OA(STA, 0xFE40 + i - 3); } if (n > 2) O(LDB, o[2]); if (n > 1 && o[1]) O(LDA, o[1]); OI(JSM, 0xFE00 + (int)a[0]->v); return; }
    O(LDA, o[0]); OA(STA, T0); O(LDA, o[1]); OA(STA, f == K_WFILL ? T2 : T1); O(LDA, o[2]); OA(STA, f == K_WFILL ? T1 : T2); R(f == K_WFILL ? R_WFILL : R_WCOPY);
}
/* Argumente gehen direkt auf die Plaetze der gerufenen Funktion. Weil sich die Rahmen ueberlagern, kommen Argumente mit Aufrufen zuerst dran */
struct ar { struct node *a; struct opd *v[2]; int at, hc; }; static struct ar ars[60], *arp;     /* Argumente aller offenen Aufrufe */
static void pass(struct ar *p, int r) {     /* ein Argument auf seinen Platz bringen; r < 0: Aufruf ueber Zeiger */
    int w = WIDE(p->a->k), m = r < 0 ? M_ARG : M_PAR; unsigned at = p->at; if (r >= 0) at |= r << 5; if (!p->v[1]) ge(p->a); else if (w) pair(p->v); else O(LDA, p->v[1]); if (w) it(I_M << 12 | STB << 8 | m, at++); it(I_M << 12 | STA << 8 | m, at);
}
static void docall(struct node *e) {
    struct node *f = e->a, *x; struct ar *s = arp, *p, *z, *last = 0; struct opd *fp = 0; int w = 0, r = -1;
    for (x = e->b; x; x = x->b) { if (arp == ars + 60 || w > 30) stop("expression too complex"); p = arp++; p->a = x->a; p->at = w; w += WIDE(x->a->k) ? 2 : 1; p->v[1] = 0; if (p->hc = hascall(x->a)) last = p; } z = arp;
    if (f->op == E_FN) { r = ref(f->s, f->num); orcnt(r, 0x8000); } else { icall = 1; if (w > argmax) argmax = w; }
    if (r < 0) { fp = last ? 0 : simple(f); if (!fp && (last || hascall(f))) { ge(f); fp = tv(); O(STA, fp); } }
    for (p = s; p < z; p++) if (p->hc && p != last) { ge(p->a); if (WIDE(p->a->k)) { tp(p->v); stpair(p->v); } else { p->v[1] = tv(); O(STA, p->v[1]); } }
    if (last) pass(last, r); for (p = s; p < z; p++) if (!p->hc) pass(p, r); for (p = s; p < z; p++) if (p->hc && p != last) pass(p, r); arp = s;
    if (r >= 0) { it(I_C << 12, lit(L_CALL, r, 0)); return; } if (fp) O(LDA, fp); else ge(f); OA(STA, T0); OI(JSM, T0);
}
static void ge(struct node *e) {
    struct opd *p[2], *s; int m = tn, a, b, k = e->k;
    if (WIDE(k)) { if (simple2(e, p)) { pair(p); return; } } else if (k != AGG && k) { s = simple(e); if (s) { O(LDA, s); return; } }
    switch (e->op) {
    case E_SA: OA(LDA, FP); sh(SAL, 1); ON(ADA, peek(VPOS(vi(e->s))) * 2 + e->off); break;      /* auf dem Stapel */
    case E_VAR: case E_DEREF: load(e); break;
    case E_CAST:
        if (!k) { eff(e->a); break; } ge(e->a); a = e->a->k;
        if (WIDE(k)) { if (WIDE(a)) break; W(CLB); if (!UNS(a)) { b = newlab(); S(SAP, b); W(CMB); L(b); } break; }
        if (k == CHAR && a != CHAR) ON(AND, 255); else if (k == SCHAR && a != SCHAR) signx(k); break;
    case E_NEG: ge(e->a); if (WIDE(k)) R(R_LNEG); else W(TCA); break;
    case E_NOT: ge(e->a); W(CMA); if (WIDE(k)) W(CMB); break;
    case E_EQ: case E_NE: case E_LT: case E_GT: case E_LE: case E_GE: case E_LAND: case E_LOR: case E_LNOT: a = newlab(); b = newlab(); cond(e, a, 0); ON(LDA, 1); J(b); L(a); ON(LDA, 0); L(b); break;
    case E_COND: a = newlab(); b = newlab(); cond(e->c, a, 0); if (!k) eff(e->a); else ge(e->a); J(b); L(a); if (!k) eff(e->b); else ge(e->b); L(b); break;
    case E_COMMA: eff(e->a); if (!e->b->k) eff(e->b); else ge(e->b); break;
    case E_ASSIGN: assign(e, 1); break; case E_ASSOP: case E_POSTOP: assop(e, 1); break;
    case E_SCOPY:
        a = (int)e->c; a = a ? a + 1 >> 1 : peek(VINFO(vi(e->a->s))) & V_SIZE; addrw(ptrto(e->b)); s = tv(); O(STA, s); addrw(ptrto(e->a)); OA(STA, T0); O(LDA, s); OA(STA, T1); ON(LDA, a); OA(STA, T2); R(R_WCOPY); break;
    case E_CALL: docall(e); break; case E_BUILT: built(e); break;
    case E_RT: pre2(e->a, e->b); R((int)e->c); break;
    default:
        if (WIDE(k)) { struct node *l = e->a, *r = e->b; if (e->op != E_SUB && !simple2(r, p) && simple2(l, p)) { l = r; r = e->a; } pre2(l, r); R(e->op == E_ADD ? R_LADD : e->op == E_SUB ? R_LSUB : e->op == E_AND ? R_LAND : e->op == E_OR ? R_LOR : R_LXOR); }
        else binary(e->op, e->a, e->b, k);
    }
    tn = m;
}
static void eff(struct node *e) {           /* nur die Wirkung, kein Ergebnis */
    int m = tn, a, b;
    switch (e->op) {
    case E_NUM: case E_VAR: case E_SA: case E_FN: case E_HOLD: break;
    case E_ASSIGN: assign(e, 0); break; case E_ASSOP: case E_POSTOP: assop(e, 0); break;
    case E_CAST: case E_NEG: case E_NOT: case E_LNOT: case E_DEREF: eff(e->a); break;
    case E_COND: a = newlab(); b = newlab(); cond(e->c, a, 0); eff(e->a); J(b); L(a); eff(e->b); L(b); break;
    case E_LAND: case E_LOR: a = newlab(); cond(e->a, a, e->op == E_LOR); eff(e->b); L(a); break;
    case E_CALL: case E_BUILT: case E_SCOPY: ge(e); break;
    default: eff(e->a); eff(e->b);
    }
    tn = m;
}
/* ---- Bedingungen: Sprung nach t, wenn e == sense */
static void compare(int o, struct node *a, struct node *b, int t, int sense) {
    struct node *x; struct opd *q; int eq, sg, z; unsigned v;
    if (o == E_EQ || o == E_NE) {
        eq = (o == E_EQ) == sense; if (a->op == E_NUM && !a->v) { x = a; a = b; b = x; } z = b->op == E_NUM && !b->v;
        if (WIDE(a->k)) { if (z) { ge(a); OA(STB, T0); OA(IOR, T0); S(eq ? SZA : RZA, t); return; } pre2(a, b); R(R_LEQ); S(eq ? RZA : SZA, t); return; }
        if (z) { ge(a); S(eq ? SZA : RZA, t); return; }
        q = two(a, b, 1); O(CPA, q); if (eq) J2(t); else { z = newlab(); J2(z); J(t); L(z); } return;
    }
    if (o == E_GT || o == E_LE) { x = a; a = b; b = x; } if (o == E_GE || o == E_LE) sense = !sense;       /* jetzt a < b */
    sg = !UNS(a->k) && !UNS(b->k);
    if (WIDE(a->k)) { if (sg && b->op == E_NUM && !b->v) { ge(a); S(sense ? SBM : SBP, t); return; } pre2(a, b); R(sg ? R_LTS : R_LTU); S(sense ? RZA : SZA, t); return; }
    if (sg && b->op == E_NUM && !b->v) { ge(a); S(sense ? SAM : SAP, t); return; }
    if (b->op == E_NUM) { v = b->v; ge(a); W(CMA); if (sg) ON(ADA, 0x8000); W(CLE); ON(ADA, sg ? v + 0x8000 : v); }
    else if (a->op == E_NUM) { v = a->v; ge(b); if (sg) ON(ADA, 0x8000); W(CLE); ON(ADA, sg ? ~(v + 0x8000) : ~v); }
    else { q = two(a, b, 0); if (sg) O(LDB, q); W(CMA); if (sg) { ON(ADA, 0x8000); ON(ADB, 0x8000); } W(CLE); if (sg) OA(ADA, RB); else O(ADA, q); }
    S(sense ? SES : SEC, t);
}
static void cond(struct node *e, int t, int sense) {
    int m = tn, x;
    switch (e->op) {
    case E_NUM: if ((e->v != 0) == sense) J(t); return;
    case E_LNOT: cond(e->a, t, !sense); return;
    case E_LAND: case E_LOR: if ((e->op == E_LAND) == sense) { x = newlab(); cond(e->a, x, !sense); cond(e->b, t, sense); L(x); } else { cond(e->a, t, sense); cond(e->b, t, sense); } return;
    case E_EQ: case E_NE: case E_LT: case E_GT: case E_LE: case E_GE: compare(e->op, e->a, e->b, t, sense); tn = m; return;
    }
    ge(e); if (WIDE(e->k)) { if (e->k == FLOAT) sh(SBL, 1); OA(STB, T0); OA(IOR, T0); } S(sense ? RZA : SZA, t); tn = m;
}

/* ---- Baum einlesen; Kommazahlen und 32-Bit-Rechnung werden zu Aufrufen der Bibliothek */
static struct node *tree(void) {
    unsigned w = rw(); int o = w >> 4, k = w & 15, q; struct node *n, *a, *b;
    switch (o) {
    case E_NONE: return 0;
    case E_NUM: n = mk(o, k, 0, 0); if (WIDE(k)) { n->v = (unsigned long)rw() << 16; n->v |= rw(); } else if (k == INT || k == SCHAR) n->v = (int)rw(); else n->v = rw(); return n;
    case E_VAR: case E_SA: case E_FN: n = mk(o, k, 0, 0); n->s = rw(); n->num = rw(); n->off = rw(); return n;
    case E_HOLD: n = mk(o, k, 0, 0); n->s = rw(); return n;
    case E_DEREF: case E_NOT: case E_LNOT: return mk(o, k, tree(), 0);
    case E_BITS: return mk(E_CAST, k, tree(), 0);           /* gleiche Bits, anderer Typ */
    case E_NEG: a = tree(); return k == FLOAT ? call(R_FNEG, k, a, 0) : mk(o, k, a, 0);
    case E_CAST:
        a = tree(); q = a->k; if (k == FLOAT && q != FLOAT) { w = UNS(q); if (!WIDE(q)) a = mk(E_CAST, w ? ULONG : LONG, a, 0); return call(w ? R_UITOF : R_ITOF, k, a, 0); }
        if (q == FLOAT && k && k != FLOAT) { if (k == ULONG) return call(R_FTOUI, k, a, 0); a = call(R_FTOI, LONG, a, 0); return k == LONG ? a : mk(E_CAST, k, a, 0); } return mk(E_CAST, k, a, 0);
    case E_COND: n = tree(); a = tree(); a = mk(o, k, a, tree()); a->c = n; return a;
    case E_ASSOP: case E_POSTOP: case E_SCOPY: w = rw(); a = tree(); a = mk(o, k, a, tree()); a->c = (struct node *)w; return a;
    case E_BUILT: w = rw(); a = mk(o, k, 0, tree()); a->c = (struct node *)w; return a;
    }
    a = tree(); b = tree(); q = a->k;
    if (o >= E_ADD && o <= E_GE) {
        if (q == FLOAT) {
            if (o == E_GT || o == E_GE) { n = a; a = b; b = n; o = o == E_GT ? E_LT : E_LE; }
            return o >= E_EQ ? mk(o, INT, call(R_FCMP, INT, a, b), numn(0, INT)) : call(o == E_ADD ? R_FADD : o == E_SUB ? R_FSUB : o == E_MUL ? R_FMUL : R_FDIV, FLOAT, a, b);
        }
        if (WIDE(q)) {
            q = q == ULONG; w = 0; switch (o) { case E_MUL: w = R_LMUL; break; case E_DIV: w = q ? R_LUDIV : R_LSDIV; break; case E_MOD: w = q ? R_LUMOD : R_LSMOD; break; case E_SHL: w = R_LSHL; break; case E_SHR: w = q ? R_LSHR : R_LSAR; }
            if (w) { a = mk(E_RT, k, a, b); a->c = (struct node *)w; return a; }
        }
    }
    return mk(o, k, a, b);
}

/* ---- Rekursion innerhalb der Datei: Tabellen von CC3 auswerten */
#define MAXF 250
static int nf, cur, ntk; static char vis[MAXF];
static void scan(void) {                    /* Funktionen nummerieren (Nummer + 1 steht in N_SYM), Funktionen mit genommener Adresse sammeln */
    unsigned e = TABTOP, b, p, w; int i, n; nf = 0;
    while (e > peek(C_TAB)) { b = e - get1(e - 1); if (nf == MAXF) stop("too many functions"); poke(FBASE(nf++), b); poke(get1(e - 2) + N_SYM, nf); e = b; }
    for (i = 0; i < nf; i++) { b = peek(FBASE(i)); e = i ? peek(FBASE(i-1)) : TABTOP; n = get1(e - 4); for (p = e - 6 - n; n; n--) { w = get1(p++); if (w & 0x8000) { w = peek((w & 0x7FFF) + N_SYM); if (w && w <= nf && ntk < 80) poke(TKN(ntk++), w - 1); } } }
}
static int recursive(int f) {               /* kann f sich selbst wieder erreichen? */
    unsigned e, p, w; int i, n, w0 = 0, w1 = 1, g; for (i = 0; i < nf; i++) vis[i] = 0; poke(WL(0), f);
    while (w0 < w1) {
        g = peek(WL(w0++)); e = g ? peek(FBASE(g-1)) : TABTOP; n = get1(e - 4);
        for (p = e - 6 - n; n; n--) { w = get1(p++); if (w & 0x8000) continue; w = peek(w + N_SYM); if (!w || w > nf) continue; if (--w == f) return 1; if (!vis[w]) { vis[w] = 1; poke(WL(w1++), w); } }
        if (get1(e - 3) & 1) for (i = 0; i < ntk; i++) { w = peek(TKN(i)); if (w == f) return 1; if (!vis[w]) { vis[w] = 1; poke(WL(w1++), w); } }
    }
    return 0;
}
/* ---- Funktion */
static void function(void) {
    unsigned b = peek(FBASE(cur)), v; int i, n, np0, slot = 0, any = 0;
    fname = rw(); fnum = rw(); np0 = rw(); fk = rw();
    for (i = 0; i < 64; i++) lhd[i] = -1; nref = nlit = ni = nown = tmax = naggw = nstk = argmax = icall = mem = 0; li0 = 0xFFFF;
    v = (cur ? peek(FBASE(cur-1)) : TABTOP) - 6; nvar = get1(v); n = nvar + get1(v + 1); if (n > MAXV) stop("too many local variables");
    for (i = 0; i < n; i++) { poke(VINFO(i), get1(b++)); if (peek(VINFO(i)) & (V_TAKEN | V_AGG)) any = 1; }
    rec = any && (peek(C_OPT) & O_REC || recursive(cur));
    for (i = 0; i < n; i++) {
        v = peek(VINFO(i)) & V_SIZE; if (!v) v = 1; if (!(peek(VINFO(i)) & V_AGG) && (i < np0 || !rec || !(peek(VINFO(i)) & V_TAKEN))) { poke(VPOS(i), slot); slot += v; }
        if (peek(VINFO(i)) & V_AGG) { if (rec) { poke(VPOS(i), nstk); nstk += v; } else { poke(VPOS(i), naggw); naggw += v; } } else if (rec && (peek(VINFO(i)) & V_TAKEN)) {
            if (i < np0) { op = od; for (n = 0; n < v; n++) { OA(LDA, FP); if (nstk + n) ON(ADA, nstk + n); OA(STA, T0); O(LDA, opd(M_SLOT, peek(VPOS(i)) + n)); OI(STA, T0); } n = nvar + get1((cur ? peek(FBASE(cur-1)) : TABTOP) - 5); }
            poke(VPOS(i), nstk); nstk += v; }
        if (i == np0 - 1) npw = slot;
    }
    if (!np0) npw = 0; if (slot > 2000) stop("too many local variables"); tbase = slot; tn = 0; cur++;
}
static void name(unsigned s, unsigned num) {
    static union { char c[72]; unsigned w[36]; } b; const char *p; int i, n;
    if (s && s < 0x100) { p = rtn; while (--s) while (*p++) ; for (n = 0; b.c[n] = *p++; n++) ; } else objname(b.c, s, num); n = slen(b.c); b.c[n+1] = 0; for (i = 0; i <= n >> 1; i++) ww(b.w[i]);
}
static void endfn(void) {
    int i; unsigned p, a, b; nlab = rw();
    ww(R_FUNC); name(fname, fnum); ww(npw); ww(tbase + tmax); ww(naggw); ww(nstk); ww((icall ? F_ICALL : 0) | (rec ? F_REC : 0) | (mem && !rec ? F_MEM : 0)); ww(argmax); ww(nlab + nown);
    ww(nref); for (i = 0; i < nref; i++) { ww(peek(RCNT(i))); name(peek(RS(i)), peek(RNUM(i))); }
    ww(nlit); for (i = 0; i < nlit; i++) { ww(peek(LT(i))); ww(peek(LO(i))); }
    ww(ni >> 1); for (p = 0x4000; p < 0x4000 + ni; p += 2) { a = get1(p); b = get1(p + 1); if ((a >> 12 == I_L || a >> 12 == I_J || a >> 12 == I_S) && (b & 0x8000)) b = (b & 0x7FFF) + nlab; ww(a); ww(b); }
}
static void cases(void) {
    int k = rw(), n = rw(), w = WIDE(k), y, z; struct opd *p[2]; unsigned h, l; if (w) { tp(p); stpair(p); }
    while (n--) {
        op = od + 2; h = rw(); l = rw(); if (!w) { ON(CPA, l); J2(rw()); continue; }
        y = newlab(); z = newlab(); O(LDA, p[1]); ON(CPA, l); J2(y); J2(z); L(y); O(LDA, p[0]); ON(CPA, h); J2(rw()); L(z);
    }
    J(rw());
}
int main(void) {
    char n[80]; unsigned w; int l;
    bank(0); bgets(n, C_FILE, 80); ext(n, "O"); ropen("CC3.TMP"); wopen(n, 2); if (peek(C_NAM) > TB0) stop("too many names"); scan();
    while ((w = rw()) != S_EOF) {
        np = nd; op = od; tn = 0; arp = ars;
        switch (w) {
        case S_FUNC: function(); break; case S_END: endfn(); break;
        case S_EXPR: eff(tree()); break; case S_LABEL: L(rw()); break; case S_JUMP: J(rw()); break;
        case S_TRUE: case S_FALSE: l = rw(); cond(tree(), l, w == S_TRUE); break;
        case S_RETV: ge(tree()); case S_RET: it(I_RET << 12, 0); break;
        case S_SWITCH: l = rw(); ge(tree()); J(l); break; case S_CASES: cases(); break;
        default: stop("intermediate file damaged");
        }
    }
    rclose(); wclose(); tmp('3'); nextsrc(); return 0;
}
