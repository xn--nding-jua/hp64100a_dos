#include <stdio.h>
#define STR(x) #x
#define XSTR(x) STR(x)
#define EVAL(...) __VA_ARGS__
#define CAT(a, b) a ## b
#define XCAT(a, b) CAT(a, b)
#define N 12
#define ADD(a, b) ((a) + (b))
#define TWICE(x) ADD(x, x)
#define APPLY(m, x) m(x)
#define f(x) f(x + 1)
#define EMPTY
#define LIST X(a) X(b) X(c)
#define SW(a, b) b a
int main(void) { int N1 = 4, x12 = 9;
#define X(n) #n ","
 puts(LIST);
#undef X
 puts(XSTR(TWICE(N))); puts(XSTR(APPLY(TWICE, N))); puts(XSTR(EVAL(ADD(1, N)))); printf("%d %d\n", XCAT(x, N), CAT(N, 1)); puts(XSTR(f(f(1)))); puts(XSTR(ADD(ADD(1, 2), ADD(3, N)))); puts(XSTR(EMPTY)); puts(STR()); puts(XSTR(XSTR(N))); puts(XSTR(SW(N, ADD)(1, 2)));
#if ADD(N, 1) == 13 && defined(N) && !defined(ZZ) && (3 > 2 ? 1 : 0)
 puts("if ok");
#elif 1
 puts("bad");
#endif
#if 0
# if 1
 junk ' 
# endif
#else
 puts("else ok");
#endif
 return 0; }
