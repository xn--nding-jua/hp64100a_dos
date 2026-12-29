#include <stdio.h>
#include <stdlib.h>
int deep(int n) { int a[20]; a[n % 20] = n; return deep(n + 1) + a[3]; }
int main(void) { int a; float x; char s[40]; printf("Zahl: "); scanf("%d %f", &a, &x); getchar(); printf("Text: "); gets(s); printf("<%d> <%.2f> <%s>\n", a * 2, x, s); if (a == 21) deep(0); exit(0); }
