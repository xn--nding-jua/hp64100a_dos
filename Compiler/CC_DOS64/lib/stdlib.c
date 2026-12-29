#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#define __hlim (*(unsigned *)0xFEDA)          // Wortadressen in der Base Page: FF6D Ende des Heaps, FF6B Stapelzeiger
#define __sp   (*(unsigned *)0xFED6)
struct blk { unsigned size; struct blk *next; };        // Groesse in Woertern samt Kopf (2 Woerter)
static struct blk *fre;
#define P(w) ((struct blk *)((w) << 1))
void *malloc(size_t n) {
    struct blk *p, *q = 0; unsigned w;
    if (n == 0 || n > 0xFFF0) return 0; w = (n + 1 >> 1) + 2;
    for (p = fre; p; q = p, p = p->next) if (p->size >= w) {
        if (p->size - w > 3) { p->size -= w; p = P(((unsigned)p >> 1) + p->size); p->size = w; }
        else if (q) q->next = p->next; else fre = p->next;
        return p + 1;
    }
    if (__sp - __hlim < w || __sp - __hlim - w < 256) return 0;               // 256 Woerter bleiben fuer den Stapel
    p = P(__hlim); p->size = w; __hlim += w; return p + 1;
}
void free(void *v) {
    struct blk *b, *p, *q = 0;
    if (!v) return; b = (struct blk *)v - 1;
    for (p = fre; p && (unsigned)p < (unsigned)b; p = p->next) q = p;
    b->next = p; if (q) q->next = b; else fre = b;
    if (p && (unsigned)b + (b->size << 1) == (unsigned)p) { b->size += p->size; b->next = p->next; }
    if (q && (unsigned)q + (q->size << 1) == (unsigned)b) { q->size += b->size; q->next = b->next; }
    for (q = 0, p = fre; p && p->next; p = p->next) q = p;                    // letzten Block am Ende des Heaps zurueckgeben
    if (p && (0x8000u | (unsigned)p >> 1) + p->size == __hlim) { __hlim -= p->size; if (q) q->next = 0; else fre = 0; }
}
void *calloc(size_t n, size_t s) { char *p; if (s && n > 0xFFF0 / s) return 0; p = malloc(n * s); if (p) memset(p, 0, n * s); return p; }
void *realloc(void *v, size_t n) {
    unsigned old; void *p; if (!v) return malloc(n); if (!n) { free(v); return 0; }
    old = (((struct blk *)v - 1)->size - 2) << 1; if (n <= old) return v; p = malloc(n); if (p) { memcpy(p, v, old); free(v); } return p;
}
size_t _heapfree(void) { struct blk *p; unsigned m = __sp - __hlim > 258 ? __sp - __hlim - 256 : 2; for (p = fre; p; p = p->next) if (p->size > m) m = p->size; return m - 2 << 1; }
int atoi(const char *s) { int n = 0, g = 0; while (isspace(*s)) s++; if (*s == '-') { g = 1; s++; } else if (*s == '+') s++; while (isdigit(*s)) n = n * 10 + *s++ - '0'; return g ? -n : n; }
unsigned long strtoul(const char *s, char **end, int base) {
    unsigned long n = 0; const char *z = s; int g = 0, d;
    while (isspace(*s)) s++; if (*s == '-') { g = 1; s++; } else if (*s == '+') s++;
    if ((base == 0 || base == 16) && *s == '0' && (s[1] | 32) == 'x' && isxdigit(s[2])) { s += 2; base = 16; } else if (base == 0) base = *s == '0' ? 8 : 10;
    while (1) { d = isdigit(*s) ? *s - '0' : isalpha(*s) ? (*s | 32) - 'a' + 10 : 99; if (d >= base) break; n = n * (unsigned)base + (unsigned)d; s++; z = s; }
    if (end) *end = (char *)z; return g ? -n : n;
}
long strtol(const char *s, char **end, int base) { return (long)strtoul(s, end, base); }
long atol(const char *s) { return (long)strtoul(s, 0, 10); }
char *utoa(unsigned v, char *buf, int base) { char t[17]; int n = 0, d; char *p = buf; do { d = v % (unsigned)base; v /= (unsigned)base; t[n++] = d < 10 ? '0' + d : 'a' - 10 + d; } while (v); while (n) *p++ = t[--n]; *p = 0; return buf; }
char *itoa(int v, char *buf, int base) { if (v < 0 && base == 10) { *buf = '-'; utoa(-v, buf + 1, 10); } else utoa(v, buf, base); return buf; }
char *ltoa(long v, char *buf, int base) {
    char t[33]; int n = 0, d; char *p = buf; unsigned long u = v; if (v < 0 && base == 10) { *p++ = '-'; u = -u; }
    do { d = u % (unsigned)base; u /= (unsigned)base; t[n++] = d < 10 ? '0' + d : 'a' - 10 + d; } while (u); while (n) *p++ = t[--n]; *p = 0; return buf;
}
static unsigned long seed = 1;
void srand(unsigned s) { seed = s; }
int rand(void) { seed = seed * 1103515245ul + 12345; return (unsigned)(seed >> 16) & 32767; }
int abs(int v) { return v < 0 ? -v : v; }
long labs(long v) { return v < 0 ? -v : v; }
void __crtend(void);
void exit(int code) { __crtend(); __exit(); }
void abort(void) { exit(1); }
static void swap(char *a, char *b, size_t n) { char t; while (n--) { t = *a; *a++ = *b; *b++ = t; } }
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *)) {      // Heapsort: ohne Rekursion, immer gleich schnell
    char *b = base; unsigned r, i, c, s;
    if (n < 2) return; s = n >> 1; r = n;
    while (1) {
        if (s) s--; else { if (--r == 0) return; swap(b, b + r * size, size); }
        for (i = s; (c = i * 2 + 1) < r; i = c) { if (c + 1 < r && cmp(b + c * size, b + (c + 1) * size) < 0) c++; if (cmp(b + i * size, b + c * size) >= 0) break; swap(b + i * size, b + c * size, size); }
    }
}
void *bsearch(const void *key, const void *base, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
    const char *b = base, *m; int r; while (n) { m = b + (n >> 1) * size; r = cmp(key, m); if (r == 0) return (void *)m; if (r > 0) { b = m + size; n = n - 1 >> 1; } else n >>= 1; } return 0;
}
