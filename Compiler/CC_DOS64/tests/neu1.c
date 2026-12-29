/* Test des nativen Compilers, Teil 1 (mit NEU2.C und NEU3.S zusammen uebersetzen: CC NEU1 NEU2 NEU3.S) */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include "neu.h"
int tests, bad;
void check(int n, long got, long want) { tests++; if (got != want) { bad++; printf("test %d: got %ld want %ld\n", n, got, want); } }
#define T(got, want) check(__LINE__, (long)(got), (long)(want))
#define STR(x) #x
#define XSTR(x) STR(x)
#define CAT(a, b) a##b
#define MAX(a, b) ((a) > (b) ? (a) : (b))
static char gc = 'x'; static signed char gsc = -5; char gca[] = "abc"; char *gp = gca + 1; char *gq = &gc;
int common; extern int shared; extern char sharedc; static int counter(void) { static int n = 10; static char c = 'a'; c++; return ++n + c; }
struct in { char a; int b; char c[3]; long d; }; struct out { int x; struct in i[2]; struct out *next; union { int u; char v[2]; }; } so = { 1, { { 'p', 2, "zz", 3 }, { .b = 7, .d = 70000 } }, &so, { 0x4142 } };
typedef int (*fn)(int, int); static int add(int a, int b) { return a + b; } static int sub(int a, int b) { return a - b; } static fn tab[2] = { add, &sub };
static fn pick(int i) { return tab[i]; }
static int sum(int n, ...) { va_list a; int s = 0; va_start(a, n); while (n--) s += va_arg(a, int); va_end(a); return s; }
static long lsum(const char *f, ...) { va_list a; long s = 0; va_start(a, f); for (; *f; f++) if (*f == 'l') s += va_arg(a, long); else if (*f == 'f') s += (long)va_arg(a, double); else s += va_arg(a, int); return s; }
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int rec(int n, char c) { char b[4]; int k = n; int *p = &k; b[0] = c; b[1] = n; if (n) { *p += rec(n - 1, c + 1); } return k + b[0] + b[1]; }
static int even(int n); static int odd(int n) { return n ? even(n - 1) : 0; } static int even(int n) { return n ? odd(n - 1) : 1; }
static void setc(char *p) { *p = 'Q'; } static void chain4(int a, int b, int c, int d, int *r) { *r = a * 1000 + b * 100 + c * 10 + d; }
static int id(int x) { return x; } static float half(float x) { return x / 2; } static unsigned long ul(unsigned long x) { return x + 1; }
static int sw(long v) { switch (v) { case -1: return 1; case 70000: return 2; case 0: case 1: return 3; default: return 4; case 65536: return 5; } }
int main(void) {
    int i, j, *pi; char c, d = 'd', buf[20]; signed char s; long l; unsigned u; float f; struct in a, b, *q; int arr[3][4] = { { 1, 2 }, { 5, 6, 7, 8 } }; char loc[] = "local"; int dyn[3] = { 1, tests + 2, 3 }; struct in ds = { 'k', id(4), "ab", 5 };
    T(gc, 'x'); T(gsc, -5); gsc--; T(gsc, -6); gsc = 200; T(gsc, -56); gc += 200; T(gc, ('x' + 200) & 255); T(*gp, 'b'); gc = 'y'; T(*gq, 'y'); *gq = 'z'; T(gc, 'z');
    T(counter(), 11 + 'b'); T(counter(), 12 + 'c'); T(so.i[1].b, 7); T(so.i[1].d, 70000); T(so.i[0].c[1], 'z'); T(so.next->x, 1); T(so.v[0], 'A'); T(so.v[1], 'B'); T(sizeof so, 2 + 2 * 12 + 2 + 2); T(sizeof(struct in), 12);
    T(tab[0](3, 4), 7); T((*tab[1])(3, 4), -1); T(pick(1)(9, 4), 5); T(sum(3, 1, 2, 3), 6); T(sum(0), 0); T(lsum("ilfi", 1, 100000L, 2.5, -3), 100000L); T(sum(2, sum(2, 1, 2), sum(3, 1, 1, 1)), 6);
    { int v[6] = { 5, 3, 9, 1, 7, 2 }; qsort(v, 6, sizeof(int), cmp); T(v[0] * 100 + v[5], 109); T(v[2], 3); }
    T(rec(3, 'a'), 3 + 2 + 1 + 0 + 'a' * 4 + 6 + 6); T(even(10), 1); T(odd(7), 1); T(even(7), 0);
    setc(&d); T(d, 'Q'); chain4(id(1), id(2), id(id(3)), 4, &i); T(i, 1234); c = 255; c++; T(c, 0); s = 127; s++; T(s, -128); c = 'a'; c ^= 3; T(c, 'b'); T(c++, 'b'); T(--c, 'b');
    a.a = 'v'; a.b = 5; a.d = -1; strcpy(a.c, "hi"); b = a; T(b.d, -1); T(b.c[1], 'i'); q = &b; q->d <<= 20; T(q->d, -1048576L); q->b *= 3; T(b.b, 15); q->a++; T(b.a, 'w'); T(q->a--, 'w'); T(b.a, 'v'); T(q->c - (char *)q, 4);
    T(arr[1][3], 8); T(arr[0][3], 0); T(sizeof arr, 24); pi = &arr[1][0]; T(*pi++, 5); T(*++pi, 7); T(pi - &arr[0][0], 6); T(pi[-1], 6); *pi++ += 10; T(arr[1][2], 17); T(sizeof loc, 6); T(strcmp(loc, "lo" "cal"), 0); T(dyn[1], 2); T(ds.b, 4); T(ds.d, 5); T(ds.c[1], 'b');
    l = 100000; l += 5; T(l, 100005L); T(l++, 100005L); T(l--, 100006L); T(l >> 3, 12500); T(-l / 7, -14286); T(-l % 7, -3); u = 50000; T(u > 40000, 1); T(u >> 1, 25000); T((long)u, 50000L); T((int)u, 50000 - 65536L); T(u * 2L, 100000L); T(-1 < 1u, 0); T((unsigned long)-1 > 5, 1); T(ul(0xFFFFFFFFul), 0);
    f = 1.5; f *= 3; T(f * 10, 45); T(half(f) * 100, 225); f++; T(f * 2, 11); T((char)(f + 60), 65); f = i = 3; T(f, 3); T(f == 3, 1); T(!f, 0); T(f ? 1 : 2, 1); T(-f, -3); T(l = f, 3); T(1 / 4.0 * 8, 2);
    T(sw(-1), 1); T(sw(70000), 2); T(sw(1), 3); T(sw(65536), 5); T(sw(2), 4); for (i = j = 0; i < 10; i++) { if (i == 3) continue; if (i == 7) break; j += i; } T(j, 18); i = 5; do j++; while (--i); T(j, 23); while (1) { if (++i > 5) goto out; } out: T(i, 6);
    T(strcmp(XSTR(MAX(1, 2)), "((1) > (2) ? (1) : (2))"), 0); T(CAT(1, 2), 12); T(strcmp(STR("a\n" b), "\"a\\n\" b"), 0); T(MAX(id(3), id(4)), 4); T(sizeof "abc", 4); T(sizeof(char *), 2); T('\x41' + '\101' + '\0', 130);
    T(shared, 77); shared++; T(get(), 78); T(sharedc, 'S'); sharedc = 'T'; T(getc2(), 'T'); common = 5; T(getcommon(), 5); T(twice(21), 42); T(third(1, 2, 3), 3); T(callback(add, 5), 10); T(callback(cb_local, 5), 25); i = 1; T(i ? i ? 2 : 3 : 4, 2); T((i = 2, i + 1), 3); T(i == 2 && j > 100 || i < 3, 1);
    sprintf(buf, "%5d|%-3s|%c|%lx", -42, "x", 'c', 0x12345678L); T(strcmp(buf, "  -42|x  |c|12345678"), 0); pi = malloc(100); T(pi != 0, 1); pi[49] = 3; pi = realloc(pi, 200); T(pi[49], 3); free(pi); T((8 >> 1 | 3) & ~2, 5); T(0x7FFF + 1 < 0, 1); T(10 - 3 - 2, 5); T(sizeof(int[3]), 6); T(offs, 6);
    printf("%d tests, %d errors\n", tests, bad); return 0;
}
