/* CC2.PRG: Syntax, Deklarationen, Namen. Liest CC1.TMP, schreibt Baeume ohne Typpruefung nach CC2.TMP und Zeichenketten nach NAME.O
   Bank 0: Namen (von CC1), dahinter Typen und globale Symbole (aufwaerts), lokale Symbole (abwaerts ab 78FF) */
#include "cc.h"
/* Symbol: verdecktes Symbol, Name, Art, Typ, Nummer oder Wert, -, Verkettung im Block, Merkmale | Ebene << 8 */
enum { Y_GLOB = 1, Y_LOC, Y_FUNC, Y_TYPEDEF, Y_CONST, Y_TAG };
#define YKIND(s) peek((s) + 2)
#define YTYPE(s) peek((s) + 3)
#define YNUM(s)  peek((s) + 4)
#define YFL(s)   peek((s) + 7)
#define Y_DEF   1
#define Y_EXT   2                       /* nur mit extern erklaert */

struct node { int op; union { struct { struct node *a, *b, *c; }; struct { long v; int k; }; struct { unsigned s, num, t; }; }; };
#define MAXN 300
static struct node nd[MAXN], *np = nd;
static unsigned tk, nk, pend; static unsigned long tv, nv; static int la, nline, pline; static unsigned nfile, lline, lfile;
static union { char c[1026]; unsigned w[513]; } sb; static int sl;
static unsigned lp, scope; static int level, uniq = 2;
/* laufende Funktion */
#define MAXL 160
static unsigned linfo[MAXL]; static int nloc, nlab, dead;
#define MAXC 120
static int brkl, conl, insw; static struct { long v; int l; } cs[MAXC]; static int nc, cs0, defl;
#define MAXG 24
static unsigned gn[MAXG]; static int gl[MAXG], gd[MAXG], ng;

/* ---- Token */
static void rd(void) {
    unsigned p; int i, n;
    if (pend) { nk = pend; pend = 0; } else nk = rw();
    for (; nk >= 0x8000 || nk == T_FILE; nk = rw()) if (nk == T_FILE) nfile = rw(); else nline = nk & 0x7FFF;
    if (nk >= T_NUM && nk <= T_FLT) { nv = (unsigned long)rw() << 16; nv |= rw(); }
    else if (nk == T_STR) {                 /* aufeinanderfolgende Zeichenketten verbinden */
        sl = 0;
        for (;;) {
            n = rw(); if (sl + n > 1022) err(M_LONGS);
            for (i = 0; i < n; i += 2) { p = rw(); sb.c[sl+i] = p >> 8; sb.c[sl+i+1] = p; } sl += n;
            while ((pend = rw()) >= 0x8000 || pend == T_FILE) if (pend == T_FILE) nfile = rw(); else nline = pend & 0x7FFF;
            if (pend != T_STR) break;
        }
        sb.c[sl] = sb.c[sl+1] = 0;
    }
}
static void adv(void) { if (la) la = 0; else rd(); tk = nk; tv = nv; pline = lno; lno = nline; file = nfile; }
static unsigned ahead(void) { if (!la) { rd(); la = 1; } return nk; }
static int acc(unsigned t) { if (tk == t) { adv(); return 1; } return 0; }
static void exp(int c) {
    if (tk == c) { adv(); return; } if (pline != lno) lno = pline;
    bprint(file + N_STR); print("("); num(lno); print("): error: '"); putch(c); print("' expected"); if (tk >= 0x4000) { print(" before '"); bprint(tk + N_STR); print("'"); } nl(); closeobj(); quit();
}
static unsigned ident(void) { unsigned n = tk; if (n < 0x4000) err(M_NAME); adv(); return n; }


/* ---- Symbole */
static unsigned decl(unsigned n, int kind, unsigned t) {
    unsigned s, q = n + (kind == Y_TAG ? N_TAG : N_SYM);
    if (level) { lp -= 8; s = lp; if (hp >= lp) err(M_FULL); } else s = alloc(8);
    poke(s, peek(q)); poke(s + 1, n); poke(s + 2, kind); poke(s + 3, t); poke(s + 4, 0); poke(s + 6, scope); poke(s + 7, level << 8); poke(q, s); scope = s; return s;
}
static void leave(unsigned old) { unsigned s; while (scope != old) { s = scope; poke(peek(s + 1) + (YKIND(s) == Y_TAG ? N_TAG : N_SYM), peek(s)); scope = peek(s + 6); } level--; }
static unsigned here(unsigned n) { unsigned s = peek(n + N_SYM); return s && YFL(s) >> 8 == level ? s : 0; }
static int istype(unsigned t) {
    unsigned s; if (t >= 0x4000) { s = peek(t + N_SYM); return s && YKIND(s) == Y_TYPEDEF; }
    switch (t) { case K_VOID: case K_CHAR: case K_SHORT: case K_INT: case K_LONG: case K_FLOAT: case K_DOUBLE: case K_SIGNED: case K_UNSIGNED: case K_STRUCT: case K_UNION: case K_ENUM: case K_CONST: case K_VOLATILE: case K_BOOL: return 1; } return 0;
}
static int isdecl(void) { return istype(tk) || tk == K_STATIC || tk == K_EXTERN || tk == K_TYPEDEF || tk == K_REGISTER || tk == K_AUTO || tk == K_INLINE; }

/* ---- Ausdruecke */
static struct node *mk(int op, struct node *a, struct node *b) { struct node *n = np++; if (n >= nd + MAXN) err(M_COMPLEX); n->op = op; n->a = a; n->b = b; return n; }
static struct node *numk(long v, int k) { struct node *n = mk(E_NUM, 0, 0); n->v = v; n->k = k; return n; }
static struct node *var(int op, unsigned s, unsigned num, unsigned t) { struct node *n = mk(op, 0, 0); n->s = s; n->num = num; n->t = t; return n; }
static struct node *expr(void); static struct node *asg(void); static struct node *unary(void); static struct node *cond(void);
static unsigned spec(int *sto); static unsigned declr(unsigned b, unsigned *n);
static unsigned typename(void) { int st; unsigned n, t = declr(spec(&st), &n); if (n || st) err(M_TYPE); return t; }
static unsigned member(unsigned t, unsigned n) { unsigned m; en = n; if (TK(t) != STRUCT) err(M_NOMEM); for (m = TB(t); m; m = peek(m)) if (peek(m + 1) == n) break; if (!m) err(M_NOMEM); return m; }
static unsigned etype(struct node *e) {     /* Typ einfacher Ausdruecke, fuer sizeof in Konstanten */
    unsigned t; switch (e->op) { case E_VAR: return e->t; case E_ADD: return etype(e->a); case E_DEREF: t = etype(e->a); if (TK(t) == ARR || TK(t) == PTR) return TB(t); break; case E_DOT: return peek(member(etype(e->a), (unsigned)e->b) + 2); case E_NUM: return BT(e->k); case E_CAST: return (unsigned)e->b; } err(M_NOCONST); return 0;
}
static int evk;
static long ev(struct node *e) {            /* Wert eines konstanten Ausdrucks, evk = Typ (INT..ULONG) */
    long a, b; unsigned t; int o = e->op, k;
    switch (o) {
    case E_NUM: if (e->k == FLOAT) break; evk = e->k; return e->v; case E_NEG: a = -ev(e->a); return wrap(a, evk); case E_NOT: a = ~ev(e->a); return wrap(a, evk); case E_LNOT: a = ev(e->a); evk = INT; return !a; case E_PLUS: return ev(e->a);
    case E_CAST: t = (unsigned)e->b; if (!isint(t)) break; a = ev(e->a); k = TK(t); evk = k < INT ? INT : k; return wrap(a, k); case E_COND: return ev(e->c) ? ev(e->a) : ev(e->b); case E_SIZEOF: t = etype(e->a); complete(t); evk = UINT; return TS(t);
    }
    if (o < E_ADD || o > E_LOR) err(M_NOCONST); a = ev(e->a); k = evk; evk = INT; if (o == E_LAND && !a) return 0; if (o == E_LOR && a) return 1; b = ev(e->b);
    if (o == E_SHL || o == E_SHR) evk = k; else { if (evk > k) k = evk; evk = k; a = wrap(a, k); b = wrap(b, k); }
    if (k == ULONG && (a | b) < 0 && (o >= E_LT || o == E_DIV || o == E_MOD || o == E_SHR)) err(M_NOCONST);
    switch (o) {
    case E_ADD: a += b; break; case E_SUB: a -= b; break; case E_MUL: a *= b; break; case E_DIV: case E_MOD: if (!b) err(M_DIV0); a = o == E_DIV ? a / b : a % b; break; case E_AND: a &= b; break; case E_OR: a |= b; break; case E_XOR: a ^= b; break;
    case E_SHL: a <<= (int)b; break; case E_SHR: a >>= (int)b; break;
    default: evk = INT; switch (o) { case E_EQ: return a == b; case E_NE: return a != b; case E_LT: return a < b; case E_GT: return a > b; case E_LE: return a <= b; case E_GE: return a >= b; } return b != 0;
    }
    return wrap(a, evk);
}
static long cons(void) { struct node *m = np; long v = ev(cond()); np = m; return v; }
static struct node *string(void) {
    int i, x, l, n; unsigned t; ow(R_DATA); oname(0, uniq); n = sl / 2 + 1; ow(sl + 1); ow(0); ow(0); ow(n); for (i = 0; i < n; i++) ow(sb.w[i]);
    for (i = 0; i < sl; i++) if (sb.c[i] == '%') { l = 0; while ((x = sb.c[++i]) && ((unsigned)(x - '0') < 10 || x == '-' || x == '+' || x == ' ' || x == '#' || x == '.' || x == '*' || x == 'l' || x == 'h')) if (x == 'l') l = 1; x |= 32; if (x >= 'e' && x <= 'g') poke(C_USE, peek(C_USE) | 1); else if (l) poke(C_USE, peek(C_USE) | 2); }
    t = mkt(ARR, sl + 1, BT(CHAR), sl + 1); adv(); return var(E_VAR, 0, uniq++, t);
}
static struct node *arglist(void) { struct node *e, *l = 0, *f = 0; while (tk != ')') { e = mk(E_ARG, asg(), 0); if (l) l->b = e; else f = e; l = e; if (tk != ')') { exp(','); if (tk == ')') err(M_EOF); } } adv(); return f; }
static struct node *prim(void) {
    struct node *e; unsigned s, n; int f;
    if (tk >= 0x4000) {
        en = n = tk; s = peek(n + N_SYM); if (!s) err(M_UNDECL); adv();
        switch (YKIND(s)) { case Y_CONST: return numk((int)YNUM(s), INT); case Y_TYPEDEF: err(M_TYPE); case Y_LOC: return var(E_VAR, 0x8000 | YNUM(s), 0, YTYPE(s)); } return var(YKIND(s) == Y_FUNC ? E_FN : E_VAR, n, YNUM(s), YTYPE(s));
    }
    if (tk >= T_NUM && tk < T_FLT) { f = tk; n = (long)tv < 0 && f == T_NUM ? INT : !(f & 3) && tv <= 32767 ? INT : !(f & 2) && tv <= 65535 && (f & 5) ? UINT : !(f & 1) && tv <= 0x7FFFFFFF ? LONG : ULONG; e = numk(tv, n); adv(); return e; }
    if (tk == T_FLT) { e = numk(tv, FLOAT); adv(); return e; }
    if (tk == T_STR) return string(); if (tk >= K_SYSCALL && tk < K_LAST) { f = tk; adv(); exp('('); e = mk(E_BUILT, 0, arglist()); e->c = (struct node *)f; return e; }
    if (tk == '(') { adv(); e = expr(); exp(')'); return e; } err(M_EOF); return 0;
}
static struct node *step(int op, struct node *e, int inc) { e = mk(op, e, numk(1, INT)); e->c = (struct node *)(inc == T_INC ? E_ADD : E_SUB); return e; }
static struct node *postfix(struct node *e) {
    int ar; for (;;) switch (tk) {
    case '[': adv(); e = mk(E_DEREF, mk(E_ADD, e, expr()), 0); exp(']'); break;
    case '.': case T_ARROW: ar = tk == T_ARROW; adv(); if (ar) e = mk(E_DEREF, e, 0); e = mk(E_DOT, e, (struct node *)ident()); break;
    case T_INC: case T_DEC: ar = tk; adv(); e = step(E_POSTOP, e, ar); break;
    case '(': adv(); e = mk(E_CALL, e, 0); e->b = arglist(); break;
    default: return e;
    }
}
static struct node *unary(void) {
    static const char un[] = { '+', E_PLUS, '-', E_NEG, '~', E_NOT, '!', E_LNOT, '&', E_ADDR, '*', E_DEREF, 0 }; const char *p; unsigned t; int o = tk;
    for (p = un; *p; p += 2) if (*p == o) { adv(); return mk(p[1], unary(), 0); }
    if (o == T_INC || o == T_DEC) { adv(); return step(E_ASSOP, unary(), o); }
    if (o == '(' && istype(ahead())) { adv(); t = typename(); exp(')'); return mk(E_CAST, unary(), (struct node *)t); }
    if (o == K_SIZEOF) { adv(); if (tk == '(' && istype(ahead())) { adv(); t = typename(); exp(')'); complete(t); return numk(TS(t), UINT); } return mk(E_SIZEOF, unary(), 0); }
    return postfix(prim());
}
static int prec(int t) {                    /* Vorrang << 8 | Operator */
    switch (t) { case '*': return 0xA00 | E_MUL; case '/': return 0xA00 | E_DIV; case '%': return 0xA00 | E_MOD; case '+': return 0x900 | E_ADD; case '-': return 0x900 | E_SUB; case T_SHL: return 0x800 | E_SHL; case T_SHR: return 0x800 | E_SHR;
    case '<': return 0x700 | E_LT; case '>': return 0x700 | E_GT; case T_LE: return 0x700 | E_LE; case T_GE: return 0x700 | E_GE; case T_EQ: return 0x600 | E_EQ; case T_NE: return 0x600 | E_NE; case '&': return 0x500 | E_AND; case '^': return 0x400 | E_XOR; case '|': return 0x300 | E_OR; case T_LAND: return 0x200 | E_LAND; case T_LOR: return 0x100 | E_LOR; } return 0;
}
static struct node *bine(int p) {
    struct node *a = unary(); int q;
    while (tk < 0x90 && tk != ')' && tk != ';' && tk != ',' && (q = prec(tk)) > p) { adv(); a = mk(q & 0xFF, a, bine(q | 0xFF)); }
    return a;
}
static struct node *cond(void) { struct node *c = bine(0), *a; if (tk != '?') return c; adv(); a = expr(); exp(':'); a = mk(E_COND, a, cond()); a->c = c; return a; }
static struct node *asg(void) {
    struct node *l = cond(); int o = tk;
    if (o == '=') { adv(); return mk(E_ASSIGN, l, asg()); }
    if (o >= T_ASS && o < T_ASS + 10) { adv(); l = mk(E_ASSOP, l, asg()); l->c = (struct node *)(o - T_ASS + E_ADD); } return l;
}
static struct node *expr(void) { struct node *e = asg(); while (tk == ',') { adv(); e = mk(E_COMMA, e, asg()); } return e; }

/* ---- Ausgabe */
static void wt(struct node *n) {
    int o; for (;;) {
        if (!n) { ww(E_NONE); return; } o = n->op;
        switch (o) {
        case E_NUM: ww(o << 4 | n->k); if (wide(n->k)) ww(n->v >> 16); ww(n->v); return;
        case E_VAR: case E_FN: ww(o << 4); ww(n->s); ww(n->num); ww(n->t); return;
        case E_CAST: case E_DOT: ww(o << 4); ww((unsigned)n->b); n = n->a; continue;
        case E_COND: ww(o << 4); wt(n->c); break;
        case E_ASSOP: case E_POSTOP: ww(o << 4); ww((unsigned)n->c); break;
        case E_BUILT: ww(o << 4); ww((unsigned)n->c); n = n->b; continue;
        default: ww(o << 4); if (o < E_ADD) { n = n->a; continue; }
        }
        wt(n->a); n = n->b;
    }
}
static void mark(void) { if (file != lfile) { ww(S_FILE); ww(lfile = file); } if (lno != lline) ww(0x8000 | (lline = lno)); }
static int newlab(void) { return nlab++; }
static void slabel(int l) { ww(S_LABEL); ww(l); dead = 0; }
static void sjump(int l) { if (!dead) { ww(S_JUMP); ww(l); } dead = 1; }
static void sexpr(struct node *e) { if (!dead) { mark(); ww(S_EXPR); wt(e); } }
static void sif(struct node *e, int l, int sense) { if (dead) return; if (e->op == E_NUM) { if ((e->v != 0) == sense) sjump(l); return; } mark(); ww(sense ? S_TRUE : S_FALSE); ww(l); wt(e); }
static void sret(struct node *e) { if (!dead) { mark(); ww(e ? S_RETV : S_RET); if (e) wt(e); } dead = 1; }

/* ---- Vorbelegung: Folge von Elementen mit Abstand und Typ */
static unsigned init(unsigned t, int off, int top) {
    unsigned b = TB(t), n, m; int k = TK(t), len = TL(t), br, i, mx; struct node *l;
    if (k == ARR) {
        if (isbyte(b) && (tk == T_STR || tk == '{' && ahead() == T_STR)) {
            br = acc('{'); if (!len) len = sl + 1; if (sl > len) err(M_LONGS); ww(S_CHARS); ww(off); ww(sl); for (i = 0; i < sl + 1 >> 1; i++) ww(sb.w[i]);
            adv(); if (br) { acc(','); exp('}'); } goto arrt;
        }
        br = acc('{'); if (!br && top) exp('{'); i = mx = 0;
        while (tk != '}') {
            if (br && acc('[')) { i = cons(); exp(']'); exp('='); } if (len && i >= len) { if (br) err(M_MANY); break; }
            init(b, off + i * TS(b), 0); if (++i > mx) mx = i; if (!br && i >= len) break; if (!acc(',')) break;
        }
        if (br) exp('}'); if (!len) len = mx;
    arrt: return TL(t) ? t : mkt(ARR, len * TS(b), b, len);
    }
    if (k == STRUCT) {
        complete(t); br = acc('{'); if (!br && top) exp('{'); m = b;
        while (tk != '}') {
            if (br && acc('.')) { en = n = ident(); for (m = b; m; m = peek(m)) if (peek(m + 1) == n) break; if (!m) err(M_NOMEM); exp('='); } if (!m) { if (br) err(M_MANY); break; }
            init(peek(m + 2), off + peek(m + 3), 0); m = peek(m); if (!br && !m) break; if (!acc(',')) break;
        }
        if (br) exp('}'); return t;
    }
    br = acc('{'); l = np; mark(); ww(S_ELEM); ww(off); ww(top && isbyte(t) ? BT(INT) : t); wt(asg()); np = l; if (br) { acc(','); exp('}'); } return t;
}
static unsigned inits(unsigned s, unsigned num, unsigned t, unsigned dyn) { mark(); ww(S_DATA); ww(s); ww(num); ww(dyn); t = init(t, 0, 1); complete(t); ww(S_EDATA); ww(t); return t; }
static void bss(unsigned s, unsigned num, unsigned t) { ow(R_BSS); oname(s, num); ow(TS(t)); ow(!isagg(t)); }

/* ---- Deklarationen */
static unsigned structspec(int uni) {
    unsigned n = 0, t, s, b, u, m, *z; int off = 0, max = 0, st; unsigned tail = 0;
    if (tk >= 0x4000) { n = tk; adv(); } s = n ? peek(n + N_TAG) : 0; if (s && YFL(s) >> 8 != level && (tk == '{' || tk == ';')) s = 0;
    if (s) t = YTYPE(s); else { t = mkt(STRUCT, 0, 0, 0); if (n) decl(n, Y_TAG, t); }
    if (!acc('{')) return t; en = n; if (TL(t)) err(M_TWICE);
    while (!acc('}')) {
        b = spec(&st); if (st) err(M_STOR);
        if (tk == ';' && TK(b) == STRUCT) {
            if (!uni) off += off & 1; for (m = TB(b); m; m = peek(m)) { u = alloc(4); poke(u, 0); poke(u + 1, peek(m + 1)); poke(u + 2, peek(m + 2)); poke(u + 3, peek(m + 3) + off); poke(tail ? tail : t + 2, u); tail = u; }
            if (!uni) off += TS(b); else if (TS(b) > max) max = TS(b); adv(); continue;
        }
        do {
            u = declr(b, &n); if (tk == ':') err(M_BITF); if (!n) err(M_NAME); complete(u); en = n; for (m = TB(t); m; m = peek(m)) if (peek(m + 1) == n) err(M_TWICE);
            for (m = u; TK(m) == ARR; m = TB(m)) ; if (!uni && !isbyte(m)) off += off & 1;
            m = alloc(4); poke(m, 0); poke(m + 1, n); poke(m + 2, u); poke(m + 3, off); poke(tail ? tail : t + 2, m); tail = m; if (!uni) off += TS(u); else if (TS(u) > max) max = TS(u);
        } while (acc(',')); exp(';');
    }
    if (uni) off = max; if (!off) err(M_INCOMP); poke(t + 1, off + (off & 1)); poke(t + 3, 1); return t;
}
static void enumspec(void) {
    int v = 0; unsigned n; if (tk >= 0x4000) adv(); if (!acc('{')) return;
    while (!acc('}')) { en = n = ident(); if (acc('=')) v = cons(); if (here(n)) err(M_TWICE); n = decl(n, Y_CONST, BT(INT)); poke(n + 4, v++); if (!acc(',') && tk != '}') exp('}'); }
}
static unsigned spec(int *sto) {
    int lng = 0, sg = 0, un = 0, any = 0, bas = 0; unsigned r = 0, s; *sto = 0;
    for (;; adv()) {
        switch (tk) {
        case K_CONST: case K_VOLATILE: case K_REGISTER: case K_AUTO: case K_INLINE: continue;
        case K_STATIC: case K_EXTERN: case K_TYPEDEF: if (*sto) err(M_STOR); *sto = tk; continue;
        case K_LONG: lng++; any = 1; continue; case K_SHORT: any = 1; continue; case K_SIGNED: sg = any = 1; continue; case K_UNSIGNED: un = any = 1; continue;
        case K_VOID: case K_CHAR: case K_INT: case K_FLOAT: case K_DOUBLE: case K_BOOL: if (bas || r) exp(';'); bas = tk; any = 1; continue;
        case K_STRUCT: case K_UNION: s = tk; adv(); r = structspec(s == K_UNION); any = 1; break;
        case K_ENUM: adv(); enumspec(); r = BT(INT); any = 1; break;
        default: if (any || tk < 0x4000) goto out; s = peek(tk + N_SYM); if (!s || YKIND(s) != Y_TYPEDEF) goto out; r = YTYPE(s); any = 1; continue;
        }
        while (tk == K_CONST || tk == K_VOLATILE) adv(); if (tk == K_STATIC || tk == K_EXTERN) err(M_STOR); return r;
    }
out: if (!any) { en = tk >= 0x4000 ? tk : 0; err(M_TYPE); } if (lng > 1) err(M_LL); if (r) return r;
    switch (bas) { case K_VOID: return BT(VOID); case K_FLOAT: case K_DOUBLE: return BT(FLOAT); case K_CHAR: return BT(sg ? SCHAR : CHAR); case K_BOOL: return BT(UINT); }
    return BT(lng ? un ? ULONG : LONG : un ? UINT : INT);
}
static unsigned suffix(unsigned b) {
    unsigned n, t, p, last; int st; long v;
    if (acc('[')) { v = 0; if (tk != ']') { v = cons(); if (v <= 0) err(M_ASIZE); } exp(']'); t = suffix(b); complete(t); if (v * TS(t) > 32000) err(M_BIG); return mkt(ARR, (int)v * TS(t), t, (int)v); }
    if (acc('(')) {
        b = mkt(FUNC, 0, b, 0);
        if (acc(')')) poke(b + 1, 2);
        else if (tk == K_VOID && ahead() == ')') { adv(); adv(); }
        else {
            last = b + 3;
            for (;;) {
                if (acc(T_ELL)) { poke(b + 1, 1); break; } t = declr(spec(&st), &n); st = TK(t); if (st == ARR) t = ptr(TB(t)); else if (st == FUNC) t = ptr(t); else if (st == STRUCT) err(M_STRPAR); else if (st == VOID) err(M_VOIDVAR);
                p = alloc(3); poke(p, 0); poke(p + 1, t); poke(p + 2, n); poke(last, p); last = p; if (!acc(',')) break;
            }
            exp(')');
        }
        poke(b + 2, suffix(TB(b))); st = TK(TB(b)); if (st >= ARR) err(M_STRPAR); return b;
    }
    return b;
}
static unsigned declr(unsigned b, unsigned *n) {
    unsigned h, t; int i;
    while (acc('*')) { b = ptr(b); while (tk == K_CONST || tk == K_VOLATILE) adv(); } *n = 0;
    if (tk == '(' && !istype(ahead()) && ahead() != ')') {      /* erst innen lesen, der Platzhalter h bekommt danach den Typ von aussen */
        adv(); h = mkt(PTR, 2, 0, 0); t = declr(h, n); exp(')'); b = suffix(b); if (t == h) return b; for (i = 0; i < 4; i++) poke(h + i, peek(b + i)); return t;
    }
    if (tk >= 0x4000) { *n = tk; adv(); } return suffix(b);
}
static void function(unsigned s, unsigned t); static void stmt(void);
static void declare(void) {
    int st, k, first = 1; unsigned b = spec(&st), t, n, s, num; struct node *m;
    if (acc(';')) return;
    do {
        t = declr(b, &n); en = n; if (!n) err(M_NAME); k = TK(t); s = here(n);
        if (st == K_TYPEDEF) { if (s) { if (YKIND(s) != Y_TYPEDEF || !same(YTYPE(s), t)) err(M_TWICE); } else decl(n, Y_TYPEDEF, t); continue; }
        if (k == FUNC || st == K_EXTERN || !level) {            /* globaler Name */
            if (level) s = peek(n + N_SYM);
            if (s) { if (YKIND(s) != (k == FUNC ? Y_FUNC : Y_GLOB) || !same(YTYPE(s), t)) err(M_CONFL); if (TK(YTYPE(s)) == ARR && !TL(YTYPE(s)) || k == FUNC && !(TS(t) & 2)) poke(s + 3, t); }
            else { s = decl(n, k == FUNC ? Y_FUNC : Y_GLOB, t); poke(s + 4, st == K_STATIC); poke(s + 7, YFL(s) | Y_EXT); }
            if (k == FUNC) { if (tk == '{' && first && !level) { if (YFL(s) & Y_DEF) err(M_TWICE); poke(s + 7, YFL(s) | Y_DEF); function(s, t); return; } continue; }
            if (st != K_EXTERN || tk == '=') { poke(s + 7, YFL(s) & ~Y_EXT); if (acc('=')) { if (YFL(s) & Y_DEF) err(M_TWICE); m = np; t = inits(n, YNUM(s), t, 0); np = m; poke(s + 3, t); poke(s + 7, YFL(s) | Y_DEF); } }
            continue;
        }
        if (s) err(M_TWICE); m = np;
        if (st == K_STATIC) { s = decl(n, Y_GLOB, t); poke(s + 4, num = uniq++); if (acc('=')) poke(s + 3, inits(n, num, t, 0)); else { complete(t); bss(n, num, t); } np = m; continue; }
        if (nloc == MAXL) err(M_LOCALS); s = decl(n, Y_LOC, t); poke(s + 4, k = nloc++);
        if (acc('=')) {
            if (!isagg(t) || TK(t) == STRUCT && tk != '{') sexpr(mk(E_ASSIGN, var(E_VAR, 0x8000 | k, 0, t), asg())); else poke(s + 3, t = inits(0, uniq++, t, 0x8000 | k)); np = m;
        }
        complete(t); linfo[k] = isagg(t) ? V_AGG | TS(t) + 1 >> 1 : isbyte(t) ? 0 : TS(t) >> 1; first = 0;
    } while (acc(',')); exp(';');
}

/* ---- Anweisungen */
static void block(void) { while (!acc('}')) { if (!tk) err(M_EOF); if (isdecl()) declare(); else stmt(); } }
static int glabel(unsigned n, int def) { int i; en = n; for (i = 0; i < ng; i++) if (gn[i] == n) break; if (i == ng) { if (++ng > MAXG) err(M_LOCALS); gn[i] = n; gl[i] = newlab(); gd[i] = 0; } if (def && gd[i]++) err(M_TWICE); return gl[i]; }
static struct node *paren(void) { struct node *e; exp('('); e = expr(); exp(')'); return e; }
static void body(int b, int c) { int x = brkl, y = conl; brkl = b; conl = c; stmt(); brkl = x; conl = y; }
static void stmt(void) {
    struct node *m = np, *e, *i; unsigned old; int a, b, c, d; long v;
    if (tk >= 0x4000 && ahead() == ':') { a = glabel(tk, 1); adv(); adv(); slabel(a); if (tk != '}') stmt(); return; }
    switch (tk) {
    case '{': adv(); old = scope; level++; block(); leave(old); return;
    case ';': adv(); return;
    case K_IF:
        adv(); e = paren(); if (tk == ';') warn(W_EMPTY); a = tk == K_BREAK ? brkl : tk == K_CONTINUE ? conl : 0;
        if (a) { adv(); exp(';'); sif(e, a, 1); np = m; if (acc(K_ELSE)) stmt(); return; }
        if (tk == K_GOTO) { adv(); a = glabel(ident(), 0); exp(';'); sif(e, a, 1); np = m; if (acc(K_ELSE)) stmt(); return; }
        d = dead; a = newlab(); sif(e, a, 0); np = m; stmt(); if (acc(K_ELSE)) { b = newlab(); sjump(b); c = dead; dead = d; if (!d) slabel(a); stmt(); if (!d) slabel(b); } else if (!d) slabel(a); return;
    case K_WHILE:
        adv(); e = paren(); a = newlab(); b = newlab(); c = newlab(); if (dead) { body(b, c); return; } if (e->op != E_NUM) sjump(c); else if (!e->v) sjump(b);
        slabel(a); body(b, c); slabel(c); sif(e, a, 1); slabel(b); np = m; return;
    case K_DO: adv(); a = newlab(); b = newlab(); c = newlab(); slabel(a); body(b, c); slabel(c); exp(K_WHILE); e = paren(); exp(';'); sif(e, a, 1); slabel(b); np = m; return;
    case K_FOR:
        adv(); exp('('); old = scope; level++; if (isdecl()) declare(); else { if (tk != ';') sexpr(expr()); exp(';'); np = m; } e = i = 0;
        if (tk != ';') e = expr(); exp(';'); if (tk != ')') i = expr(); exp(')'); a = newlab(); b = newlab(); c = newlab(); d = newlab();
        if (dead) { body(b, c); leave(old); return; } if (e) sjump(d); slabel(a); body(b, c); slabel(c); if (i) sexpr(i); if (e) { slabel(d); sif(e, a, 1); } else sjump(a); slabel(b); np = m; leave(old); return;
    case K_SWITCH: {
        int ob = cs0, od = defl; adv(); mark(); e = paren(); a = newlab(); b = newlab(); cs0 = nc; defl = 0; d = dead;
        if (!d) { ww(S_SWITCH); ww(a); wt(e); } np = m; dead = 1; insw++; body(b, conl); insw--; if (d) dead = 1; else { sjump(b); slabel(a); ww(S_CASES); ww(nc - cs0); for (c = cs0; c < nc; c++) { ww(cs[c].v >> 16); ww(cs[c].v); ww(cs[c].l); } ww(defl ? defl : b); slabel(b); }
        nc = cs0; cs0 = ob; defl = od; return; }
    case K_CASE: case K_DEFAULT:
        if (!insw) err(M_CASE); a = newlab(); if (acc(K_DEFAULT)) { if (defl) err(M_CASE); defl = a; }
        else { adv(); v = cons(); for (b = cs0; b < nc; b++) if (cs[b].v == v) err(M_CASE); if (nc == MAXC) err(M_COMPLEX); cs[nc].v = v; cs[nc++].l = a; } exp(':'); slabel(a); if (tk != '}') stmt(); return;
    case K_BREAK: adv(); exp(';'); if (!brkl) err(M_BRK); sjump(brkl); return;
    case K_CONTINUE: adv(); exp(';'); if (!conl) err(M_BRK); sjump(conl); return;
    case K_GOTO: adv(); a = glabel(ident(), 0); exp(';'); sjump(a); return;
    case K_RETURN:
        adv(); if (tk == ';') sret(0); else sret(expr()); exp(';'); np = m; return;
    }
    e = expr(); if (e->op == E_EQ) warn(W_EQ); exp(';'); sexpr(e); np = m;
}
static void function(unsigned s, unsigned t) {
    unsigned p, y, old = scope; int i, n = 0;
    nloc = nc = cs0 = insw = brkl = conl = ng = dead = 0; nlab = 1; level = 1;
    for (p = TL(t); p; p = peek(p)) { en = peek(p + 2); if (!en) err(M_NAME); if (here(en)) err(M_TWICE); y = decl(en, Y_LOC, peek(p + 1)); poke(y + 4, nloc); linfo[nloc++] = isbyte(YTYPE(y)) ? 0 : TS(YTYPE(y)) >> 1; n++; }
    if (TS(t) & 1) { y = decl(peek(PRE + N_VA), Y_LOC, ptr(BT(CHAR))); poke(y + 4, nloc); linfo[nloc++] = 1; n++; }
    mark(); ww(S_FUNC); ww(peek(s + 1)); ww(YNUM(s)); ww(n); ww(TB(t)); level = 2; adv(); block(); for (i = 0; i < ng; i++) if (!gd[i]) { en = gn[i]; err(M_LABEL); }
    if (!dead) ww(S_RET); ww(S_END); ww(nlab); ww(nloc); for (i = 0; i < nloc; i++) ww(linfo[i]); level = 1; leave(old); level = 0; lp = BTOP + 1;
}
int main(void) {
    int i; unsigned s;
    bank(0); hp = peek(C_TOP); lp = BTOP + 1; poke(C_USE, 0);
    for (i = 0; i <= PTR; i++) { s = BT(i); poke(s, i); poke(s + 1, i <= SCHAR ? 1 : i < LONG || i == PTR ? 2 : 4); poke(s + 2, 0); poke(s + 3, 0); poke(s + 4, 0); } poke(BT(PTR) + 2, BT(CHAR));
    openobj(1); ropen("CC1.TMP"); wopen("CC2.TMP", 1); ow(R_UNIT); adv();
    while (tk) { if (acc(';')) continue; np = nd; declare(); }
    for (s = scope; s; s = peek(s + 6)) if (YKIND(s) == Y_GLOB && !(YFL(s) & (Y_DEF | Y_EXT))) { en = peek(s + 1); complete(YTYPE(s)); bss(en, YNUM(s), YTYPE(s)); }
    if (peek(C_USE) & 1) { ow(R_USE); oname(peek(PRE + N_FFMT), 0); ow(R_USE); oname(peek(PRE + N_SFLT), 0); } if (peek(C_USE) & 2) { ow(R_USE); oname(peek(PRE + N_LFMT), 0); }
    ww(S_EOF); closeobj(); poke(C_TOP, hp); rclose(); wclose(); tmp('1'); chain('3'); return 0;
}
