/* Typen, Meldungen und Objektdatei: gemeinsam fuer CC2 und CC3 */
#include "cc.h"
unsigned hp, file, en; int lno;
/* ---- Meldungen */
static void msg(int m, const char *kind) {
    static char f[] = "C:\\CC\\CC.MSG"; int h, c; f[0] = peek(C_HOME);
    bprint(file + N_STR); print("("); num(lno); print("): "); print(kind); h = __syscall(9, wordaddr(f), 0); if (h == -1) { print("message "); num(m); nl(); return; }
    while (m > 1 && (c = __syscall(10, h)) != -1) if (c == 10) m--;
    while ((c = __syscall(10, h)) != -1 && c != 13 && c != 10) if (c == '%') { if (en) bprint(en + N_STR); } else putch(c); nl(); __syscall(12, h);
}
static int oh = -1; static unsigned on;
void err(int m) { msg(m, "error: "); closeobj(); quit(); }
void warn(int m) { msg(m, "warning: "); }
/* ---- Objektdatei (zweite Ausgabe) */
void openobj(int mode) { char n[80]; bgets(n, C_FILE, 80); ext(n, "O"); oh = __syscall(9, wordaddr(n), mode); if (oh == -1) { print("CC: "); print(n); print(": "); __syscall(15); quit(); } on = 0; }
static void oflush(void) { if (on && __syscall(14, oh, OBUF, on << 1)) fatal("cannot write object file"); on = 0; }
void closeobj(void) { int h = oh; if (h == -1) return; oflush(); oh = -1; if (__syscall(12, h)) fatal("cannot write object file"); }
void ow(unsigned w) { poke(OBUF + on++, w); if (on == 256) oflush(); }
void oname(unsigned s, unsigned num) { static union { char c[70]; unsigned w[35]; } n; int i; objname(n.c, s, num); i = slen(n.c); n.c[i+1] = 0; num = i / 2 + 1; for (i = 0; i < num; i++) ow(n.w[i]); }
/* ---- Typen */
unsigned alloc(int n) { unsigned p = hp; hp += n; if (hp >= BTOP) err(M_FULL); return p; }
unsigned mkt(int k, unsigned size, unsigned base, unsigned len) { unsigned t = alloc(5); poke(t, k); poke(t + 1, size); poke(t + 2, base); poke(t + 3, len); poke(t + 4, 0); return t; }
unsigned ptr(unsigned b) { unsigned t = peek(b + 4); if (!t) { t = mkt(PTR, 2, b, 0); poke(b + 4, t); } return t; }
int isbyte(unsigned t) { unsigned k = TK(t); return k == CHAR || k == SCHAR; }
int isint(unsigned t) { return TK(t) - CHAR <= ULONG - CHAR; }
int isagg(unsigned t) { unsigned k = TK(t); return k == ARR || k == STRUCT; }
int wide(int k) { return (unsigned)(k - LONG) <= FLOAT - LONG; }
int uns(int k) { return k == CHAR || k == UINT || k == ULONG || k == PTR; }
int same(unsigned a, unsigned b) {
    unsigned p, q; int k;
    for (;;) {
        if (a == b) return 1; k = TK(a); if (k != TK(b)) return 0; if (k < PTR) return 1; if (k == STRUCT) return 0;
        if (k == ARR && TL(a) != TL(b) && TL(a) && TL(b)) return 0;
        if (k == FUNC && !((TS(a) | TS(b)) & 2)) { if (TS(a) != TS(b)) return 0; for (p = TL(a), q = TL(b); p && q; p = peek(p), q = peek(q)) if (!same(peek(p + 1), peek(q + 1))) return 0; if (p != q) return 0; }
        a = TB(a); b = TB(b);
    }
}
void complete(unsigned t) {
    int k; while ((k = TK(t)) == ARR) { if (!TL(t)) err(M_ASIZE); t = TB(t); }
    if (k == VOID || k == FUNC) err(M_VOIDVAR); if (k == STRUCT && !TL(t)) err(M_INCOMP);
}
long wrap(long v, int k) { switch (k) { case CHAR: return v & 255; case SCHAR: return (signed char)v; case INT: return (int)v; case UINT: case PTR: return (unsigned)v; } return v; }
