/* CC3.PRG: Typpruefung und Rechnen mit Konstanten. Liest CC2.TMP, schreibt CC3.TMP und die Vorbelegungen nach NAME.O
   Bank 0: Namen und Typen (von CC2).  Bank 1: 4000 Vorbelegung der laufenden Variablen, 6000 Adressen darin, ab 7FBF abwaerts Tabellen fuer CC4 */
#include "cc.h"
#define IMG     0x4000
#define REL     0x6000
#define RELEND  0x7000
struct node { int op; unsigned t; union { struct { struct node *a, *b, *c; }; long v; struct { unsigned s, num; int off; }; }; };
#define MAXN 300
static struct node nd[MAXN], *np = nd; static unsigned tab;
/* laufende Funktion */
#define MAXL 200
#define MAXV 100                        /* Aufrufe mit variablen Argumenten je Funktion */
#define MAXC 140
static char taken[MAXL]; static unsigned vbuf[MAXV], cal[MAXC], fret, fname, fnum; static int nv, ncal, ficall, hid; static int swk[12], sws; static long nval;

/* ---- Knoten */
static struct node *mk(int op, unsigned t, struct node *a, struct node *b) { struct node *n = np++; if (n >= nd + MAXN) err(M_COMPLEX); n->op = op; n->t = t; n->a = a; n->b = b; return n; }
static struct node *numt(long v, unsigned t) { struct node *n = mk(E_NUM, t, 0, 0); n->v = wrap(v, TK(t)); return n; }
static struct node *numi(int v) { return numt(v, BT(INT)); }
static struct node *var(int op, unsigned t, unsigned s, unsigned num, int off) { struct node *n = mk(op, t, 0, 0); n->s = s; n->num = num; n->off = off; return n; }
static void callee(unsigned s) { int i; for (i = 0; i < ncal; i++) if (cal[i] == s) return; if (ncal == MAXC) err(M_LOCALS); cal[ncal++] = s; }
static struct node *addrof(struct node *e, unsigned pt) {
    if (e->op == E_DEREF) { e = e->a; e->t = pt; return e; }
    if (e->s & 0x8000 && !(e->s & VAB)) taken[e->s & 0xFF] = 1;
    e->op = E_SA; e->t = pt; return e;
}
static struct node *deref(struct node *e, unsigned t) { if (e->op == E_SA) { e->op = E_VAR; e->t = t; return e; } return mk(E_DEREF, t, e, 0); }
static struct node *rv(struct node *e) {    /* Feld -> Zeiger, Funktion -> Adresse */
    int k = TK(e->t); if (k == ARR) return addrof(e, ptr(TB(e->t))); if (k == FUNC) { callee(e->s | 0x8000); e->t = ptr(e->t); } return e;
}
static struct node *retype(struct node *e, unsigned t) {
    switch (e->op) { case E_NUM: e->v = wrap(e->v, TK(t)); case E_SA: case E_FN: case E_VAR: case E_DEREF: e->t = t; return e; }
    if (TK(e->t) == PTR && TK(t) == PTR) { e->t = t; return e; } return mk(E_CAST, t, e, 0);
}
static struct node *cast(struct node *e, unsigned t) {
    int k = TK(t), q = TK(e->t);
    if (k == q && k != PTR) return e; if (k == VOID) return mk(E_CAST, t, e, 0);
    if (e->op == E_NUM) {
        if (q == FLOAT) { e->v = k == ULONG ? (long)(unsigned long)__float(e->v) : (long)__float(e->v); }
        else if (k == FLOAT) { e->v = __bits(q == ULONG ? (float)(unsigned long)e->v : (float)e->v); e->t = t; return e; }
        e->v = wrap(e->v, k); e->t = t; return e;
    }
    if (k != FLOAT && q != FLOAT && !wide(k) && !wide(q) && !isbyte(t) && !isbyte(e->t)) return retype(e, t);
    return mk(E_CAST, t, e, 0);
}
static struct node *conv(struct node *e, unsigned t) {
    int k = TK(t), q; e = rv(e); q = TK(e->t); if (q == VOID) err(M_VOIDVAR);
    if (k == STRUCT || q == STRUCT) { if (t != e->t) err(M_OPER); return e; }
    if (k == PTR) {
        if (q == PTR) { if (TK(TB(t)) != VOID && TK(TB(e->t)) != VOID && !same(t, e->t) && !(isbyte(TB(t)) && isbyte(TB(e->t)))) warn(W_PTR); return retype(e, t); }
        if (q == FLOAT) err(M_OPER); if (e->op != E_NUM || e->v) warn(W_INTPTR);
    } else if (q == PTR) { if (k == FLOAT) err(M_OPER); warn(W_INTPTR); }
    return cast(e, t);
}
static struct node *prom(struct node *e) { e = rv(e); return isbyte(e->t) ? cast(e, BT(INT)) : e; }
static struct node *bin(int o, struct node *l, struct node *r);
static struct node *padd(struct node *q, struct node *i, int sub) {
    unsigned b = TB(q->t), z; struct node *n; if (TK(b) == FUNC || TK(b) == STRUCT && !TL(b)) err(M_INCOMP); if (!isint(i->t)) err(M_OPER);
    z = TK(b) == VOID ? 1 : TS(b); i = cast(i, BT(uns(TK(i->t)) ? UINT : INT)); if (z != 1) i = bin(E_MUL, i, numt(z, BT(UINT)));
    if (i->op == E_NUM) {
        if (sub) i->v = (unsigned)-(unsigned)i->v; sub = 0; if (!i->v) return q;
        if (q->op == E_SA) { q->off += (int)i->v; return q; } if (q->op == E_NUM) { q->v = (unsigned)(q->v + i->v); return q; }
        if (q->op == E_ADD && q->b->op == E_NUM) { q->b->v = (unsigned)(q->b->v + i->v); return q; }
    }
    n = mk(sub ? E_SUB : E_ADD, q->t, q, i); return n;
}
static long fold(int o, long a, long b, int k) {
    if (k == FLOAT) {
        float x = __float(a), y = __float(b);
        switch (o) { case E_ADD: x += y; break; case E_SUB: x -= y; break; case E_MUL: x *= y; break; case E_DIV: x /= y; break; case E_EQ: return x == y; case E_NE: return x != y; case E_LT: return x < y; case E_GT: return x > y; case E_LE: return x <= y; case E_GE: return x >= y; } return __bits(x);
    }
    switch (o) {
    case E_ADD: return a + b; case E_SUB: return a - b; case E_MUL: return a * b; case E_AND: return a & b; case E_OR: return a | b; case E_XOR: return a ^ b;
    case E_SHL: return b > 31 ? 0 : a << (int)b; case E_SHR: if (b > 31) b = 31; return k == ULONG ? (unsigned long)a >> (int)b : a >> (int)b;
    case E_EQ: return a == b; case E_NE: return a != b;
    }
    if (k == ULONG) { unsigned long x = a, y = b; switch (o) { case E_DIV: case E_MOD: if (!y) err(M_DIV0); return o == E_DIV ? x / y : x % y; case E_LT: return x < y; case E_GT: return x > y; case E_LE: return x <= y; } return x >= y; }
    switch (o) { case E_DIV: case E_MOD: if (!b) err(M_DIV0); return o == E_DIV ? a / b : a % b; case E_LT: return a < b; case E_GT: return a > b; case E_LE: return a <= b; } return a >= b;
}
static struct node *bin(int o, struct node *l, struct node *r) {
    int k, q, cmp = o >= E_EQ && o <= E_GE, z; struct node *n; unsigned t;
    l = prom(l); r = prom(r); k = TK(l->t); q = TK(r->t); if (k < INT || k > PTR || q < INT || q > PTR) err(M_OPER);
    if (k == PTR || q == PTR) {
        if (o == E_ADD) { if (k == PTR && q == PTR) err(M_OPER); return k == PTR ? padd(l, r, 0) : padd(r, l, 0); } if (o == E_SUB && k == PTR && q != PTR) return padd(l, r, 1);
        if (o == E_SUB && k == PTR) {
            if (!same(l->t, r->t)) err(M_OPER); t = TB(l->t); z = TK(t) == VOID ? 1 : TS(t);
            if (l->op == E_SA && r->op == E_SA && l->s == r->s && l->num == r->num) n = numi(l->off - r->off); else n = mk(E_SUB, BT(INT), l, r);
            return z == 1 ? n : z == 2 && n->op != E_NUM ? mk(E_SHR, BT(INT), n, numi(1)) : bin(E_DIV, n, numi(z));
        }
        if (!cmp || k == FLOAT || q == FLOAT || wide(k) || wide(q)) err(M_OPER); if (k != PTR && l->op != E_NUM || q != PTR && r->op != E_NUM) warn(W_INTPTR);
        return mk(o, BT(INT), cast(l, BT(UINT)), cast(r, BT(UINT)));
    }
    if (o == E_SHL || o == E_SHR) q = INT; else { if (q > k) k = q; q = k; } if (k == FLOAT && (o >= E_AND && o <= E_SHR || o == E_MOD)) err(M_OPER);
    l = cast(l, BT(k)); r = cast(r, BT(q)); t = BT(cmp ? INT : k);
    if (l->op == E_NUM && r->op == E_NUM) { l->v = wrap(fold(o, l->v, r->v, k), TK(t)); l->t = t; return l; }
    if (k != FLOAT) {
        if (l->op == E_NUM && (o == E_ADD || o == E_MUL || o >= E_AND && o <= E_XOR)) { n = l; l = r; r = n; }
        if (r->op == E_NUM) {
            if (!r->v && (o == E_ADD || o == E_SUB || o >= E_OR && o <= E_SHR) || r->v == 1 && (o == E_MUL || o == E_DIV)) return l;
            if ((o == E_ADD || o == E_MUL) && l->op == o && l->b->op == E_NUM && !wide(k)) { l->b->v = wrap(o == E_ADD ? l->b->v + r->v : l->b->v * r->v, k); return l; }
        }
    }
    return mk(o, t, l, r);
}
static int lv(struct node *e) { return e->op == E_VAR || e->op == E_DEREF; }
static struct node *assign(struct node *l, struct node *r) {
    struct node *n; int k = TK(l->t); if (!lv(l) || k == ARR) err(M_LVAL); r = conv(r, l->t);
    if (k == STRUCT) { if (!lv(r)) err(M_OPER); n = mk(E_SCOPY, l->t, l, r); n->c = (struct node *)TS(l->t); return n; }
    return mk(E_ASSIGN, l->t, l, r);
}
static struct node *assop(int o, struct node *l, struct node *r, int op) {      /* l o= r: das Ziel wird einmal ausgewertet, E_HOLD steht fuer seinen Wert */
    struct node *h, *n; unsigned t = l->t; int k = TK(t); if (!lv(l) || k == ARR || k == STRUCT) err(M_LVAL);
    h = var(E_HOLD, t, 0, 0, 0); h->s = ++hid; n = mk(op, t, l, 0); n->c = (struct node *)hid; n->b = cast(bin(o, h, r), t); return n;
}
static struct node *test(struct node *e) { int k; e = rv(e); k = TK(e->t); if (k == VOID || k == STRUCT) err(M_OPER); return e; }


/* ---- Baum einlesen und pruefen */
static struct node *tree(void);
static struct node *call(struct node *f) {
    unsigned t = f->t, p, z = 0, buf = 0; struct node *n, *last = 0, *e, *va = 0; 
    if (TK(t) == PTR && f->op != E_FN) { t = TB(t); ficall = 1; } else if (f->op == E_FN) { if (TK(t) == PTR) t = TB(t); callee(f->s); } if (TK(t) != FUNC) err(M_NOFUN); en = f->op == E_FN ? f->s : 0;
    n = mk(E_CALL, TB(t), f, 0); p = TL(t);
    while (rw()) {                          /* E_ARG .. E_NONE */
        e = tree(); if (p) { e = conv(e, peek(p + 1)); p = peek(p); }
        else if (TS(t)) { e = prom(e); if (isagg(e->t) || TK(e->t) == VOID) err(M_OPER); if (TS(t) & 1) { if (!z) { if (nv == MAXV) err(M_LOCALS); buf = VAB + nv++; } e = assign(var(E_VAR, e->t, 0x8000 | buf, 0, z), e); z += TS(e->t); va = va ? mk(E_COMMA, e->t, va, e) : e; goto next; } }
        else err(M_ARGN);
        e = mk(E_ARG, e->t, e, 0); if (last) last->b = e; else n->b = e; last = e;
    next: ;
    }
    if (p) err(M_ARGN);
    if (TS(t) & 1) {
        if (va) { vbuf[buf - VAB] = z >> 1 | V_AGG; e = var(E_SA, BT(PTR), 0x8000 | buf, 0, 0); e = mk(E_COMMA, e->t, va, e); } else e = numt(0, BT(UINT));
        e = mk(E_ARG, e->t, e, 0); if (last) last->b = e; else n->b = e;
    }
    return n;
}
static struct node *builtin(void) {
    static const char want[] = { 9, 2, 3, 1, 2, 1, 1, 0, 0, 0, 3, 3 }; int o = rw() - K_SYSCALL, i = 0; struct node *n, *e, *l = 0;
    n = mk(E_BUILT, BT(o == 0 || o == 1 || o == 3 ? UINT : VOID), 0, 0); n->c = (struct node *)(o + K_SYSCALL);
    while (rw()) { e = prom(tree()); i++; if (o == 5 || o == 6) { e = cast(e, BT(o == 5 ? FLOAT : ULONG)); if (e->op == E_NUM) e->t = BT(o == 5 ? ULONG : FLOAT); else e = mk(E_BITS, BT(o == 5 ? ULONG : FLOAT), e, 0); } else e = cast(e, BT(UINT));
        e = mk(E_ARG, e->t, e, 0); if (l) l->b = e; else n->b = e; l = e; }
    if (o ? i != want[o] : !i || i > 9) err(M_BUILT); if (o == 5 || o == 6) return n->b->a; if (o <= 2) { e = n->b; if (e->a->op != E_NUM || o && e->b->a->op != E_NUM) err(M_BUILT); } return n;
}
static struct node *tree(void) {
    unsigned w = rw(), t, s, n; int o = w >> 4, k = w & 15; struct node *e, *b, *m; long v;
    switch (o) {
    case E_NONE: return 0;
    case E_NUM: v = 0; if (wide(k)) v = (unsigned long)rw() << 16; else if (k == INT) return numt((int)rw(), BT(k)); return numt(v | rw(), BT(k));
    case E_VAR: s = rw(); n = rw(); t = rw(); k = isbyte(t); return var(E_VAR, t, s, n | (k && !(s & 0x8000) ? BYTEVAR : 0), k);
    case E_FN: s = rw(); n = rw(); return var(E_FN, rw(), s, n, 0);
    case E_CAST: t = rw(); e = rv(tree()); k = TK(t); o = TK(e->t); if (!k) return cast(e, t); if (k > PTR || o > PTR || !o || k == PTR && o == FLOAT || k == FLOAT && o == PTR) err(M_OPER); return cast(e, t);
    case E_DOT:
        n = rw(); e = tree(); en = n; t = e->t; if (TK(t) != STRUCT) err(M_NOMEM); if (!TL(t)) err(M_INCOMP); for (w = TB(t); w; w = peek(w)) if (peek(w + 1) == n) break; if (!w) err(M_NOMEM); t = peek(w + 2); n = peek(w + 3);
        if (e->op == E_VAR) { e->off += n; e->t = t; return e; } if (e->op != E_DEREF) err(M_LVAL); e = e->a; e->t = ptr(BT(CHAR)); return deref(padd(e, numt(n, BT(UINT)), 0), t);
    case E_NEG: e = prom(tree()); k = TK(e->t); if (k < INT || k > FLOAT) err(M_OPER); if (e->op == E_NUM) { if (k == FLOAT) { if (e->v) e->v ^= 0x80000000; } else e->v = wrap(-e->v, k); return e; } return mk(E_NEG, e->t, e, 0);
    case E_NOT: e = prom(tree()); if (!isint(e->t)) err(M_OPER); if (e->op == E_NUM) { e->v = wrap(~e->v, TK(e->t)); return e; } return mk(E_NOT, e->t, e, 0);
    case E_LNOT: e = test(tree()); if (e->op == E_NUM) return numi(!e->v); return mk(E_LNOT, BT(INT), e, 0);
    case E_PLUS: return prom(tree());
    case E_ADDR: e = tree(); if (TK(e->t) == FUNC) return rv(e); if (!lv(e)) err(M_LVAL); return addrof(e, ptr(e->t));
    case E_DEREF: e = rv(tree()); if (TK(e->t) != PTR) err(M_PTR); t = TB(e->t); k = TK(t); if (k == FUNC) return e; if (k == VOID || k == STRUCT && !TL(t)) err(M_PTR); return deref(e, t);
    case E_SIZEOF: m = np; t = tree()->t; np = m; complete(t); return numt(TS(t), BT(UINT));
    case E_COND: {
        struct node *c = test(tree()); int q; e = rv(tree()); b = rv(tree()); k = TK(e->t); q = TK(b->t);
        if (k == PTR || q == PTR) t = k != PTR ? b->t : q == PTR && TK(TB(e->t)) == VOID ? b->t : e->t; else if (!k && !q) t = e->t; else { if (!k || !q || k == STRUCT || q == STRUCT) err(M_OPER); if (q > k) k = q; t = BT(k < INT ? INT : k); }
        if (TK(t)) { e = conv(e, t); b = conv(b, t); } if (c->op == E_NUM) return c->v ? e : b; e = mk(E_COND, t, e, b); e->c = c; return e; }
    case E_COMMA: e = tree(); b = rv(tree()); return mk(E_COMMA, b->t, e, b);
    case E_ASSIGN: e = tree(); return assign(e, tree());
    case E_ASSOP: case E_POSTOP: k = rw(); e = tree(); return assop(k, e, tree(), o);
    case E_CALL: return call(tree());
    case E_BUILT: return builtin();
    case E_LAND: case E_LOR:
        e = test(tree()); b = test(tree()); if (e->op == E_NUM) { if ((e->v != 0) == (o == E_LOR)) return numi(o == E_LOR); if (b->op == E_NUM) return numi(b->v != 0); } return mk(o, BT(INT), e, b);
    }
    e = tree(); return bin(o, e, tree());
}

/* ---- Ausgabe der Baeume */
static void wt(struct node *n) {
    int k, o; for (;;) {
        if (!n) { ww(E_NONE); return; } o = n->op; k = TK(n->t); if (k >= PTR) k = k == PTR ? UINT : PTR; ww(o << 4 | k);
        switch (o) {
        case E_NUM: if (wide(k)) ww(n->v >> 16); ww(n->v); return;
        case E_VAR: case E_SA: case E_FN: ww(n->s); ww(n->num); ww(n->off); return;
        case E_HOLD: ww(n->s); return;
        case E_COND: wt(n->c); wt(n->a); n = n->b; continue;
        case E_ASSOP: case E_POSTOP: case E_SCOPY: case E_BUILT: ww((unsigned)n->c); if (o != E_BUILT) wt(n->a); n = n->b; continue;
        case E_DEREF: case E_CAST: case E_NEG: case E_NOT: case E_LNOT: case E_BITS: n = n->a; continue;
        }
        wt(n->a); n = n->b;
    }
}
static void sexpr(struct node *e) { ww(S_EXPR); wt(e); }

/* ---- Vorbelegung: Abbild in Bank 1 */
static unsigned ihi, irel; static int dynv;
static void iput(int off, int k, long v) {
    unsigned w = IMG + ((unsigned)off >> 1); if (w >= REL - 2) err(M_BIG); while (ihi <= w + 1) put1(ihi++, 0);
    if (k == CHAR || k == SCHAR) { k = (int)v & 255; put1(w, off & 1 ? get1(w) & 0xFF00 | k : get1(w) & 255 | k << 8); } else { if (wide(k)) put1(w++, v >> 16); put1(w, v); }
}
static void inits(void) {                   /* S_DATA Name Nummer Variable, Elemente, S_EDATA Typ */
    unsigned s = rw(), num = rw(), t, p, n, w; int off, k, i; struct node *e;
    ihi = IMG; irel = REL; dynv = rw(); np = nd;
    if (dynv) { e = mk(E_SCOPY, BT(VOID), var(E_VAR, BT(VOID), dynv, 0, 0), var(E_VAR, BT(VOID), s, num, 0)); e->c = 0; sexpr(e); }
    for (;;) {
        w = rw(); if (w >= 0x8000) { lno = w & 0x7FFF; continue; } if (w == S_FILE) { file = rw(); continue; } if (w == S_EDATA) break; off = rw();
        if (w == S_CHARS) { n = rw(); for (i = 0; i < n; i++) { if (!(i & 1)) p = rw(); iput(off + i, CHAR, i & 1 ? p : p >> 8); } continue; }
        t = rw(); np = nd; e = conv(tree(), t); k = TK(t);
        if (e->op == E_NUM) iput(off, k, e->v);
        else if (e->op == E_FN || e->op == E_SA && !(e->s & 0x8000)) { iput(off, UINT, 0); if (irel >= RELEND - 4) err(M_BIG); put1(irel++, off >> 1); put1(irel++, e->s); put1(irel++, e->num | (e->op == E_FN ? 0x8000 : 0)); put1(irel++, e->op == E_FN ? 0 : e->off); }
        else if (dynv) sexpr(assign(var(E_VAR, t, dynv, 0, off), e)); else err(M_NOCONST);
    }
    t = rw(); n = irel - REL >> 2; w = TS(t) + 1 >> 1;
    ow(R_DATA); oname(s, num); ow(TS(t)); ow(!isagg(t) && !n); ow(n); for (p = REL; p < irel; p += 4) { ow(get1(p)); ow(get1(p + 2) & 0x8000 ? L_FPTR : L_BYTE); ow(get1(p + 3)); oname(get1(p + 1), get1(p + 2) & 0x7FFF); }
    if (ihi - IMG < w) w = ihi - IMG; ow(w); for (p = IMG; w; w--) ow(get1(p++));
}

/* ---- Anweisungen */
static void function(void) { int i; fname = rw(); fnum = rw(); i = rw(); fret = rw(); ww(fname); ww(fnum); ww(i); ww(TK(fret)); for (i = 0; i < MAXL; i++) taken[i] = 0; nv = ncal = ficall = hid = sws = 0; }
static void endfn(void) {
    unsigned p; int i, n; ww(rw()); n = rw(); tab -= n + nv + ncal + 6; if (tab < TABMIN) err(M_FULL); p = tab;
    for (i = 0; i < n; i++) put1(p++, rw() | (taken[i] ? V_TAKEN : 0)); for (i = 0; i < nv; i++) put1(p++, vbuf[i]); for (i = 0; i < ncal; i++) put1(p++, cal[i]);
    put1(p++, n); put1(p++, nv); put1(p++, ncal); put1(p++, ficall | fnum << 1); put1(p++, fname); put1(p, n + nv + ncal + 6);
}
int main(void) {
    unsigned w; int l, n; struct node *e;
    bank(0); hp = peek(C_TOP); tab = TABTOP; openobj(2); ropen("CC2.TMP"); wopen("CC3.TMP", 1);
    while ((w = rw()) != S_EOF) {
        np = nd; if (w >= 0x8000) { lno = w & 0x7FFF; continue; } if (w == S_FILE) { file = rw(); continue; } if (w == S_DATA) { inits(); continue; }
        if (w != S_EXPR && w != S_TRUE && w != S_FALSE && w != S_RETV) ww(w);
        switch (w) {
        case S_FUNC: function(); break; case S_END: endfn(); break;
        case S_EXPR: e = tree(); if (e->op == E_EQ) warn(W_EQ); sexpr(e); break;
        case S_LABEL: case S_JUMP: ww(rw()); break;
        case S_TRUE: case S_FALSE: l = rw(); e = test(tree()); while (e->op == E_LNOT) { e = e->a; w = S_TRUE + S_FALSE - w; } if (e->op == E_NUM) { if ((e->v != 0) == (w == S_TRUE)) { ww(S_JUMP); ww(l); } break; } ww(w); ww(l); wt(e); break;
        case S_RETV: e = rv(tree()); if (!TK(fret)) { if (TK(e->t)) err(M_VOIDRET); sexpr(e); ww(S_RET); } else { e = conv(e, fret); ww(w); wt(e); } break;
        case S_SWITCH: ww(rw()); e = prom(tree()); if (!isint(e->t)) err(M_OPER); if (sws == 12) err(M_COMPLEX); swk[sws++] = TK(e->t); wt(e); break;
        case S_CASES: ww(l = swk[--sws]); ww(n = rw()); while (n--) { nval = (unsigned long)rw() << 16; nval |= rw(); nval = wrap(nval, l); ww(nval >> 16); ww(nval); ww(rw()); } ww(rw()); break;
        }
    }
    ww(S_EOF); closeobj(); poke(C_TOP, hp); poke(C_TAB, tab); rclose(); wclose(); tmp('2'); chain('4'); return 0;
}
