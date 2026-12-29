#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
int __ws(const char *s, int k); float __frexp10(float x, int *e);
FILE __file[8] = { { 0, 1, -1, 0 }, { 0, 2, -1, 0 }, { 0, 2, -1, 0 } };
int __argc; char *__argv[20]; static char args[82], name0[82];
int main(int argc, char **argv); void __crtend(void);
void __crt0(void) {                          // Kommandozeile zerlegen; Schalter /X liefert option()
    unsigned p = 0, n; static char w[82]; __argv[0] = name0; memcpy(name0, (char *)(__syscall(25, 5) << 1), 79); __argc = 1;
    while (__argc < 19 && (n = __syscall(16, 0x8000u | (unsigned)w >> 1))) { if (p + n > 80) break; __argv[__argc++] = args + p; strcpy(args + p, w); p += n + 1; }
    main(__argc, __argv); __crtend();
}
void __crtend(void) { int i; for (i = 3; i < 8; i++) if (__file[i].mode) fclose(&__file[i]); }
void __ovf(void) { static char m[] = "\nStack overflow\n"; __syscall(1, 0x8000u | (unsigned)m >> 1); __exit(); }
void __assert(const char *x, const char *f, int l) { printf("\nAssertion failed: %s, %s line %d\n", x, f, l); exit(1); }

FILE *fopen(const char *name, const char *mode) {
    int i, m, h; for (i = 3; __file[i].mode; i++) if (i == 7) return 0;
    if (*mode == 'r') m = 0; else if (*mode == 'w') m = 1; else if (*mode == 'a') m = 2; else return 0; if (strchr(mode, '+')) return 0;
    h = __syscall(9, __ws(name, 0), m); if (h == -1) return 0;
    __file[i].h = h; __file[i].mode = m ? 2 : 1; __file[i].back = -1; __file[i].bin = strchr(mode, 'b') != 0; return &__file[i];
}
int fclose(FILE *f) { int e; if (!f->mode || f < &__file[3]) return EOF; e = f->mode & 32; f->mode = 0; return __syscall(12, f->h) || e ? EOF : 0; }
static char lin[82]; static int lp, ln;
static int conin(void) {                     // Zeile mit Editierfunktionen des Systems
    if (lp >= ln) { ln = __syscall(8, 0x8000u | (unsigned)lin >> 1, 78); lp = 0; if (__syscall(25, 4)) { ln = 0; return EOF; } if (lin[0] == 26) { ln = 0; return EOF; } lin[ln++] = '\n'; }
    return lin[lp++];
}
int fgetc(FILE *f) {
    int c;
    if (f->back >= 0) { c = f->back; f->back = -1; return c; }
    if ((f->mode & 15) != 1) { f->mode |= 32; return EOF; }
    if (f->mode & 16) return EOF;
    if (f == stdin) c = conin(); else { do c = __syscall(10, f->h); while (c == 13 && !f->bin); if (c == 26 && !f->bin) c = EOF; }
    if (c == EOF) f->mode |= 16; return c;
}
int ungetc(int c, FILE *f) { if (c == EOF || f->back >= 0) return EOF; f->back = c & 255; return c; }
int fputc(int c, FILE *f) {
    c &= 255; if (f < &__file[3]) { if ((f->mode & 15) != 2) return EOF; __syscall(0, c); return c; }
    if ((f->mode & 15) != 2) { f->mode |= 32; return EOF; }
    if (c == 10 && !f->bin) if (__syscall(11, f->h, 13)) { f->mode |= 32; return EOF; }
    if (__syscall(11, f->h, c)) { f->mode |= 32; return EOF; } return c;
}
char *fgets(char *s, int n, FILE *f) { int i = 0, c; while (i < n - 1) { c = fgetc(f); if (c == EOF) break; s[i++] = c; if (c == '\n') break; } if (i == 0) return 0; s[i] = 0; return s; }
int fputs(const char *s, FILE *f) { while (*s) if (fputc(*s++, f) == EOF) return EOF; return 0; }
size_t fread(void *p, size_t size, size_t n, FILE *f) { char *d = p; size_t i, k; int c; for (i = 0; i < n; i++) for (k = 0; k < size; k++) { c = fgetc(f); if (c == EOF) return i; *d++ = c; } return n; }
size_t fwrite(const void *p, size_t size, size_t n, FILE *f) { const char *s = p; size_t i, k; for (i = 0; i < n; i++) for (k = 0; k < size; k++) if (fputc(*s++, f) == EOF) return i; return n; }
int feof(FILE *f) { return (f->mode & 16) != 0; }
int ferror(FILE *f) { return (f->mode & 32) != 0; }
void clearerr(FILE *f) { f->mode &= 15; }
int fflush(FILE *f) { return 0; }
int remove(const char *n) { return __syscall(22, __ws(n, 0)) ? -1 : 0; }
void perror(const char *s) { if (s && *s) { fputs(s, stdout); fputs(": ", stdout); } __syscall(15); }
int getchar(void) { return fgetc(stdin); }
int putchar(int c) { __syscall(0, c & 255); return c & 255; }
int puts(const char *s) { while (*s) __syscall(0, *s++); __syscall(0, 10); return 0; }
char *gets(char *s) { int c, i = 0; while ((c = fgetc(stdin)) != EOF && c != '\n') s[i++] = c; if (c == EOF && i == 0) return 0; s[i] = 0; return s; }

// ---- printf
static FILE *of; static char *od; static unsigned on, ox;
static void out(int c) { if (of) fputc(c, of); else if (on < ox) od[on] = c; on++; }
static char nb[50]; static int nn;           // Ziffern rueckwaerts
void __lfmt(unsigned long v, int base, int up) {
    static const unsigned long p10[] = { 1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1 }; int i, d;
    nn = 0; if (base == 16) { do { d = (unsigned)v & 15; nb[nn++] = d < 10 ? '0' + d : (up ? 'A' : 'a') - 10 + d; v >>= 4; } while (v); return; }
    if (base == 8) { do { nb[nn++] = '0' + ((unsigned)v & 7); v >>= 3; } while (v); return; }
    for (i = 0; i < 9 && v < p10[i]; i++) ; nn = 10 - i; for (; i < 10; i++) { d = '0'; while (v >= p10[i]) { v -= p10[i]; d++; } nb[9-i] = d; }
}
static char fb[60];                          // Text einer Kommazahl
void __ffmt(float x, int c, int prec, int alt) {
    unsigned long m; int e, i, n, k = 0, z, g = 0; char d[10]; unsigned hi = (unsigned)(__bits(x) >> 16); static const unsigned long p10[] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000 };
    if ((hi & 0x7F80) == 0x7F80) { strcpy(fb, __bits(x) << 9 ? "nan" : "inf"); return; } if (prec < 0) prec = 6; if (prec > 30) prec = 30;
    if ((c | 32) == 'g') { g = 1; if (prec == 0) prec = 1; }
    e = 0; if (x != 0) x = __frexp10(x, &e);                                  // 1 <= x < 10
    n = g ? prec : (c | 32) == 'e' ? prec + 1 : e + prec + 1; if (n > 9) n = 9; // gueltige Stellen
    if (n < 0) { m = 0; n = 0; } else if (n == 0) { m = x >= 5; n = 0; if (m) { e++; n = 1; } } else { m = (unsigned long)(x * (float)p10[n-1] + 0.5f); if (m >= (n < 9 ? p10[n] : 1000000000ul)) { m /= 10; e++; if ((c | 32) == 'f' && n < 9) { m *= 10; n++; } } }
    z = n; for (i = n - 1; i >= 0; i--) { d[i] = '0' + (int)(m % 10); m /= 10; }
    #define DIG(i) ((i) >= 0 && (i) < z ? d[i] : '0')
    if (g) { c = c - 2; if (e >= -4 && e < prec) { c = 'f'; prec = prec - 1 - e; } else prec--; if (!alt) while (prec > 0 && DIG((c | 32) == 'f' ? e + prec : prec) == '0') prec--; }
    if ((c | 32) == 'f') { if (e < 0) fb[k++] = '0'; else for (i = 0; i <= e; i++) fb[k++] = DIG(i); if (prec || alt) fb[k++] = '.'; for (i = 1; i <= prec; i++) fb[k++] = DIG(e + i); }
    else { fb[k++] = DIG(0); if (prec || alt) fb[k++] = '.'; for (i = 1; i <= prec; i++) fb[k++] = DIG(i); fb[k++] = c; fb[k++] = e < 0 ? '-' : '+'; if (e < 0) e = -e; fb[k++] = '0' + e / 10; fb[k++] = '0' + e % 10; }
    fb[k] = 0;
}
static int fmt(const char *f, va_list a) {
    int c, w, p, left, zero, plus, alt, l, n, i, sg; const char *s; unsigned u;
    on = 0;
    while (c = *f++) {
        if (c != '%') { out(c); continue; }
        left = zero = plus = alt = l = 0; sg = 0;
        for (;; f++) { c = *f; if (c == '-') left = 1; else if (c == '0') zero = 1; else if (c == '+') plus = '+'; else if (c == ' ') { if (!plus) plus = ' '; } else if (c == '#') alt = 1; else break; }
        w = 0; if (*f == '*') { w = va_arg(a, int); if (w < 0) { left = 1; w = -w; } f++; } else while (isdigit(*f)) w = w * 10 + *f++ - '0';
        p = -1; if (*f == '.') { f++; p = 0; if (*f == '*') { p = va_arg(a, int); f++; } else while (isdigit(*f)) p = p * 10 + *f++ - '0'; }
        while (*f == 'l' || *f == 'h') if (*f++ == 'l') l = 1;
        c = *f++; if (!c) break;
        if (c == '%') { out('%'); continue; }
        if (c == 'c') { nb[0] = va_arg(a, int); s = nb; n = 1; zero = 0; }
        else if (c == 's') { s = va_arg(a, char *); if (!s) s = "(null)"; for (n = 0; (p < 0 || n < p) && s[n]; n++) ; zero = 0; }
        else if (c == 'e' || c == 'f' || c == 'g' || c == 'E' || c == 'F' || c == 'G') {
            unsigned long b = va_arg(a, unsigned long); if (b & 0x80000000) { sg = '-'; b ^= 0x80000000; } else sg = plus; fb[0] = '?'; fb[1] = 0; __ffmt(__float(b), c, p, alt); s = fb; n = strlen(fb); if (!isdigit(*s)) zero = 0; }
        else {
            int base = c == 'x' || c == 'X' || c == 'p' ? 16 : c == 'o' ? 8 : 10; nb[0] = '?'; nn = 1;
            if (l) { long v = va_arg(a, long); if (c == 'd' || c == 'i') { if (v < 0) { sg = '-'; v = -v; } else sg = plus; } __lfmt(v, base, c == 'X'); u = v != 0; }
            else { u = va_arg(a, unsigned); if (c == 'd' || c == 'i') { if ((int)u < 0) { sg = '-'; u = -u; } else sg = plus; } i = u; nn = 0; do { int d; if (base == 10) { d = u % 10; u /= 10; } else if (base == 16) { d = u & 15; u >>= 4; } else { d = u & 7; u >>= 3; } nb[nn++] = d < 10 ? '0' + d : (c == 'X' ? 'A' : 'a') - 10 + d; } while (u); u = i; }
            if (p == 0 && u == 0) nn = 0; if (p >= 0) { zero = 0; if (p > 40) p = 40; while (nn < p) nb[nn++] = '0'; }
            if (alt && base == 8 && (nn == 0 || nb[nn-1] != '0')) nb[nn++] = '0';
            n = nn; for (i = 0; i < n >> 1; i++) { int t = nb[i]; nb[i] = nb[n-1-i]; nb[n-1-i] = t; } s = nb;
            if (alt && base == 16 && u) { w -= 2; if (!zero && !left) while (w > n) { out(' '); w--; } out('0'); out(c == 'X' ? 'X' : 'x'); }
        }
        if (sg) w--;
        if (!left && !zero) while (w > n) { out(' '); w--; }
        if (sg) out(sg);
        if (!left) while (w > n) { out('0'); w--; }
        for (i = 0; i < n; i++) out(s[i]);
        while (w > n) { out(' '); w--; }
    }
    return on;
}
int vfprintf(FILE *o, const char *f, va_list a) { of = o; return fmt(f, a); }
int vprintf(const char *f, va_list a) { of = stdout; return fmt(f, a); }
int vsnprintf(char *s, size_t n, const char *f, va_list a) { int r; of = 0; od = s; ox = n ? n - 1 : 0; r = fmt(f, a); if (n) s[on < ox ? on : ox] = 0; return r; }
int vsprintf(char *s, const char *f, va_list a) { return vsnprintf(s, 0xFFFF, f, a); }
int printf(const char *f, ...) { of = stdout; return fmt(f, __va); }
int fprintf(FILE *o, const char *f, ...) { of = o; return fmt(f, __va); }
int sprintf(char *s, const char *f, ...) { return vsnprintf(s, 0xFFFF, f, __va); }
int snprintf(char *s, size_t n, const char *f, ...) { return vsnprintf(s, n, f, __va); }

// ---- scanf
static FILE *sf; static const char *ss; static int scnt;
static int gc(void) { scnt++; if (sf) return fgetc(sf); return *ss ? *ss++ : (ss++, EOF); }
static void ug(int c) { scnt--; if (sf) ungetc(c, sf); else ss--; }
void __sflt(const char *s, float *p) { *p = strtod(s, 0); }
static int scan(const char *f, va_list a) {
    int c, w, l, sk, n = 0, k, i, base; char b[42]; scnt = 0;
    while (*f) {
        if (isspace(*f)) { f++; do c = gc(); while (isspace(c)); ug(c); continue; }
        if (*f != '%') { c = gc(); if (c != *f++) { ug(c); return c == EOF && !n ? EOF : n; } continue; }
        f++; sk = l = w = 0; if (*f == '*') { sk = 1; f++; } while (isdigit(*f)) w = w * 10 + *f++ - '0'; while (*f == 'l' || *f == 'h') if (*f++ == 'l') l = 1;
        k = *f++; if (k == '%') { c = gc(); if (c != '%') { ug(c); return n; } continue; }
        if (k == 'n') { *va_arg(a, int *) = scnt; continue; }
        if (k != 'c' && k != '[') { do c = gc(); while (isspace(c)); ug(c); }
        c = gc(); if (c == EOF) { ug(c); return n ? n : EOF; } ug(c);
        if (k == 'c') { char *p = sk ? 0 : va_arg(a, char *); if (!w) w = 1; while (w--) { c = gc(); if (c == EOF) return n; if (p) *p++ = c; } if (!sk) n++; continue; }
        if (k == 's' || k == '[') {
            char *p = sk ? 0 : va_arg(a, char *); int neg = 0, hit; const char *set = 0, *q; if (k == '[') { if (*f == '^') { neg = 1; f++; } set = f; if (*f == ']') f++; while (*f && *f != ']') f++; }
            for (i = 0; !w || i < w; i++) { c = gc(); if (c == EOF) break; if (!set) hit = !isspace(c); else { hit = 0; for (q = set; q < f; q++) if (q[1] == '-' && q + 2 < f) { if (c >= q[0] && c <= q[2]) hit = 1; q += 2; } else if (*q == c) hit = 1; if (neg) hit = !hit; } if (!hit) break; if (p) *p++ = c; }
            if (!w || i < w) ug(c); if (set) f++; if (i == 0) return n; if (p) { *p = 0; n++; } continue;
        }
        if (!w || w > 40) w = 40; base = k == 'x' || k == 'X' ? 16 : k == 'o' ? 8 : k == 'i' ? 0 : 10; i = 0;
        if (k == 'f' || k == 'e' || k == 'g') { int dot = 0, ex = 0; while (i < w) { c = gc(); if (isdigit(c) || (c == '-' || c == '+') && (i == 0 || (b[i-1] | 32) == 'e') || c == '.' && !dot && !ex || (c | 32) == 'e' && i && !ex) { if (c == '.') dot = 1; if ((c | 32) == 'e') ex = 1; b[i++] = c; } else { ug(c); break; } } }
        else while (i < w) { c = gc(); if (isdigit(c) && (base == 0 || base > c - '0') || (c == '-' || c == '+') && i == 0 || (base == 16 || base == 0) && (isxdigit(c) && (base == 16 || i > 1 && (b[1] | 32) == 'x') || (c | 32) == 'x' && (i == 1 && b[0] == '0' || i == 2 && b[1] == '0'))) b[i++] = c; else { ug(c); break; } }
        b[i] = 0; if (i == 0 || i == 1 && !isdigit(b[0])) return n; if (sk) continue; n++;
        if (k == 'f' || k == 'e' || k == 'g') __sflt(b, va_arg(a, float *)); else if (l) *va_arg(a, long *) = strtol(b, 0, base); else *va_arg(a, int *) = (int)strtol(b, 0, base);
    }
    return n;
}
int scanf(const char *f, ...) { sf = stdin; return scan(f, __va); }
int fscanf(FILE *i, const char *f, ...) { sf = i; return scan(f, __va); }
int sscanf(const char *s, const char *f, ...) { sf = 0; ss = s; return scan(f, __va); }
