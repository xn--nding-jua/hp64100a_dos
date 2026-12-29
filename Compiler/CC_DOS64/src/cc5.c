/* CC5.PRG: Binder. Durchgang 1 liest alle Namen (Bibliothek: nur was gebraucht wird), dann werden erreichbare Teile bestimmt,
   Rahmen nach dem Aufrufgraphen ueberlagert und die Base Page verteilt. Durchgang 2 setzt Funktion fuer Funktion um.
   Bank 0: 4000 Hashtabelle, Symbole (aufwaerts), dahinter Arbeitsbereich.  Bank 1: 4000 Abbild des Programms ab 8010 */
#include "cc.h"
#define ORG     0x8010
#define TOP     0xB800
#define IMG     (0x4000 - ORG)          /* Programmadresse -> Bank 1 */
#define RSTK    160                     /* Woerter fuer Ruecksprungadressen */
#define BPW     (0xFFF0 - BPFREE)
/* Symbol */
#define NX(s)   (s)
#define FL(s)   ((s) + 1)
#define VAL(s)  ((s) + 2)
#define UNIT(s) ((s) + 3)
#define CNT(s)  ((s) + 4)
#define INFO(s) ((s) + 5)
#define SIZE(s) ((s) + 6)               /* Woerter */
#define NAME(s) ((s) + 7)
enum { FFUNC = 1, FDATA = 2, FBSS = 4, DEF = 8, REACH = 0x10, TAKEN = 0x20, SCALAR = 0x40, WEAK = 0x80, USED = 0x100, REC = 0x200, PLACED = 0x400, INBSS = 0x800, INBP = 0x1000, REFD = 0x2000, SCAN = 0x4000,
       DUP = 0x8000 };                  /* Name der Bibliothek, den das Programm auch selbst definiert: die Bibliothek behaelt ihren eigenen */
/* Zusatz einer Funktion; bei Daten nur Anzahl und Bezuege */
enum { NPW, SLOTS, AGG, STKW, FFL, ARGM, BASES, BASEA, IX, LOW, COMP, FTOP, ATOP, NREF };
#define F(s, i) (peek(INFO(s)) + (i))
static unsigned hp, pc, end, unit, nb[36]; static int more, inlib, u0;
static unsigned tak[100]; static int ntak;                          /* Funktionen, deren Adresse gebraucht wird */
static int limit, spill, aggb, armax = 2;

static void stop(const char *s, unsigned n) { print("CC: "); if (n) { bprint(NAME(n)); print(": "); } print(s); nl(); quit(); }
static void need(unsigned n) { if (hp + n >= BTOP) stop("program too complex, too many names", 0); }
static void rname(void) { int i = 0; do nb[i] = rw(); while (nb[i] & 0xFF && nb[i++] >> 8); }
static unsigned find(int create) {          /* Symbol zum Namen in nb */
    unsigned h = 0, s, p, u = nb[0] >> 8 == '.' ? unit : 0; int i = 0, n, f, dup = 0;
    do h = h * 3 + nb[i]; while (nb[i] & 0xFF && nb[i] >> 8 && ++i); n = i + 1; h = HASH + ((h ^ h >> 7) & 127);
    for (s = peek(h); s; s = peek(s)) if (peek(NAME(s)) == nb[0] && (!u || peek(UNIT(s)) == u)) { p = NAME(s); for (i = 1; i < n && peek(p + i) == nb[i]; i++) ; if (i < n) continue; f = peek(FL(s));
        if (inlib) { if (!u && f & DEF && peek(UNIT(s)) && peek(UNIT(s)) <= u0 && !(nb[0] == ('m' << 8 | 'a') && nb[1] == ('i' << 8 | 'n') && !nb[2])) { dup = 1; continue; } } else if (f & DUP) continue; return s; }
    if (!create) return 0; need(n + 8); s = hp; hp += 7 + n; poke(s, peek(h)); poke(h, s); for (i = 1; i < 7; i++) poke(s + i, 0); poke(UNIT(s), u); if (dup) poke(FL(s), DUP); for (i = 0; i < n; i++) poke(NAME(s) + i, nb[i]); return s;
}
static unsigned byname(const char *n) { int i = 0; do { nb[i] = n[0] << 8; if (!n[0]) break; nb[i++] |= n[1]; n += 2; } while (n[-1]); return find(1); }
static void set(unsigned s, unsigned f) { poke(FL(s), peek(FL(s)) | f); }
static int unused(unsigned s) { return (peek(FL(s)) & (WEAK | USED)) == WEAK; }

/* ---- Durchgang 1 */
static void refer(unsigned s) { if (!(peek(FL(s)) & REFD)) { set(s, REFD); if (!(peek(FL(s)) & DEF) && !unused(s)) more = 1; } }
static unsigned define(int kind) {          /* Symbol, wenn dieser Datensatz gebraucht wird, sonst 0 */
    unsigned s, f; rname(); s = find(!inlib); if (!s) return 0; f = peek(FL(s));
    if (inlib && (!(f & REFD) || f & DEF || unused(s))) return 0;
    if (f & DEF) { if (kind == FBSS) return 0; if (!(f & FBSS) || kind != FDATA) stop("defined twice", s); poke(FL(s), f &= ~FBSS); }
    set(s, DEF | kind); poke(UNIT(s), unit); return s;
}
static void refs(unsigned s, unsigned n, int data) {
    unsigned t, c, p; if (s) { need(n + 1); p = hp; hp += n + 1; poke(p++, n); }
    while (n--) { if (data) { rskip(1); c = rw() == L_FPTR ? 0x4000 : 0; rskip(1); } else c = rw(); rname(); if (!s) continue; t = find(1); refer(t); poke(CNT(t), peek(CNT(t)) + (c & 0x3FFF)); poke(p++, t - 0x4000 | c & 0xC000); }
}
static void load(void) {
    unsigned s, n; int i;
    while (!rend()) switch (rw()) {
    case R_UNIT: unit++; break;
    case R_USE: rname(); s = find(1); set(s, USED); refer(s); break;
    case R_BSS: s = define(FBSS); n = rw(); i = rw(); if (s) { poke(SIZE(s), n + 1 >> 1); if (i) set(s, SCALAR); } break;
    case R_DATA: s = define(FDATA); n = rw(); i = rw(); if (s) { poke(SIZE(s), n + 1 >> 1); if (i) set(s, SCALAR); else poke(FL(s), peek(FL(s)) & ~SCALAR); poke(INFO(s), hp); } refs(s, rw(), 1); rskip(rw()); break;
    case R_FUNC:
        s = define(FFUNC); if (s) { need(NREF); poke(INFO(s), hp); for (i = 0; i < NREF; i++) poke(hp + i, 0); }
        poke(s ? hp : BTOP, n = rw()); if (s) { poke(hp + SLOTS, rw()); poke(hp + AGG, rw()); poke(hp + STKW, rw()); poke(hp + FFL, rw()); poke(hp + ARGM, n = rw()); if (n > armax) armax = n; hp += NREF; } else rskip(5);
        rskip(1); refs(s, rw(), 0); rskip(rw() * 2); rskip(rw() * 2); break;
    default: fatal("object file damaged");
    }
}
/* ---- Dateien: Argumente, dann die Bibliothek */
static int slib(const char *n) { int l = slen(n); return l > 4 && n[l-1] == 'B' && n[l-4] == '.'; }
static char lib[] = "C:\\CC\\LIB\\C.LIB";
static void onefile(const char *n, void (*f)(void)) { ropen(n); f(); rclose(); }
static void objects(void (*f)(void), int libs) {
    char n[80]; int i = 0; while (arg(i++, n)) if (n[0] != '-' && !extis(n, 'G') && n[slen(n)-1] != 'G' && slib(n) == libs) { if (!libs) ext(n, "O"); onefile(n, f); }
    if (libs) onefile(lib, f);
}
/* ---- was wird gebraucht */
#define ALL(s)  for (h = HASH; h < HASH + 128; h++) for (s = peek(h); s; s = peek(s))
static void reach(void) {
    unsigned h, s, t, p, r; int n, ch, bad = 0, f;
    do { ch = 0; ALL(s) { f = peek(FL(s)); if ((f & (REACH | SCAN)) != REACH) continue; set(s, SCAN); ch = 1; p = peek(INFO(s)); if (!p) continue; if (f & FFUNC) p += NREF;
        for (n = peek(p++); n; n--) { r = peek(p++); t = (r & 0x3FFF) + 0x4000; f = peek(FL(t)); if (unused(t)) continue;
            if (!(f & REACH)) { set(t, REACH); if (!(f & DEF)) { print("CC: undefined: "); bprint(NAME(t)); print(", used in "); bprint(NAME(s)); nl(); bad = 1; } }
            if (r & 0x4000 && !(f & TAKEN) && f & FFUNC) { set(t, TAKEN); if (ntak == 100) stop("too many function pointers", 0); tak[ntak++] = t; } } }
    } while (ch); if (bad) quit();
}
/* ---- Aufrufgraph (Tarjan): Gruppen sich gegenseitig rufender Funktionen, Gerufene zuerst */
static unsigned ord, stk; static int nf, ns, cn, ncomp;
static unsigned callee(unsigned v, int i) {     /* i-ter Bezug: gerufene Funktion, 0 = keine, 1 = Ende */
    unsigned p = F(v, NREF), r, t; int n = peek(p); if (i < n) { r = peek(p + 1 + i); t = (r & 0x3FFF) + 0x4000; return r & 0x8000 && (peek(FL(t)) & (FFUNC | REACH)) == (FFUNC | REACH) ? t : 0; }
    return peek(F(v, FFL)) & F_ICALL && i - n < ntak ? tak[i - n] : 1;
}
static void lower(unsigned v, unsigned x) { v = F(v, LOW); if (x < peek(v)) poke(v, x); }
static void scc(unsigned v) {
    int i, n; unsigned w, self = 0; poke(F(v, IX), ++cn); poke(F(v, LOW), cn); poke(stk + ns++, v);
    for (i = 0; (w = callee(v, i)) != 1; i++) if (w) { if (w == v) self = 1; if (!peek(F(w, IX))) { scc(w); lower(v, peek(F(w, LOW))); } else if (!peek(F(w, COMP))) lower(v, peek(F(w, IX))); }
    if (peek(F(v, LOW)) != peek(F(v, IX))) return;
    ncomp++; n = nf; do { w = peek(stk + --ns); poke(F(w, COMP), ncomp); poke(ord + nf++, w); } while (w != v);
    if (nf - n > 1 || self) for (; n < nf; n++) { w = peek(ord + n); set(w, REC); if (peek(F(w, FFL)) & F_MEM) stop("recursive across files, compile with /R", w); }
}
static void sccs(void) { unsigned h, s; ALL(s) if ((peek(FL(s)) & (FFUNC | REACH)) == (FFUNC | REACH) && !peek(F(s, IX))) scc(s); }
static int tot, atot;
static void frames(void) {                  /* Plaetze verteilen: jede Funktion liegt ueber allen, die sie ruft */
    int i, j, k, m, b, a, z, c, n; unsigned s, w; tot = atot = 0;
    for (i = 0; i < nf; i = j) {
        c = peek(F(peek(ord + i), COMP)); a = b = z = 0;
        for (j = i; j < nf && (s = peek(ord + j), peek(F(s, COMP)) == c); j++) { z += peek(F(s, SLOTS)); for (k = 0; (w = callee(s, k)) != 1; k++) if (w && peek(F(w, COMP)) != c) { if ((n = peek(F(w, FTOP))) > b) b = n; if ((n = peek(F(w, ATOP))) > a) a = n; } }
        if (b < limit && b + z > limit) b = limit;
        for (m = i; m < j; m++) { s = peek(ord + m); poke(F(s, BASES), b); b += peek(F(s, SLOTS)); poke(F(s, BASEA), a); a += peek(F(s, AGG)); }
        for (m = i; m < j; m++) { s = peek(ord + m); poke(F(s, FTOP), b); poke(F(s, ATOP), a); } if (b > tot) tot = b; if (a > atot) atot = a;
    }
}
/* ---- einzelne globale Variable nach Haeufigkeit in die Base Page, der Rest hinter das Programm */
static int bss, bpd, bpn;
static void globals(void) {
    static int hist[64]; unsigned h, s, z, at; int c, t, room = BPW - limit, n, f;
    ALL(s) { f = peek(FL(s)); if (f & REACH && f & SCALAR) { c = peek(CNT(s)); hist[c > 63 ? 63 : c] += peek(SIZE(s)); } }
    n = room; for (t = 63; t >= 0 && hist[t] <= n; t--) n -= hist[t];
    ALL(s) { f = peek(FL(s)); if (!(f & REACH) || !(f & SCALAR)) continue; c = peek(CNT(s)); z = peek(SIZE(s)); if (c > 63) c = 63; if (c < t) continue; if (c == t) { if (z > n) continue; n -= z; } set(s, INBP | PLACED); }
    at = bpd = BPFREE + limit; for (c = FDATA; c; c = c == FDATA ? FBSS : 0) { ALL(s) if (peek(FL(s)) & INBP && peek(FL(s)) & c) { poke(VAL(s), at); at += peek(SIZE(s)); } if (c == FDATA) bpn = at - bpd; }
    ALL(s) if ((peek(FL(s)) & (REACH | FBSS | INBP)) == (REACH | FBSS)) { set(s, INBSS); poke(VAL(s), bss); bss += peek(SIZE(s)); if (bss < 0 || bss > TOP - ORG) stop("program too large, variables need too much memory", 0); }
}

/* ---- Durchgang 2: Umsetzen. Schluessel eines Literals: k1 = Symbol - 4000 | Art << 14 (0 Wort-, 1 Byteadresse, 2 Funktionszeiger) oder K_..., k2 = Wert */
#define K_ABS   0xC000
#define K_BSSW  0xC001                  /* relativ zum Programmende */
#define K_BSSB  0xC002
#define K_LAB   0xC003
struct ce { unsigned k1, k2, at; int idx; };
static struct ce cache[64], save[64];
#define MAXP 260
static unsigned p1[MAXP], p2[MAXP], pu[MAXP], pfirst; static int np, emit;
static unsigned lab, lits, ref, items; static int nlab, nit;
static unsigned cur, base, baseA; static int changed;

static void W(unsigned w) { if (emit) { if (pc >= TOP - 16) stop("program too large", 0); put1(IMG + pc, w); } pc++; }
static int stub(unsigned s) { return (peek(FL(s)) & (TAKEN | REC)) == TAKEN ? peek(F(s, NPW)) * 2 : 0; }
static unsigned value(unsigned at, unsigned k1, unsigned v) {       /* Wert fuer die Stelle at, notfalls Nachtrag */
    unsigned s, f; if (k1 == K_ABS) return v; if (k1 == K_LAB) return peek(lab + v);
    if (k1 < K_ABS) {
        s = (k1 & 0x3FFF) + 0x4000; f = peek(FL(s));
        if (f & INBSS) { if (k1 >> 14) { v += peek(VAL(s)) << 1; k1 = K_BSSB; } else { v += peek(VAL(s)); k1 = K_BSSW; } }
        else if (f & PLACED) { s = peek(VAL(s)) - (k1 & 0x8000 ? stub(s) : 0); return k1 >> 14 == 1 ? (s << 1) + v : s + v; }
    }
    ww(at); ww(k1); return v;
}
static void dump(int jump) {                /* gesammelte Literale ablegen */
    int i, d; unsigned u, w, k; struct ce *c;
    if (jump) W(JMP << 11 | 0x400 | np + 1);
    for (i = 0; i < np; i++) {
        k = p1[i]; w = p2[i]; c = cache + ((k ^ w ^ w >> 6) & 63); if (c->k1 == k && c->k2 == w) c->at = pc;
        if (emit) { u = pu[i]; do { w = get1(IMG + u); d = w & 0x3FF; put1(IMG + u, w & 0xFC00 | 0x400 | pc - u & 0x3FF); u -= d; } while (d); W(value(pc, k, p2[i])); } else pc++;
    }
    np = 0;
}
static void pool(unsigned w, unsigned k1, unsigned k2) {    /* Befehl w mit dem Literal k1,k2 als Operand */
    struct ce *c = cache + ((k1 ^ k2 ^ k2 >> 6) & 63); int i;
    if (c->k1 == k1 && c->k2 == k2) {
        if (c->at) { if (pc - c->at <= 500) { W(w | 0x400 | c->at - pc & 0x3FF); return; } }
        else { i = c->idx; W(w | pc - pu[i]); pu[i] = pc - 1; return; }
    }
    if (np == MAXP) stop("internal error: literals", cur); if (!np) pfirst = pc; c->k1 = p1[np] = k1; c->k2 = p2[np] = k2; c->at = 0; c->idx = np; pu[np++] = pc; W(w);
}
static void slotop(int o, int a, int ind) {     /* Platz a im Rahmen */
    if (a < limit) { W(o << 11 | (ind ? 0x8000 : 0) | BPFREE + a & 0x3FF); return; }
    if (ind) { pool((o == LDA ? LDA : LDB) << 11 | 0x8000, K_BSSW, spill + a - limit); W(o << 11 | 0x8000 | (o != LDA)); } else pool(o << 11 | 0x8000, K_BSSW, spill + a - limit);
}
static void slotadr(void) { if (base < limit) W(BPFREE + base); else W(emit ? value(pc, K_BSSW, spill + base - limit) : 0); }
static void litop(unsigned w, int l) {
    unsigned t = peek(lits + l * 2), v = peek(lits + l * 2 + 1), k = K_ABS, a; int r = t & 0xFFF;
    switch (t >> 12) {
    case L_WORD: case L_CALL: k = peek(ref + r) - 0x4000; break; case L_BYTE: k = peek(ref + r) - 0x4000 | 0x4000; break; case L_FPTR: k = peek(ref + r) - 0x4000 | 0x8000; break;
    case L_AGW: k = K_BSSW; v += aggb + baseA; break; case L_AGB: k = K_BSSB; v += aggb + baseA << 1; break;
    case L_SLW: case L_SLB: a = base + r; if (a < limit) a += BPFREE; else { k = K_BSSW; a += spill - limit; } if (t >> 12 == L_SLB) { a <<= 1; if (k == K_BSSW) k = K_BSSB; } v += a; break;
    }
    pool(w, k, v);
}
static void symop(int o, unsigned s) { unsigned a = peek(VAL(s)); if (peek(FL(s)) & PLACED && pc - a <= 500) W(o << 11 | 0x400 | a - pc & 0x3FF); else pool(o << 11 | 0x8000, s - 0x4000, 0); }
static int dist(int l) { unsigned a = peek(lab + l); return a ? a - pc : 0; }
static void jump(int l, unsigned p, int far) {      /* p: Element, dessen Bit 2 "weit" bedeutet */
    int d = dist(l); if (!far && (d < -505 || d > 505)) { poke(p, peek(p) | 2); far = changed = 1; }
    if (far) pool(JMP << 11 | 0x8000, K_LAB, l); else W(JMP << 11 | 0x400 | d & 0x3FF);
}
static const unsigned skips[] = { 0x7400, 0x7C00, 0x7500, 0x7D00, 0x7600, 0x7E00, 0x7700, 0x7F00, 0xF400, 0xFC00, 0xF500, 0xFD00, 0xF600, 0xF700, 0xFE00, 0xFF00 };
static void setlab(int l) { if (peek(lab + l) != pc) { poke(lab + l, pc); changed = 1; } }
static void round(unsigned org) {           /* Funktion einmal durchlaufen */
    int i, k, d, o, glue = 0, rec = peek(FL(cur)) & REC, n = peek(F(cur, NPW)), bar = 0; unsigned p = items, a, b, s; static unsigned farbit;
    pc = org; changed = np = 0;
    if (rec) { poke(VAL(cur), pc); symop(JSM, byname("__enter")); slotadr(); W(peek(F(cur, SLOTS))); W(peek(F(cur, STKW))); }
    if (rec || stub(cur)) for (i = 0; i < n; i++) { pool(LDA << 11 | 0x8000, K_BSSW, i); slotop(STA, base + i, 0); }
    if (!rec) poke(VAL(cur), pc);
    for (i = 0; i < nit; i++, p += 2) {
        if (np && !glue && pc + np + 8 - pfirst > 490) dump(1);
        a = peek(p); b = peek(p + 1); k = a >> 12; o = a >> 8 & 15; glue = bar = 0;
        switch (k) {
        case I_W: W(b); break;
        case I_M:
            d = a & IND; glue = o == CPA || o == CPB || o == ISZ || o == DSZ;
            switch (a & 7) {
            case M_ABS: W(o << 11 | d << 8 | b & 0x3FF); break;
            case M_LIT: litop(o << 11 | d << 8, b); break;
            case M_SLOT: slotop(o, base + b, d); break;
            case M_GLOB: s = peek(ref + (peek(lits + b * 2) & 0xFFF)); if (peek(FL(s)) & INBP) W(o << 11 | peek(VAL(s)) + peek(lits + b * 2 + 1) & 0x3FF); else litop(o << 11 | 0x8000, b); break;
            case M_PAR: s = peek(ref + (b >> 5)); b &= 31; if (peek(INFO(s)) && !(peek(FL(s)) & REC) && b < peek(F(s, NPW))) { slotop(o, peek(F(s, BASES)) + b, 0); break; }
            case M_ARG: pool(o << 11 | 0x8000, K_BSSW, b); break;
            } break;
        case I_L: setlab(b); break;
        case I_RET: bar = !rec || i < nit - 1; if (!rec) W(0xF081); else if (bar) jump(nlab, p, a & 2); break;
        case I_J: jump(b, p, a & 2); bar = o; break;
        case I_S: d = dist(b); if (!(a & 1) && (d < -32 || d > 31)) { poke(p, a |= 1); changed = 1; } if (!(a & 1)) W(skips[o] | d & 63); else { W((skips[o] ^ 0x100) + 2); jump(b, p, a & 2); } break;
        case I_C: symop(JSM, peek(ref + (peek(lits + b * 2) & 0xFFF))); break;
        case I_JX: symop(JMP, peek(ref + (peek(lits + b * 2) & 0xFFF))); bar = 1; break;
        case I_B: bar = 1; break;
        }
        if (bar && np && pc + np - pfirst > 250) dump(0);
    }
    if (rec) { setlab(nlab); symop(JSM, byname("__leave")); slotadr(); W(peek(F(cur, SLOTS))); W(peek(F(cur, STKW))); }
    if (np) dump(0);
}
static unsigned area(unsigned n) { unsigned p = hp; need(n); hp += n; return p; }
static unsigned wanted(int kind) { unsigned s; rname(); s = find(0); return s && peek(UNIT(s)) == unit && (peek(FL(s)) & (REACH | kind)) == (REACH | kind) ? s : 0; }
static void function(void) {
    unsigned s = wanted(FFUNC), top = hp, org = pc, n; int i;
    rskip(6); nlab = rw(); n = rw(); if (s) ref = area(n); for (i = 0; i < n; i++) { rskip(1); rname(); if (s) poke(ref + i, find(1)); }
    n = rw(); if (!s) { rskip(n * 2); rskip(rw() * 2); return; }
    lits = area(n * 2); for (i = 0; i < n * 2; i++) poke(lits + i, rw()); nit = rw(); items = area(nit * 2); n = items; for (i = nit * 2; i; i--) poke(n++, rw());
    lab = area(nlab + 1); for (i = 0; i <= nlab; i++) poke(lab + i, 0);
    cur = s; base = peek(F(s, BASES)); baseA = peek(F(s, BASEA)); set(s, PLACED); copywords(wordaddr(save), wordaddr(cache), sizeof cache / 2); emit = 0;
    for (;;) { round(org); if (emit) break; if (!changed) emit = 1; copywords(wordaddr(cache), wordaddr(save), sizeof cache / 2); }
    for (i = 0; i < 64; i++) if (cache[i].k1 == K_LAB) cache[i].k1 = 0xFFFF; hp = top;
}
static unsigned bpi[BPW];
static void data(void) {
    unsigned s = wanted(FDATA), top = hp, z, n, i, p, a, k; rskip(2); n = rw(); if (s) p = area(n * 3);
    for (i = 0; i < n; i++) { a = rw(); k = rw(); z = rw(); rname(); if (!s) continue; poke(p + i * 3, a); poke(p + i * 3 + 1, find(1) - 0x4000 | (k == L_FPTR ? 0x8000 : k == L_BYTE ? 0x4000 : 0)); poke(p + i * 3 + 2, z); }
    k = rw(); if (!s) { rskip(k); return; } z = peek(SIZE(s)); a = peek(VAL(s)); emit = 1;
    if (peek(FL(s)) & INBP) { for (i = 0; i < k; i++) bpi[a - bpd + i] = rw(); return; }
    poke(VAL(s), a = pc); set(s, PLACED); for (i = 0; i < k; i++) W(rw()); for (; i < z; i++) W(0);
    for (i = 0; i < n; i++, p += 3) { z = a + peek(p); k = value(z, peek(p + 1), peek(p + 2)); put1(IMG + z, k); } hp = top;
}
static void assemble(void) {
    while (!rend()) switch (rw()) {
    case R_UNIT: unit++; break; case R_USE: rname(); break; case R_BSS: rname(); rskip(2); break; case R_DATA: data(); break; case R_FUNC: function(); break;
    }
}
/* ---- Adressliste */
static int half = -1;
static void pc1(int c) { if (half < 0) half = c; else { ww(half << 8 | c); half = -1; } }
static void ps(const char *s) { while (*s) pc1(*s++); }
static void hex(unsigned n) { int i; for (i = 12; i >= 0; i -= 4) pc1("0123456789ABCDEF"[n >> i & 15]); }
static void map(void) {
    unsigned h, s, last = 0, best, bs, a; int f; char b[70];
    ps("Word addresses (hex)\r\n");
    for (;;) {
        best = 0xFFFF; bs = 0; ALL(s) { f = peek(FL(s)); if (!(f & REACH) || peek(NAME(s)) == 0x2E2E) continue; a = peek(VAL(s)) + (f & INBSS ? end : 0); if (a > last && a < best) { best = a; bs = s; } }
        if (!bs) break; ALL(s) { f = peek(FL(s)); if (!(f & REACH) || peek(NAME(s)) == 0x2E2E || peek(VAL(s)) + (f & INBSS ? end : 0) != best) continue; hex(best); ps(f & FFUNC ? "  function " : "  variable "); bgets(b, NAME(s), 70); ps(b); if (f & REC) ps("  (recursive)"); ps("\r\n"); } last = best;
    }
    if (half >= 0) pc1(26);
}
static void sysvar(const char *n, unsigned v, int f) { unsigned s = byname(n); set(s, f); poke(VAL(s), v); }
int main(void) {
    char n[80], f[80]; unsigned s, i, z, start, free;
    bank(0); lib[0] = peek(C_HOME); for (i = HASH; i < HASH + 128; i++) poke(i, 0); hp = HASH + 128;
    set(byname("__ffmt"), WEAK); set(byname("__sflt"), WEAK); set(byname("__lfmt"), WEAK); refer(byname("__enter")); refer(byname("__leave")); start = byname("__start"); refer(start);
    { static const char *const v[] = { "__bss", "__end", "__rstk", "__bpi", "__bpd", "__bpn" }; for (i = 0; i < 6; i++) set(byname(v[i]), DEF); }
    objects(load, 0); u0 = unit; inlib = 1; do { more = 0; unit = u0; objects(load, 1); } while (more);
    set(start, REACH); reach(); for (i = HASH, z = 0; i < HASH + 128; i++) for (s = peek(i); s; s = peek(s)) if (peek(FL(s)) & FFUNC) z++;
    ord = area(z); stk = area(z); sccs(); for (i = 0; i < nf; i++) { s = peek(ord + i); if (peek(F(s, FFL)) & F_REC) set(s, REC); if (peek(FL(s)) & REC) break; }
    if (i < nf) { set(byname("__enter"), REACH); set(byname("__leave"), REACH); reach(); sccs(); } hp = stk;
    for (i = 0; i < nf; i++) { s = peek(ord + i); if (peek(F(s, FFL)) & F_REC) set(s, REC); if (peek(FL(s)) & (REC | TAKEN) && (int)peek(F(s, NPW)) > armax) armax = peek(F(s, NPW)); }
    if (peek(FL(byname("__ffmt"))) & REFD || peek(FL(byname("__sflt"))) & REFD) if (armax < 12) armax = 12;
    limit = 32767; frames(); z = 0; for (i = HASH; i < HASH + 128; i++) for (s = peek(i); s; s = peek(s)) if ((peek(FL(s)) & (REACH | SCALAR)) == (REACH | SCALAR)) z += peek(SIZE(s)); if (z > 40) z = 40;
    limit = tot < BPW - z ? tot : BPW - z; frames(); spill = armax; aggb = spill + (tot > limit ? tot - limit : 0); bss = aggb + atot; globals();
    sysvar("__rstk", bss, INBSS); bss += RSTK; sysvar("__end", bss, INBSS); sysvar("__bss", 0, INBSS); sysvar("__bpd", bpd, PLACED); sysvar("__bpn", bpn, PLACED);
    /* umsetzen */
    pc = ORG; emit = 1; for (i = 0; i < 64; i++) cache[i].k1 = 0xFFFF; wopen("CC5.TMP", 1); W(0xF081); { static const char *const v[] = { "__ffmt", "__sflt", "__lfmt" }; for (i = 0; i < 3; i++) { s = byname(v[i]); if (unused(s)) { set(s, PLACED); poke(VAL(s), ORG); } } }
    unit = inlib = 0; objects(assemble, 0); inlib = 1; objects(assemble, 1); emit = 1; sysvar("__bpi", pc, PLACED); for (i = 0; i < bpn; i++) W(bpi[i]); end = pc; wclose();
    ropen("CC5.TMP"); while (!rend()) {
        i = rw(); z = rw(); s = get1(IMG + i);
        if (z == K_BSSW) s += end; else if (z == K_BSSB) s += end << 1; else { unsigned y = (z & 0x3FFF) + 0x4000, a = peek(VAL(y)); if (peek(FL(y)) & INBSS || !(peek(FL(y)) & PLACED)) stop("internal error: not placed", y); if (z & 0x8000) a -= stub(y); s += z >> 14 == 1 ? a << 1 : a; } put1(IMG + i, s);
    } rclose(); tmp('5');
    /* schreiben */
    f[0] = 0; for (i = 0; arg(i, n); i++) if (n[0] != '-') { if (n[slen(n)-1] == 'G') { bputs(hp, n); bgets(f, hp, 80); break; } if (!f[0] && !slib(n)) { bputs(hp, n); bgets(f, hp, 80); } } ext(f, "PRG");
    free = TOP - end - bss; if (end + bss > TOP - 32 || end + bss < end) { print("CC: program too large: "); num(end - ORG + bss); print(" of 14320 words\n"); quit(); }
    wopen(f, 1); ww(0x3634); ww(0x4458); ww(ORG); ww(peek(VAL(start))); ww(end - ORG); ww(end + bss); ww(0); ww(0); for (i = ORG; i < end; i++) ww(get1(IMG + i)); wclose();
    print(f); print(": "); num((end - ORG) * 2 + 16); print(" bytes, memory "); num(end - ORG + bss); print(" of 14320 words, "); num(free); print(" free\n");
    if (peek(C_OPT) & O_MAP) { ext(f, "MAP"); wopen(f, 1); map(); wclose(); }
    cleanup(0); return 0;
}
