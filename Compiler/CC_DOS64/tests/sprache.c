/* Selbsttest der Sprache: jede Abweichung wird mit Zeilennummer gemeldet */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <limits.h>
#include <stddef.h>
#include <ctype.h>
int bad, cnt;
#define T(x) do { cnt++; if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)
#define CAT(a, b) a##b
#define SQ(x) ((x) * (x))
struct p { int x, y; }; struct n { char c; struct p q; char s[5]; long l; struct n *next; };
union u { long l; unsigned w[2]; char b[4]; };
enum e { A, B = 5, C };
typedef int (*op)(int, int);
int gi = 7; char gc = 'x'; char gs[] = "global"; const char *gp = "ptr"; long gl = -100000; int ga[5] = { 1, 2, 3 }; int gm[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } };
struct n gn = { 'c', { 3, 4 }, "abcd", 70000, 0 }; int *gip = &ga[2]; struct p ps[] = { { 1, 2 }, { .y = 9 } }; signed char sc = -5; float gf = 1.5; const char *names[] = { "one", "two", "three" }; char ghi = 200; int *pgi = &gi; char *pgc = &ghi;
static int add(int a, int b) { return a + b; } static int sub(int a, int b) { return a - b; } op ops[2] = { add, sub };
int fact(int n) { return n < 2 ? 1 : n * fact(n - 1); }
long fib(int n) { if (n < 2) return n; return fib(n - 1) + fib(n - 2); }
int odd(int n); int even(int n) { return n == 0 ? 1 : odd(n - 1); } int odd(int n) { return n == 0 ? 0 : even(n - 1); }
void addr(int d, int *out) { int me = d; char buf[6]; buf[0] = 'a' + d; buf[5] = d; if (d) addr(d - 1, &me); *out += me * 2 + (buf[0] - 'a') + buf[5]; }
int hanoi(int n, char a, char b, char c) { if (!n) return 0; return hanoi(n - 1, a, c, b) + (a != b) + hanoi(n - 1, c, b, a); }
int sum(int n, ...) { va_list ap; int s = 0; va_start(ap, n); while (n--) s += va_arg(ap, int); va_end(ap); return s; }
long lsum(int n, ...) { va_list ap; long s = 0; va_start(ap, n); while (n--) s += va_arg(ap, long); return s; }
int apply(op f, int a, int b) { return f(a, b); }
int cmpi(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
int cnt3(void) { static int k = 3; return k++; }
int setc(char c, char *p) { char *q = &c; *q += 1; *p = c; return c; }
int sw(int x) { switch (x) { case -1: return 10; case 0: case 1: x += 5; break; case 1000: x = 2; default: x++; case 7: x += 100; } return x; }
int lsw(long x) { switch (x) { case 100000: return 1; case 1: return 2; case -65536: return 3; } return 0; }
int gotos(int n) { int s = 0; again: s += n; if (--n > 0) goto again; return s; }
int main(void)
{
    int i, j, *p, a[10]; unsigned u; long l; unsigned long ul; char c, buf[40], *s; signed char k; struct n x, y, *q; union u v; struct p arr[3], *pp;
    T(sizeof(int) == 2); T(sizeof(long) == 4); T(sizeof(char *) == 2); T(sizeof(struct n) == 18); T(sizeof gm == 12); T(offsetof(struct n, l) == 12); T(sizeof buf == 40);
    T(gi == 7 && gc == 'x' && gl == -100000 && ga[2] == 3 && ga[4] == 0 && gm[1][2] == 6 && *gip == 3 && sc == -5 && gf == 1.5f); T(!strcmp(gs, "global")); T(!strcmp(gp, "ptr") && !strcmp(names[2], "three"));
    T(gn.q.y == 4 && gn.l == 70000 && !strcmp(gn.s, "abcd") && ps[1].x == 0 && ps[1].y == 9 && sizeof ps == 8); T(*pgi == 7 && *pgc == 200); *pgi = 8; T(gi == 8); gi = 7; *pgc = 1; T(ghi == 1);
    i = -7; T(i / 2 == -3 && i % 2 == -1 && i >> 1 == -4 && -i / 2 == 3 && i / -2 == 3 && 7 % -4 == 3); u = 60000; T(u / 7 == 8571 && u % 7 == 3 && u > 5 && u >> 3 == 7500); T(-1 < 1); T(!((unsigned)-1 < 1u)); i = -32767; T(i < 32767 && i - 1 < 0); u = 40000; j = 50000 / 2; T(u > j);
    u = 65535; T(u / 65535 == 1 && u / 40000 == 1 && u % 40000 == 25535); i = INT_MIN; T(i < 0 && i <= -32767 && !(i > 0) && !(i >= 0) && i != 0); T(i / 16 == -2048);
    c = 250; c += 10; T(c == 4); k = 127; k++; T(k == -128); k = 200; T(k == -56 && k < 0); c = -1; T(c == 255); c = 'a'; T(c++ == 'a' && c == 'b' && --c == 'a');
    l = 100000; T(l * 3 == 300000 && l / 7 == 14285 && l % 7 == 5 && -l / 7 == -14285 && -l % 7 == -5); l = -1; T(l < 0 && (l >> 4) == -1 && (int)l == -1); ul = l; T(ul > 5 && ul >> 28 == 15); ul = 0x12345678; T((ul << 8) == 0x34567800 && (ul >> 16) == 0x1234 && (ul & 0xFF00) == 0x5600 && (ul ^ 0xFFFFFFFF) == ~ul && (ul | 1) == 0x12345679); T((int)ul == 0x5678 && (char)ul == 0x78);
    l = i = -5; T(l == -5); l = u = 65531; T(l == 65531); l = 1; l <<= 20; T(l == 1048576); l -= 1; T(l == 1048575); T(l++ == 1048575 && l == 1048576 && --l == 1048575); ul = 4000000000ul; T(ul / 3 == 1333333333ul && ul % 1000 == 0 && ul > 2147483647); T(ul / 3000000000ul == 1);
    p = a; for (i = 0; i < 10; i++) *p++ = i * i; T(p - a == 10); T(a[9] == 81 && *(a + 3) == 9 && p[-1] == 81); T(*--p == 81); i = 3; a[i++] = 77; T(a[3] == 77 && i == 4); a[i] += 5; T(a[4] == 21); a[i]++; ++a[i]; T(a[4] == 23 && a[4]-- == 23 && a[4] == 22); T(&a[7] - &a[2] == 5 && &a[7] > &a[2]); a[2] <<= 3; T(a[2] == 32); 
    x = gn; T(x.q.x == 3 && x.l == 70000 && x.s[2] == 'c'); x.q.x = 50; x.next = &y; y = x; q = &x; T(q->next->q.x == 50); q->next->q.y += 7; T(y.q.y == 11); q->l++; T(x.l == 70001 && gn.l == 70000); q->s[1] = 'Z'; T(!strcmp(x.s, "aZcd")); x.c++; T(x.c == 'd');
    for (i = 0; i < 3; i++) { arr[i].x = i; arr[i].y = -i; } pp = arr; pp += 2; T(pp->y == -2 && (pp - 1)->x == 1 && pp - arr == 2); T((++arr[1].x, arr[1].x) == 2);
    v.l = 0x01020304; T(v.w[0] == 0x0102 && v.b[3] == 4); v.b[1] = 9; T(v.l == 0x01090304);
    T(B == 5 && C == 6 && A == 0); T(SQ(3 + 1) == 16 && CAT(1, 2) == 12);
    T(fact(7) == 5040); T(fib(15) == 610); T(even(10) && !even(7)); i = 0; addr(5, &i); T(i == 228); T(hanoi(6, 1, 2, 3) == 63);
    T(sum(4, 1, 2, 3, 4) == 10); T(sum(0) == 0); T(lsum(2, 100000L, -1L) == 99999); T(sum(2, sum(2, 1, 2), sum(1, 5)) == 8);
    T(ops[0](5, 3) == 8 && ops[1](5, 3) == 2 && apply(sub, 9, 4) == 5 && (*ops[1])(1, 2) == -1); { op f = i ? add : sub; T(f(1, 1) == 2); }
    { int z[] = { 5, -3, 900, 0, -900, 5, 17 }, w = 5; qsort(z, 7, sizeof(int), cmpi); T(z[0] == -900 && z[1] == -3 && z[3] == 5 && z[6] == 900); T(bsearch(&w, z, 7, 2, cmpi) != 0); w = 6; T(!bsearch(&w, z, 7, 2, cmpi)); { int d[4] = { w, w + 1 }; T(d[0] == 6 && d[1] == 7 && d[3] == 0); } }
    T(cnt3() == 3 && cnt3() == 4); T(setc(255, buf) == 0 && buf[0] == 0); T(setc('a', buf) == 'b' && buf[0] == 'b');
    T(sw(-1) == 10 && sw(0) == 5 && sw(1) == 6 && sw(1000) == 103 && sw(7) == 107 && sw(50) == 151); T(lsw(100000) == 1 && lsw(1) == 2 && lsw(-65536) == 3 && lsw(65537) == 0 && lsw(34464) == 0); T(gotos(4) == 10);
    for (i = j = 0; i < 10; i++) { if (i == 3) continue; if (i == 6) break; j += i; } T(j == 12); i = 0; do i += 2; while (i < 7); T(i == 8); while (i --> 0) if (i == 2) break; T(i == 2);
    T((i ? 5 : 6) == 5 && (0 ? 1 : 2, 3) == 3); i = 0; T((i || (i = 4)) && i == 4); T(!(0 && (i = 9)) && i == 4); T(~5 == -6 && !5 == 0 && -(-5) == 5); T((5 & 3) == 1 && (5 | 3) == 7 && (5 ^ 3) == 6 && (i ^ -1) == ~i); i = 3; T(1 << i == 8 && 256 >> i == 32 && -256 >> i == -32);
    { int m[3][4]; for (i = 0; i < 3; i++) for (j = 0; j < 4; j++) m[i][j] = i * 10 + j; T(m[2][3] == 23 && *(*(m + 1) + 2) == 12 && sizeof m[0] == 8); } { char m[3][3]; memset(m, 0, 9); m[1][2] = 5; T(m[1][2] == 5 && ((char *)m)[5] == 5); }
#if defined(__HP64100__) && (1 + 2 * 3 == 7) && !defined(NOPE)
    cnt++;
#else
    T(0);
#endif
    printf("%d tests, %d errors\n", cnt, bad); return 0;
}
