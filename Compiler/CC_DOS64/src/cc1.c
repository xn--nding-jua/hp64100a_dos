/* CC1.PRG: Praeprozessor und Zerlegung in Token. Ergebnis CC1.TMP
   Bank 0: Namen.  Bank 1: Makros (aufwaerts ab 4000), dahinter die Argumente laufender Makroaufrufe.
   Token in Makros: Name (4000-7FFF), Satzzeichen, X_TEXT (Zahl, Zeichenkette in Originalschreibweise), Bit 15 = Leerraum davor */
#include <stdlib.h>
#include "cc.h"
#define X_TEXT  0x300
#define X_PAR   0x200                   /* Parameter n */
#define X_HASH  0x240                   /* # Parameter n */
#define X_NOEX  0x2C0                   /* naechster Name wird nicht ersetzt */
#define SPC     0x8000
#define MAXF    5                       /* Schachtelung von #include */
#define MAXS    48                      /* Schachtelung von Makros */
#define MAXT    520
/* Makro in Bank 1: Parameterzahl (FFFF = ohne Klammern) | Merkmale, Token, 0 */
#define MF_VA   0x100
#define MF_PASTE 0x200

static const char kws[] = "auto\0break\0case\0char\0const\0continue\0default\0do\0double\0else\0enum\0extern\0float\0for\0goto\0if\0inline\0int\0long\0register\0return\0short\0signed\0sizeof\0static\0struct\0switch\0typedef\0union\0unsigned\0void\0volatile\0while\0_Bool\0__syscall\0__in\0__out\0__peek\0__poke\0__bits\0__float\0__exit\0__di\0__ei\0__wcopy\0__wfill\0__va\0__ffmt\0__sflt\0__lfmt\0__LINE__\0__FILE__\0defined\0__VA_ARGS__\0";
static int iLine, iFile, iDef, iVa;

static struct src { int h, sec, lnum, name;       /* h -1 = zu Ende, -2 = voruebergehend geschlossen, sec = gelesene Sektoren */
    char *p, *e; int cc, nif; unsigned b[256]; } fs[MAXF];
static int fd = -1; static struct src *cur; static char *bp, *be; static int cc, lnum, bol, indir, nif;
static union { char c[66]; unsigned w[33]; } id;            /* gelesener Name */
static union { char c[MAXT + 2]; unsigned w[MAXT / 2 + 1]; } tb; static int tl;      /* Text des Tokens */
static unsigned tk, sp; static int tbol, noex;              /* Token, Leerraum davor, erstes der Zeile */
static unsigned psp;                       /* Leerraum vor einem Parameter gilt fuer das erste Token des Arguments */
static unsigned utk, usp; static int ubol, unex, ungot;
static unsigned ntop, mtop, arena; static int collect; static unsigned cmark;
static struct frame { unsigned p, mac, args, mark; } fr[MAXS]; static int sd;       /* mac 0 = Argument */
static int lfile, lline;

static void where(void) { if (fd >= 0) { bprint(cur->name + N_STR); print("("); num(lnum); print("): "); } }
void error(const char *s) { where(); print("error: "); print(s); nl(); quit(); }

/* ---- Zeichen */
static int fill(void) {
    int n; if (cur->h == -1) return 0;
    if (__syscall(25, 4)) { print("^C\n"); quit(); }
    if (cur->h == -2) { char b[80]; bgets(b, cur->name + N_STR, 80); if ((cur->h = __syscall(9, wordaddr(b), 0)) == -1) error("cannot open file again"); for (n = 0; n < cur->sec; n++) __syscall(13, cur->h, wordaddr(cur->b), 1); }
    cur->sec++; n = __syscall(13, cur->h, wordaddr(cur->b), 1); if (!n) { __syscall(12, cur->h); cur->h = -1; return 0; }
    bp = (char *)cur->b; be = bp + n; return 1;
}
static void adv(void) {
    for (;;) {
        if (bp == be && !fill()) { cc = 0; return; }
        cc = *bp++;
        if (cc == 13) continue;
        if (cc == '\\') { if (bp == be && !fill()) return; if (*bp == 13) { bp++; if (bp == be && !fill()) return; } if (*bp != 10) return; bp++; lnum++; continue; }
        if (cc == 26) cc = 0;
        return;
    }
}
static int isid(int c) { return (unsigned)((c | 32) - 'a') < 26 || (unsigned)(c - '0') < 10 || c == '_'; }
static int isdig(int c) { return (unsigned)(c - '0') < 10; }
static int intern(int n) {                  /* id.c mit n Zeichen -> Adresse */
    unsigned a, b, *q, e; int h = 0; char *s = id.c;
    id.c[n] = id.c[n+1] = 0; while (*s) h += h + *s++; b = HASH + (h & 127);
    for (e = peek(b); e; e = peek(e)) for (q = id.w, a = e + N_STR; *q == peek(a); q++, a++) if (!(*q & 255)) return e;
    n = n / 2 + 1; if (ntop + n + N_STR > BTOP) error("too many names"); e = ntop; poke(e, peek(b)); poke(b, e);
    poke(e + 1, 0); poke(e + 2, 0); poke(e + 3, 0); poke(e + 4, 0); for (h = 0; h < n; h++) poke(e + N_STR + h, id.w[h]); ntop = e + N_STR + n; return e;
}
static int internz(const char *s) { int n = 0; while (id.c[n] = *s++) if (n < 63) n++; return intern(n); }

/* ---- Token aus der Datei */
static const char two[] = "->\x80++\x81--\x82<<\x83>>\x84<=\x85>=\x86==\x87!=\x88&&\x89||\x8A##\x8B+=\x90-=\x91*=\x92/=\x93%=\x94&=\x95|=\x96^=\x97";
static void tadd(int c) { if (tl >= MAXT) error("text too long"); tb.c[tl++] = c; }
static void quoted(int q) { do { if (cc == '\\') { tadd(cc); adv(); } if (cc == 10 || !cc) error("missing quote"); if (cc > 126) error("only ASCII characters are allowed"); tadd(cc); adv(); } while (cc != q); tadd(q); adv(); }
static void lex(void) {
    int c, n; const char *t;
    sp = 0; noex = 0;
    for (;;) {
        if (cc == ' ' || cc == 9 || cc == 12) { sp = SPC; adv(); continue; }
        if (cc == 10) { if (indir) { tk = 10; return; } lnum++; bol = 1; sp = SPC; adv(); continue; }
        if (!cc) {
            if (indir) { tk = 10; return; } if (nif) error("missing #endif"); if (fd == 0) { tk = 0; tbol = 1; return; }
            if (cur->h >= 0) __syscall(12, cur->h); cur = &fs[--fd]; bp = cur->p; be = cur->e; cc = cur->cc; lnum = cur->lnum; nif = cur->nif; bol = 1; continue;
        }
        if (cc != '/') break;
        adv(); if (cc == '/') { while (cc && cc != 10) adv(); continue; }
        if (cc == '*') { adv(); for (;;) { c = cc; if (!c) error("unterminated comment"); if (c == 10) lnum++; adv(); if (c == '*' && cc == '/') break; } adv(); sp = SPC; continue; }
        tbol = 0; bol = 0; tk = '/'; if (cc == '=') { tk = 0x93; adv(); } return;
    }
    tbol = bol; bol = 0; c = cc;
    if (isid(c) && !isdig(c)) { n = 0; do { if (n < 63) id.c[n++] = cc; adv(); } while (isid(cc)); tk = intern(n); return; }
    tl = 0; adv();
    if (isdig(c) || c == '.' && isdig(cc)) {
        tadd(c); tk = X_TEXT; n = c == '0' && (cc | 32) == 'x';
        for (;;) { if (isid(cc) || cc == '.') { c = cc; tadd(c); adv(); if ((c | 32) == 'e' && !n && (cc == '+' || cc == '-')) { tadd(cc); adv(); } } else return; }
    }
    if (c == '"' || c == '\'') { tk = X_TEXT; tadd(c); if (cc == c) { tadd(c); adv(); } else quoted(c); return; }
    if (c > 126 || c < 32) error("unexpected character"); tk = c;
    if (c == '.' && cc == '.') { adv(); if (cc != '.') error("unexpected character"); adv(); tk = T_ELL; return; }
    if (cc == '=' || cc == c || cc == '>') for (t = two; *t; t += 3) if (t[0] == c && t[1] == cc) { tk = t[2]; adv(); if (cc == '=' && (tk == T_SHL || tk == T_SHR)) { tk += 0x98 - T_SHL; adv(); } return; }
}
/* ---- Bank 1 */
static void put(unsigned w) { if (arena >= 0x7FF0) error("macros too large"); put1(arena++, w); }
static void puttok(void) { int i; put(tk | sp); if (tk == X_TEXT) { put(tl); tb.c[tl] = 0; for (i = 0; i < tl + 1 >> 1; i++) put(tb.w[i]); } }
static void text(unsigned p) { int i, n = get1(p++); tl = n; for (i = 0; i < n + 1 >> 1; i++) tb.w[i] = get1(p++); }
static unsigned after(unsigned p) { unsigned w = get1(p++); return (w & 0x7FFF) == X_TEXT ? p + (get1(p) + 1 >> 1) + 1 : (w & 0x7FFF) == X_NOEX ? p + 1 : p; }
static void spell(unsigned p) {             /* Schreibweise des Tokens bei p an tb anhaengen */
    unsigned w = get1(p) & 0x7FFF; int i, n; const char *t; char b[64];
    if (w == X_NOEX) w = get1(p + 1) & 0x7FFF;
    if (w >= 0x4000) { bgets(b, w + N_STR, 64); for (t = b; *t; t++) tadd(*t); }
    else if (w == X_TEXT) { n = get1(++p); for (i = 0; i < n; i++) { w = get1(p + 1 + (i >> 1)); tadd(i & 1 ? w & 255 : w >> 8); } }
    else if (w < 0x80) tadd(w); else if (w == T_ELL) { tadd('.'); tadd('.'); tadd('.'); }
    else { n = 0; if (w >= 0x98) { w -= 0x98 - T_SHL; n = '='; } for (t = two; *t; t += 3) if (t[2] == w) { tadd(t[0]); tadd(t[1]); } if (n) tadd(n); }
}
static unsigned argp(unsigned args, int n) { return get1(args + n); }
static void stringize(unsigned p) {         /* # Parameter: Text in Anfuehrungszeichen nach tb */
    int first = 1, i, n, m; unsigned w; tl = 0; tadd('"');
    while (w = get1(p)) {
        if ((w & SPC) && !first) tadd(' '); first = 0; n = tl; spell(p);
        if ((w & 0x7FFF) == X_TEXT && (tb.c[n] == '"' || tb.c[n] == '\'')) for (i = n; i < tl; i++) if (tb.c[i] == '"' || tb.c[i] == '\\') { tadd(0); for (m = tl - 1; m > i; m--) tb.c[m] = tb.c[m-1]; tb.c[i++] = '\\'; }
        p = after(p);
    }
    tadd('"'); tk = X_TEXT;
}
static void relex(void) {                   /* tb -> ein Token */
    const char *t; int i;
    tb.c[tl] = 0; tk = X_TEXT; if (isdig(tb.c[0]) || tb.c[0] == '.' && isdig(tb.c[1]) || tb.c[0] == '"' || tb.c[0] == '\'') return;
    if (isid(tb.c[0])) { for (i = 0; i < tl && i < 63; i++) { if (!isid(tb.c[i])) error("## gives no valid token"); id.c[i] = tb.c[i]; } tk = intern(i); return; }
    if (tl == 1) { tk = tb.c[0]; return; } if (tl == 2) for (t = two; *t; t += 3) if (t[0] == tb.c[0] && t[1] == tb.c[1]) { tk = t[2]; return; }
    if (tl == 3 && tb.c[2] == '=' && tb.c[0] == tb.c[1]) { tk = tb.c[0] == '<' ? 0x98 : 0x99; return; } error("## gives no valid token");
}
static void copytok(unsigned p) { unsigned e = after(p); while (p < e) put(get1(p++)); }
static unsigned paste(unsigned b, unsigned args) {      /* Rumpf mit ## vorab zusammensetzen, liefert die Kopie */
    unsigned r = arena, w, last, q, n; int glue = 0;
    last = 0;
    while (w = get1(b)) {
        n = after(b);
        if (w == (T_PASTE | (w & SPC))) { glue = 1; b = n; continue; }
        if (glue || (get1(n) & 0x7FFF) == T_PASTE) {
            q = b; if (((w & 0x7FFF) & 0xFFC0) == X_PAR) q = argp(args, w & 63);
            if (glue) {
                glue = 0; if (!last) { if (q != b) { if (get1(q)) goto raw; } else { last = arena; copytok(b); } b = n; continue; }
                if (get1(q) == 0) { b = n; continue; }
                tl = 0; spell(last); spell(q); relex(); sp = get1(last) & SPC; arena = last; puttok(); if (q == b) { b = n; continue; } q = after(q);
            }
        raw:
            if (q == b) { last = arena; copytok(b); } else { if (!get1(q) && !glue) { if (arena == r || last == 0) last = 0; } while (get1(q)) { last = arena; copytok(q); q = after(q); } }
        } else { last = arena; copytok(b); }
        b = n;
    }
    put(0); return r;
}
/* ---- naechstes Token ohne Ersetzung */
static void raw(void) {
    unsigned w; struct frame *f;
    if (ungot) { ungot = 0; tk = utk; sp = usp; tbol = ubol; noex = unex; return; }
    while (sd) {
        f = &fr[sd-1]; w = get1(f->p++); sp = w & SPC | psp; w &= 0x7FFF; tbol = 0; noex = 0;
        if (!w) { sd--; if (collect) { if (f->mark < cmark) cmark = f->mark; } else if (f->mac) arena = f->mark; continue; }
        if (w) psp = 0; if (w >= 0x4000 || w < X_PAR) { tk = w; return; }
        if (w == X_TEXT) { text(f->p); f->p += (tl + 1 >> 1) + 1; tk = w; return; }
        if (w == X_NOEX) { tk = get1(f->p++) & 0x7FFF; noex = 1; return; }
        if (w >= X_HASH) { stringize(argp(f->args, w & 63)); return; }
        if (sd == MAXS) error("macros nested too deep");
        psp = sp; fr[sd].p = argp(f->args, w & 63); fr[sd].mac = 0; fr[sd].args = sd - 1; fr[sd].mark = arena; sd++;
    }
    lex();
}
static int active(unsigned m) {             /* wird m gerade ersetzt? Argumente zaehlen zur Umgebung des Aufrufs */
    int i = sd - 1; while (i >= 0) { if (!fr[i].mac) { i = fr[i].args - 1; continue; } if (fr[i].mac == m) return 1; i--; } return 0;
}
static void unget(void) { utk = tk; usp = sp; ubol = tbol; unex = noex; ungot = 1; }
static void puttext(const char *s) { tl = 0; while (*s) tadd(*s++); tk = X_TEXT; }
static int inarg(int i) { for (; i < sd; i++) if (!fr[i].mac) return 1; return 0; }       /* kommt das Token aus einem Argument der umgebenden Ersetzung? */
static int expand(void) {                   /* tk ist ein Makro: 1 = ersetzt */
    unsigned m = peek(tk + N_MAC), name = tk, np, b, mark, tab, s0 = sp; int d, n, k; unsigned at[24]; char t[8];
    if (name == iLine) { puttext(utoa(lnum, t, 10)); return 0; }
    if (name == iFile) { tl = 0; tadd('"'); spell1: { char f[64]; bgets(f, cur->name + N_STR, 64); for (d = 0; f[d]; d++) { if (f[d] == '\\') tadd('\\'); tadd(f[d]); } } tadd('"'); tk = X_TEXT; return 0; }
    if (active(m)) { noex = 1; return 0; }
    mark = arena; np = get1(m); tab = 0;
    if (np != 0xFFFF) {
        int isl = 0, s1; unsigned x, q; collect++; if (collect == 1) cmark = arena;
        raw(); if (tk != '(') { collect--; unget(); if (!collect && cmark < mark && !sd) arena = mtop; tk = name; sp = s0; noex = 1; tbol = 0; return 0; }
        n = 0; d = 0; at[0] = arena; k = np & 63; s1 = sd;
        for (;;) {
            raw(); if (!tk) error("unterminated macro call");
            if (tk >= 0x4000 && !noex && peek(tk + N_MAC) && inarg(s1)) {      /* solche Token sind schon ersetzt, bevor sie hier Argument werden */
                x = arena; if (expand()) { q = at[n]; at[n] = arena; while (q < x) put(get1(q++)); continue; }
            }
            if (tk == '(') d++; if (tk == ')' && d-- == 0) break;
            if (tk == ',' && d == 0 && !((np & MF_VA) && n == k - 1)) { put(0); if (++n >= 24) error("too many macro arguments"); at[n] = arena; continue; }
            if (tk >= 0x4000 && (noex || peek(tk + N_MAC) && active(peek(tk + N_MAC)))) put(X_NOEX | (arena == at[n] ? 0 : sp));
            if (arena == at[n]) sp = 0; puttok(); isl = 1;
        }
        put(0); n++; if (k == 0 && n == 1 && !isl) n = 0; if ((np & MF_VA) && n == k - 1) { at[n++] = arena; put(0); }
        if (n != k) error("wrong number of macro arguments");
        tab = arena; for (d = 0; d < n; d++) put(at[d]); if (cmark < mark) mark = cmark; collect--;
        if (collect && mark < cmark) cmark = mark;
    }
    b = m + 1; if (np != 0xFFFF && (np & MF_PASTE)) b = paste(b, tab);
    if (sd == MAXS) error("macros nested too deep");
    fr[sd].p = b; fr[sd].mac = m; fr[sd].args = tab; fr[sd].mark = mark; sd++; psp = s0; return 1;
}
static void next(void) { for (;;) { raw(); if (tk < 0x4000 || noex || !peek(tk + N_MAC) || !expand()) return; } }

/* ---- Zahlen */
static unsigned long nval; static int nkind;
static int esc(char **pp) {
    char *p = *pp; int c = *p++, v, n;
    if (c == '\\') {
        c = *p++;
        if (c >= '0' && c <= '7') { v = c - '0'; for (n = 0; n < 2 && *p >= '0' && *p <= '7'; n++) v = v * 8 + *p++ - '0'; c = v & 255; }
        else if (c == 'x') { v = n = 0; while (isid(*p) && *p != '_' && (*p | 32) <= 'f') { v = v * 16 + (isdig(*p) ? *p - '0' : (*p | 32) - 'a' + 10); p++; n++; } if (!n) error("bad \\x escape"); c = v & 255; }
        else { static const char e[] = "n\nr\rt\tb\ba\af\fv\ve\33\\\\''\"\"??"; for (n = 0; e[n] && e[n] != c; n += 2) ; if (!e[n]) error("unknown escape sequence"); c = e[n+1]; }
    }
    *pp = p; return c;
}
static void number(void) {                  /* tb -> nval, nkind */
    char *p = tb.c, *q; int b = 10, d; unsigned long n = 0; union { float f; unsigned long l; } u; tb.c[tl] = 0; nkind = T_NUM;
    if (*p == '\'') { p++; if (*p == '\'') error("empty character constant"); d = esc(&p); if (*p != '\'') d = d << 8 | esc(&p); if (*p != '\'') error("bad character constant"); nval = (long)d; return; }
    if (*p == '0' && (p[1] | 32) == 'x') { b = 16; p += 2; nkind = T_NUM + 4; } else if (*p == '0' && (p[1] | 32) == 'b') { b = 2; p += 2; nkind = T_NUM + 4; }
    else { for (q = p; *q; q++) if (*q == '.' || (*q | 32) == 'e') { u.f = strtod(p, &q); while ((*q | 32) == 'f' || (*q | 32) == 'l') q++; if (*q) error("bad number"); nval = u.l; nkind = T_FLT; return; } if (*p == '0' && isdig(p[1])) { b = 8; nkind = T_NUM + 4; } }
    q = p; for (;;) { d = isdig(*p) ? *p - '0' : (*p | 32) >= 'a' && (*p | 32) <= 'f' && b == 16 ? (*p | 32) - 'a' + 10 : 99; if (d >= b) break; if (n > 0xFFFFFFFF / (unsigned)b) error("number too large"); n = n * (unsigned)b + (unsigned)d; p++; }
    if (p == q) error("bad number"); while (*p) { d = *p++ | 32; if (d == 'u') nkind |= 1; else if (d == 'l') nkind |= 2; else error("bad number"); } nval = n;
}
static void emit(void) {
    char *p, *e; int i, n; unsigned w;
    if (cur->name != lfile) { ww(T_FILE); ww(lfile = cur->name); } if (lnum != lline) ww(0x8000 | (lline = lnum));
    if (tk >= 0x4000) { w = peek(tk + N_KW); ww(w ? w : tk); return; }
    if (tk != X_TEXT) { if (tk == '#' || tk == T_PASTE || tk == '\\' || tk == '@' || tk == '`' || tk == '$') error("unexpected character"); ww(tk); return; }
    if (tb.c[0] != '"') { number(); ww(nkind); ww(nval >> 16); ww(nval); return; }
    tb.c[tl-1] = 0; p = tb.c + 1; e = tb.c + tl - 1; n = 0; while (p < e) tb.c[n++] = esc(&p); if (n & 1) tb.c[n] = 0;
    ww(T_STR); ww(n); for (i = 0; i < n + 1 >> 1; i++) ww(tb.w[i]);
}

/* ---- Anweisungen des Praeprozessors */
static void endline(void) { while (tk != 10) lex(); }
static void need(void) { lex(); if (tk < 0x4000) error("name expected"); }
static void define(void) {
    unsigned n, m, pn[24]; int k = 0, i, va = 0, fn = 0, h;
    need(); n = tk; if (n == iDef) error("'defined' cannot be a macro"); m = arena = mtop;
    if (cc == '(') { fn = 1; lex(); do { lex(); if (tk == ')' && !k) break; if (tk == T_ELL) { va = MF_VA; tk = iVa; } if (tk < 0x4000) error("name expected"); if (k == 24) error("too many macro parameters"); pn[k++] = tk; lex(); } while (tk == ','); if (tk != ')') error("')' expected"); }
    put(fn ? k | va : 0xFFFF); lex(); sp = 0;
    while (tk != 10) {
        h = 0; if (fn && tk == '#') { h = sp | 1; lex(); }
        for (i = 0; i < k; i++) if (tk == pn[i]) break;
        if (h) { if (i == k) error("'#' needs a parameter"); put(X_HASH + i | h & SPC); }
        else if (i < k) put(X_PAR + i | sp);
        else { if (tk == T_PASTE) va |= MF_PASTE; puttok(); }
        lex();
    }
    put(0); if (va & MF_PASTE) { if (!fn) put1(m, va); else put1(m, k | va); } mtop = arena; poke(n + N_MAC, m);
}
static long cexp(int pr);
static void cnext(void) {
    int p; raw();
    if (tk == iDef) { raw(); p = tk == '('; if (p) raw(); if (tk < 0x4000) error("name expected"); nval = peek(tk + N_MAC) != 0; if (p) { raw(); if (tk != ')') error("')' expected"); } tk = X_PAR; return; }
    unget(); next(); if (tk >= 0x4000) { nval = 0; tk = X_PAR; } else if (tk == X_TEXT) { if (tb.c[0] == '"') error("bad #if expression"); number(); if (nkind == T_FLT) error("bad #if expression"); tk = X_PAR; }
}
static long cprim(void) {
    long v; int o = tk;
    if (o == X_PAR) { v = nval; cnext(); return v; }
    if (o == '(') { cnext(); v = cexp(0); if (tk != ')') error("')' expected"); cnext(); return v; }
    if (o == '!' || o == '-' || o == '~' || o == '+') { cnext(); v = cprim(); return o == '!' ? !v : o == '-' ? -v : o == '~' ? ~v : v; }
    error("bad #if expression"); return 0;
}
static int cprec(int t) { switch (t) { case '?': return 1; case T_LOR: return 2; case T_LAND: return 3; case '|': return 4; case '^': return 5; case '&': return 6; case T_EQ: case T_NE: return 7; case '<': case '>': case T_LE: case T_GE: return 8; case T_SHL: case T_SHR: return 9; case '+': case '-': return 10; case '*': case '/': case '%': return 11; } return 0; }
static long cexp(int pr) {
    long a = cprim(), b; int o, p;
    while ((p = cprec(tk)) > pr) {
        o = tk; cnext();
        if (o == '?') { long c; b = cexp(0); if (tk != ':') error("':' expected"); cnext(); c = cexp(0); a = a ? b : c; continue; }
        b = cexp(p);
        switch (o) { case T_LOR: a = a || b; break; case T_LAND: a = a && b; break; case '|': a |= b; break; case '^': a ^= b; break; case '&': a &= b; break; case T_EQ: a = a == b; break; case T_NE: a = a != b; break; case '<': a = a < b; break; case '>': a = a > b; break; case T_LE: a = a <= b; break; case T_GE: a = a >= b; break;
            case T_SHL: a <<= (int)b; break; case T_SHR: a >>= (int)b; break; case '+': a += b; break; case '-': a -= b; break; case '*': a *= b; break; default: if (!b) error("division by zero"); a = o == '/' ? a / b : a % b; }
    }
    return a;
}
static int condition(void) { long v; cnext(); v = cexp(0); if (tk != 10) error("bad #if expression"); return v != 0; }
static int dname(void) {                    /* Name der Anweisung: Kennzahl aus den ersten Buchstaben */
    static const char n[] = "define\0undef\0include\0if\0ifdef\0ifndef\0elif\0else\0endif\0error\0pragma\0line\0"; const char *p = n; int k = 1, i;
    char b[12]; bgets(b, tk + N_STR, 11); b[11] = 0; while (*p) { for (i = 0; p[i] && p[i] == b[i]; i++) ; if (!p[i] && !b[i]) return k; while (*p++) ; k++; } return 0;
}
static void skip(int any) {                 /* ueberspringt bis #else/#elif (any 0) oder #endif */
    int d = 0, k, c;
    indir = 1; endline(); indir = 0;
    for (;;) {
        /* Anfang einer Zeile: cc = Zeilenende davor */
        if (!cc) error("missing #endif"); adv(); lnum++; while (cc == ' ' || cc == 9) adv();
        if (cc == '#') {
            indir = 1; adv(); lex(); k = tk >= 0x4000 ? dname() : 0;
            if (k >= 4 && k <= 6) d++; else if (k == 9) { if (!d--) { nif--; break; } } else if (!d && !any && (k == 8 || k == 7 && condition())) break;
            if (k == 7) while (tk != 10) lex(); else { while (cc && cc != 10) adv(); }
        } else while (cc && cc != 10) { c = cc; adv(); if (c == '/' && cc == '*') { adv(); do { c = cc; if (c == 10) lnum++; adv(); if (!cc) error("unterminated comment"); } while (c != '*' || cc != '/'); } }
        indir = 0;
    }
    if (tk != 10) endline(); indir = 0;
}
static int tryopen(const char *n) {
    int i, h; char b[80]; for (i = 0; n[i] && i < 78; i++) b[i] = n[i] == '/' ? '\\' : n[i]; b[i] = 0;
    while ((h = __syscall(9, wordaddr(b), 0)) == -1) {          /* zu viele offene Dateien: eine aeussere Quelle schliessen, fill oeffnet sie wieder */
        if (__syscall(25, 3) != 9) return 0; for (i = 0; i <= fd && fs[i].h < 0; i++) ; if (i > fd) error("too many open files"); __syscall(12, fs[i].h); fs[i].h = -2;
    }
    if (++fd == MAXF) error("#include nested too deep"); if (fd) { cur->p = bp; cur->e = be; cur->cc = cc; cur->lnum = lnum; cur->nif = nif; }
    cur = &fs[fd]; cur->h = h; cur->sec = 0; cur->name = internz(b); lnum = 1; bol = 1; nif = 0; bp = be = 0; adv(); return 1;
}
static void join(char *d, const char *a, const char *b) { int n = 0; while (*a && n < 78) d[n++] = *a++; if (n && d[n-1] != '\\' && d[n-1] != ':' && d[n-1] != '/') d[n++] = '\\'; while (*b && n < 78) d[n++] = *b++; d[n] = 0; }
static int find(const char *n, int local) {
    char d[80], b[80]; int i;
    if (n[0] == '\\' || n[1] == ':') return tryopen(n);
    if (local) { bgets(d, cur->name + N_STR, 80); i = slen(d); while (i && d[i-1] != '\\' && d[i-1] != ':') i--; d[i] = 0; join(b, d, n); if (tryopen(b)) return 1; }
    for (i = 0; arg(i, d); i++) if (d[0] == '-' && upc(d[1]) == 'I') { join(b, d + 2, n); if (tryopen(b)) return 1; }
    { static char h[] = "C:\\CC\\INCLUDE"; h[0] = peek(C_HOME); join(b, h, n); return tryopen(b); }
}
static void include(void) {
    char n[80]; int i = 0, c, q; while (cc == ' ' || cc == 9) adv();
    if (cc == '<' || cc == '"') { q = cc == '<' ? '>' : '"'; adv(); while (cc != q) { if (cc == 10 || !cc || i > 77) error("bad file name"); n[i++] = cc; adv(); } adv(); }
    else { next(); if (tk == '<') { q = '>'; while (next(), tk != '>') { if (tk == 10) error("bad file name"); tl = tk == X_TEXT ? tl : 0; if (tk >= 0x4000) { bgets(tb.c, tk + N_STR, 64); tl = slen(tb.c); } else if (tk != X_TEXT) tadd(tk); for (c = 0; c < tl && i < 78; c++) n[i++] = tb.c[c]; } } else { if (tk != X_TEXT || tb.c[0] != '"') error("bad file name"); q = '"'; for (c = 1; c < tl - 1 && i < 78; c++) n[i++] = tb.c[c]; } }
    n[i] = 0; tk = 0; endline(); indir = 0; if (!find(n, q == '"')) { where(); print("error: cannot open include file "); print(n); nl(); quit(); }
    if (peek(cur->name + N_TAG)) { if (cur->h >= 0) __syscall(12, cur->h); cur->h = -1; bp = be; cc = 0; }          /* #pragma once */
}
static void directive(void) {
    int k; indir = 1; lex(); if (tk == 10) { indir = 0; return; } k = tk >= 0x4000 ? dname() : 0;
    switch (k) {
    case 1: define(); break;
    case 2: need(); poke(tk + N_MAC, 0); break;
    case 3: include(); return;
    case 4: nif++; if (!condition()) { indir = 0; skip(0); return; } break;
    case 5: case 6: need(); nif++; if ((peek(tk + N_MAC) != 0) != (k == 5)) { indir = 0; skip(0); return; } break;
    case 7: case 8: case 9: if (!nif) error("#else or #endif without #if"); if (k == 9) nif--; else { skip(1); return; } break;
    case 10: where(); print("error: #error"); for (;;) { lex(); if (tk == 10) break; if (sp) print(" "); if (tk >= 0x4000) bprint(tk + N_STR); else { tl = tk == X_TEXT ? tl : 0; if (!tl) tadd(tk); tb.c[tl] = 0; print(tb.c); } } nl(); quit();
    case 11: lex(); if (tk >= 0x4000 && peek(tk + N_STR) == ('o' << 8 | 'n') && peek(tk + N_STR + 1) == ('c' << 8 | 'e')) poke(cur->name + N_TAG, 1); break;
    case 12: break;
    default: error("unknown directive");
    }
    endline(); indir = 0;
}
static void defarg(const char *s) {         /* -DNAME=WERT wie eine Zeile #define */
    static struct src d; char *b = (char *)d.b; int i = 0, eq = 0;
    while (*s && i < 100) { b[i] = *s == '=' && !eq++ ? ' ' : *s; s++; i++; } if (!eq) { b[i++] = ' '; b[i++] = '1'; } b[i++] = 10;
    cur = &d; d.h = -1; bp = b; be = b + i; adv(); indir = 1; define(); indir = 0;
}
int main(void) {
    char n[80]; int i; const char *p = kws; unsigned a = PRE;
    bank(0); for (i = 0; i < 128; i++) poke(HASH + i, 0); ntop = NAMES; mtop = arena = 0x4000;
    while (*p) { i = internz(p); if (a < PRE + NKW) poke(i + N_KW, a - PRE + T_KW); if (a < PRE + 64) poke(a++, i); while (*p++) ; }
    iLine = peek(a - 4); iFile = peek(a - 3); iDef = peek(a - 2); iVa = peek(a - 1); poke(iLine + N_MAC, 1); poke(iFile + N_MAC, 1);
    defarg("__HP64100__"); defarg("__DOS64__"); defarg("__STDC__"); for (i = 0; arg(i, n); i++) if (n[0] == '-' && upc(n[1]) == 'D') defarg(n + 2);
    bgets(n, C_FILE, 80); print(n); nl(); if (!tryopen(n)) { print("CC: "); print(n); print(": "); __syscall(15); quit(); }
    wopen("CC1.TMP", 1);
    for (;;) { next(); if (!tk) break; if (tk == '#' && tbol && !sd) { directive(); continue; } emit(); }
    ww(T_END); wclose(); poke(C_TOP, ntop); poke(C_NAM, ntop); chain('2'); return 0;
}
